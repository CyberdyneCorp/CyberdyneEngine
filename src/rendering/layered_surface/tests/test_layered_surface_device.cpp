// SPDX-License-Identifier: MIT
// render.layered_surface — `cy/layered_surface.slang` on a device, against the processor's
// evaluation of the same table, the same texels and the same receivers.
//
// The probe reads its textures from a storage buffer (shaders/layer_probe.slang says why), so both
// sides do the same arithmetic and the bound below is a bound on arithmetic. It is absolute and
// small rather than bit-exact: Vulkan gives `exp2`, `log2`, division and square root an error of a
// few ULP each, and a height blend multiplies several of them.

#include <cy/test/test.h>

#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/layered_surface/layered_surface.h>

#include "device.h"
#include "region_fixture.h"
#include "shaders/layer_probe_spirv.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <vector>

namespace {

namespace rhi = cy::rhi;
using namespace cy::rendering::layered;
using cy::f32;
using cy::Span;
using cy::u32;
using cy::u64;
using cy::u8;
using cy::usize;
using cy::Vec3;

constexpr u32 kReceiverFloats = 12;
constexpr u32 kAnswerFloats = 10;
/// A quiet NaN no answer produces: a word still holding it was never written.
constexpr u32 kSentinel = 0x7FC0'0B0BU;
/// A fortieth of a step of the 8-bit target the surface ends in.
constexpr f32 kTolerance = 1.0e-4F;
/// The height of the water every receiver is beside: some are under it, most are over it.
constexpr f32 kWater = 4.0F;

/// Everything the dispatch creates, destroyed on every way out.
struct ProbeResources {
    explicit ProbeResources(rhi::Device& owner) noexcept : device(owner) {}
    ProbeResources(const ProbeResources&) = delete;
    ProbeResources& operator=(const ProbeResources&) = delete;
    ~ProbeResources() {
        (void)device.wait_idle();
        if (!pipeline.is_null()) {
            device.destroy_compute_pipeline(pipeline);
        }
        if (!layout.is_null()) {
            device.destroy_pipeline_layout(layout);
        }
        if (!set_layout.is_null()) {
            device.destroy_descriptor_set_layout(set_layout);
        }
        if (!module.is_null()) {
            device.destroy_shader_module(module);
        }
        for (const rhi::BufferHandle buffer : buffers) {
            if (!buffer.is_null()) {
                device.destroy_buffer(buffer);
            }
        }
    }

