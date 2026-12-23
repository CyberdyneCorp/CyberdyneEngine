// SPDX-License-Identifier: MIT
// render.foliage_surface, the wind — `cy/foliage_wind.slang` on a device against
// `cy::foliage::evaluate_response`, over plants, winds and times.
//
// Bounded rather than bit-exact: Vulkan gives `sin` and `pow` an error of their own.

#include <cy/core/math/scalar.h>
#include <cy/foliage/wind.h>
#include <cy/test/test.h>

#include "device.h"
#include "shaders/wind_probe_spirv.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <vector>

namespace {

namespace rhi = cy::rhi;
using cy::f32;
using cy::Span;
using cy::u16;
using cy::u32;
using cy::u64;
using cy::u8;
using cy::usize;
using cy::Vec3;
using namespace cy::foliage;

constexpr u32 kCaseFloats = 12;
constexpr u32 kAnswerFloats = 4;

struct Case {
    SpeciesDeclaration species;
    ClusterWind wind;
    FoliageInstance instance;
    VertexParameters vertex;
    f32 seconds = 0.0F;
};

[[nodiscard]] std::vector<Case> make_cases() {
    std::vector<Case> cases;
    const WindDetail details[] = {WindDetail::None, WindDetail::Sway, WindDetail::Branch,
                                  WindDetail::Leaf};
    for (u32 index = 0; index < 4096U; ++index) {
        const auto lane = [index](u32 step, u32 modulus, f32 span) {
            return static_cast<f32>((index * step) % modulus) / static_cast<f32>(modulus) * span;
        };
        Case one;
        one.species.wind_amplitude = 0.01F + lane(37, 97, 0.06F);
        // Past the end of the clamp, where the plant still gives a little.
        one.species.stiffness = lane(61, 101, 1.2F);
        one.wind.wind = Vec3{lane(71, 211, 24.0F) - 12.0F, 3.0F, lane(43, 199, 24.0F) - 12.0F};
        if (index % 16U == 0U) {
            one.wind.wind = Vec3{0.0F, 3.0F, 0.0F};
        }
        one.wind.phase = lane(29, 89, 1.0F);
        one.wind.detail = details[(index / 3U) % 4U];
        one.instance.yaw = static_cast<u16>((index * 7919U) & 0xFFFFU);
        one.vertex.height_fraction = index % 9U == 0U ? 0.0F : lane(53, 151, 1.0F);
        one.vertex.radial_fraction = lane(31, 83, 1.0F);
        one.vertex.vertex_phase = lane(17, 67, 1.0F);
        one.seconds = lane(113, 1021, 60.0F);
        cases.push_back(one);
    }
    return cases;
}

[[nodiscard]] std::vector<f32> pack(const std::vector<Case>& cases) {
    std::vector<f32> out;
    out.reserve(cases.size() * kCaseFloats);
    for (const Case& one : cases) {
        out.insert(out.end(),
                   {one.wind.wind.x, one.wind.wind.y, one.wind.wind.z, one.wind.phase, one.seconds,
                    one.species.wind_amplitude, one.species.stiffness,
                    static_cast<f32>(terms_for_detail(one.wind.detail)), one.vertex.height_fraction,
                    one.vertex.radial_fraction, one.vertex.vertex_phase,
                    static_cast<f32>(one.instance.yaw) / 65536.0F});
    }
    return out;
}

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
    rhi::BufferHandle buffers[2];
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
    description.name = "wind probe buffer";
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
    rhi::DescriptorBinding bindings[2];
    for (u32 index = 0; index < 2U; ++index) {
        bindings[index].binding = index;
        bindings[index].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[index].count = 1;
        bindings[index].stages = rhi::ShaderStage::Compute;
    }
    rhi::DescriptorSetLayoutDescription set;
    set.name = "wind probe set";
    set.bindings = Span<const rhi::DescriptorBinding>(bindings, 2);
    if (cy::Status made = keep(owned.device.create_descriptor_set_layout(set), owned.set_layout);
        !made) {
        return made;
    }
    const rhi::PushConstantRange range{rhi::ShaderStage::Compute, 0, 16};
    rhi::PipelineLayoutDescription layout;
    layout.name = "wind probe layout";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(&owned.set_layout, 1);
    layout.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    if (cy::Status made = keep(owned.device.create_pipeline_layout(layout), owned.layout); !made) {
        return made;
    }
    rhi::ShaderModuleDescription module;
    module.name = "evaluateWind";
    module.stage = rhi::ShaderStage::Compute;
    module.spirv = Span<const u32>(cy::render_test::kWindProbeSpirv,
                                   std::size(cy::render_test::kWindProbeSpirv));
    module.entry_point = "evaluateWind";
    if (cy::Status made = keep(owned.device.create_shader_module(module), owned.module); !made) {
        return made;
    }
    rhi::ComputePipelineDescription pipeline;
    pipeline.name = "evaluateWind";
    pipeline.layout = owned.layout;
    pipeline.shader = owned.module;
    return keep(owned.device.create_compute_pipeline(pipeline), owned.pipeline);
}

