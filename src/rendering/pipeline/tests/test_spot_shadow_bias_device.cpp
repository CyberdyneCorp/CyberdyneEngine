// SPDX-License-Identifier: MIT
// render.spot_shadow_bias — `cy/spot_shadow_bias.slang` on a device, told of a surface as a frame
// may be told of it: by a plane that is not quite its own, or by a normal that is not.
//
// THE PLANE CANNOT BE MADE WRONG ON EVERY DEVICE, which is why this asks the rule and not a
// picture. On a Metal device three pixels of a ball lay in shadow on faces the lamp lights, beside
// a triangle's edge; a plane 4 to 10 degrees off does that, since it can seem to face from the lamp
// and the lookup was then moved into the ball instead of off it.

#include <cy/core/math/scalar.h>
#include <cy/core/math/vec.h>
#include <cy/test/test.h>

#include "device.h"
#include "shaders/spot_bias_probe_spirv.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <vector>

namespace {

namespace rhi = cy::rhi;
using cy::f32;
using cy::Span;
using cy::u32;
using cy::u64;
using cy::u8;
using cy::usize;
using cy::Vec3;

constexpr u32 kCaseFloats = 12;
constexpr u32 kAnswerFloats = 4;
/// `cy/frame.slang`'s, texels.
constexpr f32 kReach = 2.0F;

/// What the shader is told, and the surface as it is.
struct Case {
    Vec3 surface;
    Vec3 plane;
    Vec3 normal;
    Vec3 towards;
};

[[nodiscard]] f32 lane(u32 index, u32 step, u32 modulus) {
    return static_cast<f32>((index * step) % modulus) / static_cast<f32>(modulus);
}

/// `from` turned by `angle` radians, towards a direction round it that `turn` picks.
[[nodiscard]] Vec3 leaning(Vec3 from, f32 angle, f32 turn) {
    const Vec3 any = std::fabs(from.y) > 0.9F ? Vec3{1.0F, 0.0F, 0.0F} : Vec3{0.0F, 1.0F, 0.0F};
    const Vec3 right = normalize(cross(from, any));
    const Vec3 up = cross(right, from);
    const f32 round = turn * 2.0F * cy::math::kPi;
    const Vec3 aside = (right * std::cos(round)) + (up * std::sin(round));
    return (from * std::cos(angle)) + (aside * std::sin(angle));
}

/// Surfaces that face the light by 0 to 89 degrees; the plane or the normal up to `most` radians
/// off.
[[nodiscard]] std::vector<Case> make_cases(bool plane_is_wrong, f32 most) {
    std::vector<Case> cases;
    for (u32 index = 0; index < 8192U; ++index) {
        Case one;
        one.surface = leaning(Vec3{0.0F, 0.0F, 1.0F}, lane(index, 71, 211) * cy::math::kPi,
                              lane(index, 43, 199));
        const f32 slope = lane(index, 61, 101) * 89.0F / 180.0F * cy::math::kPi;
        one.towards = leaning(one.surface, slope, lane(index, 29, 89));
        const Vec3 told = leaning(one.surface, lane(index, 37, 97) * most, lane(index, 53, 151));
        // The derivatives give a plane whichever way round.
        const f32 way = index % 2U == 0U ? 1.0F : -1.0F;
        one.plane = (plane_is_wrong ? told : one.surface) * way;
        one.normal = plane_is_wrong ? one.surface : told;
        // The frame asks only where the shading normal faces the light.
        if (dot(one.normal, one.towards) > 0.0F) {
            cases.push_back(one);
        }
    }
    return cases;
}

[[nodiscard]] std::vector<f32> pack(const std::vector<Case>& cases) {
    std::vector<f32> out;
    out.reserve(cases.size() * kCaseFloats);
    for (const Case& one : cases) {
        out.insert(out.end(),
                   {one.plane.x, one.plane.y, one.plane.z, kReach, one.normal.x, one.normal.y,
                    one.normal.z, 0.0F, one.towards.x, one.towards.y, one.towards.z, 0.0F});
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
    description.name = "spot bias probe buffer";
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
    set.name = "spot bias probe set";
    set.bindings = Span<const rhi::DescriptorBinding>(bindings, 2);
    if (cy::Status made = keep(owned.device.create_descriptor_set_layout(set), owned.set_layout);
        !made) {
        return made;
    }
    const rhi::PushConstantRange range{rhi::ShaderStage::Compute, 0, 16};
    rhi::PipelineLayoutDescription layout;
    layout.name = "spot bias probe layout";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(&owned.set_layout, 1);
    layout.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    if (cy::Status made = keep(owned.device.create_pipeline_layout(layout), owned.layout); !made) {
        return made;
    }
    rhi::ShaderModuleDescription module;
    module.name = "spotShadowOffsets";
    module.stage = rhi::ShaderStage::Compute;
    module.spirv = Span<const u32>(cy::render_test::kSpotBiasProbeSpirv,
                                   std::size(cy::render_test::kSpotBiasProbeSpirv));
    module.entry_point = "spotShadowOffsets";
    if (cy::Status made = keep(owned.device.create_shader_module(module), owned.module); !made) {
        return made;
    }
    rhi::ComputePipelineDescription pipeline;
    pipeline.name = "spotShadowOffsets";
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

/// Texels by which the offset falls short of clearing the surface, at worst, and its longest.
struct Outcome {
    f32 short_by = -1.0e9F;
    f32 longest = 0.0F;
    u32 unwritten = 0;
};

[[nodiscard]] Outcome outcome_of(rhi::Device& device, const std::vector<Case>& cases) {
    std::vector<f32> answers;
    const cy::Status ran = run_probe(device, pack(cases), answers);
    CY_REQUIRE(ran.has_value());
    Outcome outcome;
    for (usize index = 0; index < cases.size(); ++index) {
        const f32* got = &answers[index * kAnswerFloats];
        const Vec3 offset{got[0], got[1], got[2]};
        const f32 cosine = dot(cases[index].surface, cases[index].towards);
        const f32 needed = kReach * std::sqrt(std::max(0.0F, 1.0F - (cosine * cosine)));
        outcome.short_by = std::max(outcome.short_by, needed - dot(offset, cases[index].surface));
        outcome.longest = std::max(outcome.longest, length(offset));
        outcome.unwritten += got[3] == 1.0F ? 0U : 1U;
    }
    return outcome;
}

}  // namespace

CY_TEST_CASE("a lookup clears the surface when its plane or its normal is wrong, and not by much") {
    cy::render_test::DeviceFixture device("vulkan", "cy_spot_shadow_bias");
    if (!device.is(rhi::BackendKind::Vulkan)) {
        device.report_skip();
        return;
    }
    constexpr f32 kDegree = cy::math::kPi / 180.0F;
    struct Told {
        const char* what = "";
        bool plane_is_wrong = false;
        f32 most = 0.0F;
        f32 longest = 0.0F;
    };
    // Told right, it is the plane's own offset, no longer than the filter reaches.
    for (const Told& told :
         {Told{"both right", true, 0.0F, kReach},
          Told{"the plane up to 12 degrees off", true, 12.0F * kDegree, 2.3F},
          Told{"the plane up to 90 degrees off", true, 90.0F * kDegree, 4.0F},
          Told{"the normal up to 80 degrees off", false, 80.0F * kDegree, 4.0F}}) {
        const std::vector<Case> cases = make_cases(told.plane_is_wrong, told.most);
        const Outcome outcome = outcome_of(device.device(), cases);
        std::printf("%s: %zu cases, short by %.4f texels at worst, the longest %.3f\n", told.what,
                    cases.size(), static_cast<double>(outcome.short_by),
                    static_cast<double>(outcome.longest));
        CY_CHECK_GT(cases.size(), 4000U);
        CY_CHECK_EQ(outcome.unwritten, 0U);
        CY_CHECK_LE(outcome.short_by, 0.01F);
        CY_CHECK_LE(outcome.longest, told.longest + 0.01F);
    }
    CY_CHECK_EQ(device.validation_errors(), 0U);
}