    rhi::Device& device;
    rhi::BufferHandle buffers[4];
    rhi::ShaderModuleHandle module;
    rhi::DescriptorSetLayoutHandle set_layout;
    rhi::PipelineLayoutHandle layout;
    rhi::ComputePipelineHandle pipeline;
};

template <class Handle>
[[nodiscard]] cy::Status keep(cy::Expected<Handle, cy::Error> made, Handle& into) noexcept {
    if (!made) {
        return cy::make_unexpected(made.error());
    }
    into = *made;
    return cy::ok();
}

[[nodiscard]] cy::Status create_buffer(ProbeResources& owned, u32 index, const void* bytes,
                                       u64 size) noexcept {
    rhi::BufferDescription description;
    description.name = "layer probe buffer";
    description.size = size;
    description.usage = rhi::BufferUsage::Storage;
    description.memory =
        bytes != nullptr ? rhi::MemoryUse::Upload : rhi::MemoryUse::HostVisibleDeviceLocal;
    if (cy::Status made = keep(owned.device.create_buffer(description), owned.buffers[index]);
        !made) {
        return made;
    }
    if (bytes != nullptr) {
        std::memcpy(owned.device.buffer_mapped_pointer(owned.buffers[index]), bytes, size);
    }
    return cy::ok();
}

[[nodiscard]] cy::Status create_pipeline(ProbeResources& owned) noexcept {
    rhi::DescriptorBinding bindings[4];
    for (u32 index = 0; index < 4U; ++index) {
        bindings[index].binding = index;
        bindings[index].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[index].count = 1;
        bindings[index].stages = rhi::ShaderStage::Compute;
    }
    rhi::DescriptorSetLayoutDescription set;
    set.name = "layer probe set";
    set.bindings = Span<const rhi::DescriptorBinding>(bindings, 4);
    if (cy::Status made = keep(owned.device.create_descriptor_set_layout(set), owned.set_layout);
        !made) {
        return made;
    }
    const rhi::PushConstantRange range{rhi::ShaderStage::Compute, 0, 16};
    rhi::PipelineLayoutDescription layout;
    layout.name = "layer probe layout";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(&owned.set_layout, 1);
    layout.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    if (cy::Status made = keep(owned.device.create_pipeline_layout(layout), owned.layout); !made) {
        return made;
    }
    rhi::ShaderModuleDescription module;
    module.name = "evaluateLayers";
    module.stage = rhi::ShaderStage::Compute;
    module.spirv = Span<const u32>(cy::render_test::kLayerProbeSpirv,
                                   std::size(cy::render_test::kLayerProbeSpirv));
    module.entry_point = "evaluateLayers";
    if (cy::Status made = keep(owned.device.create_shader_module(module), owned.module); !made) {
        return made;
    }
    rhi::ComputePipelineDescription pipeline;
    pipeline.name = "evaluateLayers";
    pipeline.layout = owned.layout;
    pipeline.shader = owned.module;
    return keep(owned.device.create_compute_pipeline(pipeline), owned.pipeline);
}

/// Four words an image, then every texel as one RGBA8 word.
[[nodiscard]] std::vector<u32> pack_images(const test::RegionFixture& fixture) {
    std::vector<u32> words(fixture.images.size() * 4U);
    for (usize index = 0; index < fixture.images.size(); ++index) {
        const test::OwnedImage& image = fixture.images[index];
        words[index * 4U] = image.edge;
        words[(index * 4U) + 1U] = image.edge;
        words[(index * 4U) + 2U] = image.mips;
        words[(index * 4U) + 3U] = static_cast<u32>(words.size());
        for (usize at = 0; at < image.pixels.size(); at += 4U) {
            u32 texel = 0;
            std::memcpy(&texel, image.pixels.data() + at, sizeof(texel));
            words.push_back(texel);
        }
    }
    return words;
}

[[nodiscard]] cy::Status dispatch(ProbeResources& owned, u32 count, bool standing) noexcept {
    rhi::Device& device = owned.device;
    cy::Expected<rhi::DescriptorSetHandle, cy::Error> set =
        device.allocate_descriptor_set(owned.set_layout, false);
    if (!set) {
        return cy::make_unexpected(set.error());
    }
    rhi::DescriptorWrite writes[4];
    for (u32 index = 0; index < 4U; ++index) {
        writes[index].binding = index;
        writes[index].kind = rhi::DescriptorKind::StorageBuffer;
        writes[index].buffer = owned.buffers[index];
    }
    if (cy::Status written =
            device.update_descriptor_set(*set, Span<const rhi::DescriptorWrite>(writes, 4));
        !written) {
        return written;
    }
    cy::Expected<rhi::CommandBufferHandle, cy::Error> command =
        device.acquire_command_buffer(rhi::QueueKind::Graphics, false);
    if (!command) {
        return cy::make_unexpected(command.error());
    }
    if (cy::Status begun = device.begin_command_buffer(*command); !begun) {
        return begun;
    }
    rhi::CommandBuffer& commands = *device.command_buffer(*command);
    const u32 push[4] = {count, std::bit_cast<u32>(kWater), standing ? 1U : 0U, 0};
    commands.bind_compute_pipeline(owned.pipeline);
    commands.bind_descriptor_sets(owned.layout, 0, Span<const rhi::DescriptorSetHandle>(&*set, 1));
    commands.push_constants(owned.layout, rhi::ShaderStage::Compute, 0,
                            Span<const u8>(reinterpret_cast<const u8*>(push), sizeof(push)));
    commands.dispatch((count + 63U) / 64U, 1, 1);
    if (cy::Status ended = device.end_command_buffer(*command); !ended) {
        return ended;
    }
    rhi::SubmitInfo submit;
    submit.queue = rhi::QueueKind::Graphics;
    submit.command_buffers = Span<const rhi::CommandBufferHandle>(&*command, 1);
    cy::Expected<u64, cy::Error> value = device.submit(submit);
    if (!value) {
        return cy::make_unexpected(value.error());
    }
    return device.wait_timeline(rhi::QueueKind::Graphics, *value, 30'000'000'000ULL);
}

[[nodiscard]] cy::Status run_probe(rhi::Device& device, const test::RegionFixture& fixture,
                                   const std::vector<f32>& receivers, bool standing,
                                   std::vector<f32>& answers) {
    const auto count = static_cast<u32>(receivers.size() / kReceiverFloats);
    const std::vector<u32> images = pack_images(fixture);
    answers.assign(static_cast<usize>(count) * kAnswerFloats, 0.0F);
    const u64 answer_bytes = answers.size() * sizeof(f32);

    ProbeResources owned(device);
    const cy::Status buffers[4] = {
        create_buffer(owned, 0, fixture.table.data(), fixture.table.size() * sizeof(u32)),
        create_buffer(owned, 1, images.data(), images.size() * sizeof(u32)),
        create_buffer(owned, 2, receivers.data(), receivers.size() * sizeof(f32)),
        create_buffer(owned, 3, nullptr, answer_bytes),
    };
    for (const cy::Status& made : buffers) {
        if (!made) {
            return made;
        }
    }
    void* mapped = device.buffer_mapped_pointer(owned.buffers[3]);
    if (mapped == nullptr) {
        return cy::fail(cy::ErrorCode::Internal, "the answer buffer is not mapped");
    }
    std::fill_n(static_cast<u32*>(mapped), answers.size(), kSentinel);
    if (cy::Status made = create_pipeline(owned); !made) {
        return made;
    }
    if (cy::Status ran = dispatch(owned, count, standing); !ran) {
        return ran;
    }
    std::memcpy(answers.data(), mapped, answer_bytes);
    return cy::ok();
}

void push(std::vector<f32>& receivers, Vec3 value) {
    receivers.insert(receivers.end(), {value.x, value.y, value.z});
}

/// Points over the whole region and past its edge, on ground, slopes and walls facing every way,
/// at footprints from magnified to several mips down.
[[nodiscard]] std::vector<SurfaceReceiver> make_receivers() {
    std::vector<SurfaceReceiver> out;
    const Vec3 normals[] = {{0.0F, 1.0F, 0.0F},  {0.3F, 0.9F, 0.2F}, {0.8F, 0.6F, 0.1F},
                            {-0.1F, 0.7F, 0.7F}, {1.0F, 0.0F, 0.0F}, {0.2F, 0.1F, -1.0F},
                            {-0.7F, 0.5F, 0.6F}};
    for (u32 index = 0; index < 4096U; ++index) {
        const auto lane = [index](u32 step, u32 modulus, f32 span) {
            return static_cast<f32>((index * step) % modulus) / static_cast<f32>(modulus) * span;
        };
        SurfaceReceiver receiver;
        receiver.position =
            Vec3{lane(97, 1021, 34.0F) - 1.0F, lane(53, 251, 9.0F), lane(193, 1013, 34.0F) - 1.0F};
        receiver.normal = cy::normalize(normals[index % std::size(normals)]);
        const f32 footprint = std::exp2(static_cast<f32>(index % 8U) - 6.0F);
        receiver.position_ddx = Vec3{footprint, footprint * 0.2F, 0.0F};
        receiver.position_ddy = Vec3{0.0F, footprint * 0.3F, footprint};
        receiver.water = kWater;
        out.push_back(receiver);
    }
    return out;
}

/// The mesh's own surface, as the probe makes it.
[[nodiscard]] LayeredSurface own_surface(const SurfaceReceiver& receiver) {
    LayeredSurface own;
    own.albedo = Vec3{0.9F, 0.1F, 0.5F};
    own.roughness = 0.35F;
    own.occlusion = 0.8F;
    own.normal = receiver.normal;
    return own;
}

struct Agreement {
    f32 worst = 0.0F;
    u32 unwritten = 0;
    /// How far the device's own albedo ranges: agreement on one repeated answer proves nothing.
    f32 range = 0.0F;
    /// How many answers were part ground and part mesh.
    u32 between = 0;
};

[[nodiscard]] Agreement compare(const test::RegionFixture& fixture,
                                const std::vector<SurfaceReceiver>& receivers, bool standing,
                                const std::vector<f32>& answers) {
    Agreement agreement;
    const ImageLayerTextures textures = fixture.textures();
    f32 low = 1.0F;
    f32 high = 0.0F;
    for (usize index = 0; index < receivers.size(); ++index) {
        const SurfaceReceiver& receiver = receivers[index];
        const MetSurface met =
            standing
                ? meet_ground(fixture.table.span(), textures, receiver, own_surface(receiver))
                : MetSurface{evaluate_layered_surface(fixture.table.span(), textures, receiver),
                             0.0F};
        const LayeredSurface& surface = met.surface;
        agreement.between += met.share > 0.01F && met.share < 0.99F ? 1U : 0U;
        const f32 expected[kAnswerFloats] = {surface.albedo.x,  surface.albedo.y,  surface.albedo.z,
                                             surface.roughness, surface.occlusion, surface.normal.x,
                                             surface.normal.y,  surface.normal.z,  surface.height,
                                             met.share};
        const f32* device = answers.data() + (index * kAnswerFloats);
        for (u32 word = 0; word < kAnswerFloats; ++word) {
            if (!std::isfinite(device[word])) {
                ++agreement.unwritten;
                continue;
            }
            agreement.worst = std::max(agreement.worst, std::fabs(device[word] - expected[word]));
        }
        low = std::min(low, device[0]);
        high = std::max(high, device[0]);
    }
    agreement.range = high - low;
    return agreement;
}

}  // namespace

CY_TEST_CASE("the device shades a layered region as the processor does, at every tier") {
    cy::render_test::DeviceFixture device("vulkan", "cy_layered_surface");
    if (!device.is(rhi::BackendKind::Vulkan)) {
        device.report_skip();
        return;
    }
    const std::vector<SurfaceReceiver> receivers = make_receivers();
    std::vector<f32> packed;
    for (const SurfaceReceiver& receiver : receivers) {
        push(packed, receiver.position);
        push(packed, receiver.normal);
        push(packed, receiver.position_ddx);
        push(packed, receiver.position_ddy);
    }
    // Every tier's features, and a region with more layers than a pixel may sample.
    const u32 tiers[] = {kLayerAllFeatures, kLayerNormalMaps | kLayerSideProjection, kLayerWetShore,
                         0U};
    for (const u32 features : tiers) {
        test::RegionFixture fixture(7);
        fixture.region.features = features;
        fixture.region.shore.reach_metres = 1.5F;
        fixture.region.shore.shallows_metres = 1.0F;
        CY_REQUIRE(fixture.pack().has_value());
        std::vector<f32> answers;
        const cy::Status ran = run_probe(device.device(), fixture, packed, false, answers);
        CY_CHECK(ran.has_value());
        if (!ran) {
            CY_TEST_FAIL_CHECK("the dispatch did not complete: " << ran.error().message);
            return;
        }
        const Agreement agreement = compare(fixture, receivers, false, answers);
        CY_TEST_MESSAGE("features ", features, ": worst difference ", agreement.worst,
                        ", albedo range ", agreement.range);
        CY_CHECK_EQ(agreement.unwritten, 0U);
        CY_CHECK_LE(agreement.worst, kTolerance);
        CY_CHECK_GT(agreement.range, 0.2F);
    }
    CY_CHECK_EQ(device.validation_errors(), 0U);
}

CY_TEST_CASE("the device meets a mesh with the ground as the processor does") {
    cy::render_test::DeviceFixture device("vulkan", "cy_layered_surface");
    if (!device.is(rhi::BackendKind::Vulkan)) {
        device.report_skip();
        return;
    }
    const std::vector<SurfaceReceiver> receivers = make_receivers();
    std::vector<f32> packed;
    for (const SurfaceReceiver& receiver : receivers) {
        push(packed, receiver.position);
        push(packed, receiver.normal);
        push(packed, receiver.position_ddx);
        push(packed, receiver.position_ddy);
    }
    // High and Medium, over ground as tall as the receivers are.
    const u32 tiers[] = {kLayerAllFeatures, kLayerAllFeatures & ~kLayerTilingBreak};
    for (const u32 features : tiers) {
        test::RegionFixture fixture(7);
        fixture.region.features = features;
        fixture.add_heights(9.0F, 2.0F);
        CY_REQUIRE(fixture.pack().has_value());
        std::vector<f32> answers;
        const cy::Status ran = run_probe(device.device(), fixture, packed, true, answers);
        CY_REQUIRE(ran.has_value());
        const Agreement agreement = compare(fixture, receivers, true, answers);
        CY_TEST_MESSAGE("features ", features, ": worst difference ", agreement.worst, ", ",
                        agreement.between, " receivers between the two");
        CY_CHECK_EQ(agreement.unwritten, 0U);
        CY_CHECK_LE(agreement.worst, kTolerance);
        CY_CHECK_GT(agreement.between, 500U);
    }
    CY_CHECK_EQ(device.validation_errors(), 0U);
}