[[nodiscard]] cy::Status dispatch(ProbeResources& owned, u32 count) noexcept {
    rhi::Device& device = owned.device;
    cy::Expected<rhi::DescriptorSetHandle, cy::Error> set =
        device.allocate_descriptor_set(owned.set_layout, false);
    if (!set) {
        return cy::make_unexpected(set.error());
    }
    rhi::DescriptorWrite writes[2];
    for (u32 index = 0; index < 2U; ++index) {
        writes[index].binding = index;
        writes[index].kind = rhi::DescriptorKind::StorageBuffer;
        writes[index].buffer = owned.buffers[index];
    }
    if (cy::Status written =
            device.update_descriptor_set(*set, Span<const rhi::DescriptorWrite>(writes, 2));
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
    const u32 push[4] = {count, 0, 0, 0};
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

[[nodiscard]] cy::Status run_probe(rhi::Device& device, const std::vector<f32>& cases,
                                   std::vector<f32>& answers) {
    const auto count = static_cast<u32>(cases.size() / kCaseFloats);
    answers.assign(static_cast<usize>(count) * kAnswerFloats, 0.0F);
    const u64 bytes = answers.size() * sizeof(f32);
    ProbeResources owned(device);
    if (cy::Status made = create_buffer(owned, 0, cases.data(), cases.size() * sizeof(f32));
        !made) {
        return made;
    }
    if (cy::Status made = create_buffer(owned, 1, nullptr, bytes); !made) {
        return made;
    }
    void* mapped = device.buffer_mapped_pointer(owned.buffers[1]);
    if (mapped == nullptr) {
        return cy::fail(cy::ErrorCode::Internal, "the answer buffer is not mapped");
    }
    std::memset(mapped, 0, bytes);
    if (cy::Status made = create_pipeline(owned); !made) {
        return made;
    }
    if (cy::Status ran = dispatch(owned, count); !ran) {
        return ran;
    }
    std::memcpy(answers.data(), mapped, bytes);
    return cy::ok();
}

}  // namespace

CY_TEST_CASE("the device moves a plant as evaluate_response does, and not at all in still air") {
    cy::render_test::DeviceFixture device("vulkan", "cy_foliage_wind");
    if (!device.is(rhi::BackendKind::Vulkan)) {
        device.report_skip();
        return;
    }
    const std::vector<Case> cases = make_cases();
    std::vector<f32> answers;
    const cy::Status ran = run_probe(device.device(), pack(cases), answers);
    CY_REQUIRE(ran.has_value());

    f32 worst = 0.0F;
    f32 furthest = 0.0F;
    u32 unwritten = 0;
    u32 stirred = 0;
    for (usize index = 0; index < cases.size(); ++index) {
        const Case& one = cases[index];
        const Vec3 expected =
            evaluate_response(one.species, one.wind, one.instance, one.vertex, one.seconds).offset;
        const f32* got = &answers[index * kAnswerFloats];
        unwritten += got[3] == 1.0F ? 0U : 1U;
        const f32 differences[] = {got[0] - expected.x, got[1] - expected.y, got[2] - expected.z};
        for (const f32 difference : differences) {
            worst = std::max(worst, std::fabs(difference));
        }
        furthest = std::max(furthest, std::fabs(expected.x));
        const bool still = one.wind.wind.x == 0.0F && one.wind.wind.z == 0.0F;
        if (still || one.wind.detail == WindDetail::None || one.vertex.height_fraction == 0.0F) {
            stirred += got[0] == 0.0F && got[1] == 0.0F && got[2] == 0.0F ? 0U : 1U;
        }
    }
    CY_TEST_MESSAGE("worst difference ", worst, " m of up to ", furthest, " m");
    CY_CHECK_EQ(unwritten, 0U);
    // Exactly zero: still air, a rigid species and the ground move nothing.
    CY_CHECK_EQ(stirred, 0U);
    // A third of a millimetre, on displacements of up to a metre.
    CY_CHECK_LE(worst, 3.0e-4F);
    CY_CHECK_GT(furthest, 0.3F);
    CY_CHECK_EQ(device.validation_errors(), 0U);
}
