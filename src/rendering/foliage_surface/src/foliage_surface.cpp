// SPDX-License-Identifier: MIT
// foliage_surface.cpp — see foliage_surface.h.

#include <cy/core/math/scalar.h>
#include <cy/rendering/foliage_surface/foliage_surface.h>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <iterator>

#include "foliage_surface_spirv.h"

namespace cy::rendering::foliage {
namespace {

using pipeline::FramePipelineKind;

/// The frame's three sets and the plants'.
constexpr u32 kSetCount = 4;
constexpr u32 kFoliageSet = kSetCount - 1U;
constexpr u32 kFrameBinding = 0;
constexpr u32 kSpeciesBinding = 1;

/// `FoliageFrame` in foliage_surface.slang.
struct FrameWords {
    f32 wind[4];
    f32 previous_wind[4];
    f32 seconds[2];
    u32 cutoff_word;
    u32 transmission_word;
    u32 normal_word;
    u32 openness_word;
    u32 unused[2];
};
static_assert(sizeof(FrameWords) == 64 && offsetof(FrameWords, seconds) == 32 &&
              offsetof(FrameWords, normal_word) == 48);

/// `FoliageSpecies` in foliage_surface.slang.
struct SpeciesWords {
    f32 amplitude;
    f32 stiffness;
    u32 terms;
    u32 unused;
};
static_assert(sizeof(SpeciesWords) == 16);

constexpr FramePipelineKind kKinds[] = {FramePipelineKind::Depth, FramePipelineKind::Shadow,
                                        FramePipelineKind::Opaque};

struct Module {
    const char* name;
    Span<const u32> spirv;
};
const Module kVertexModules[] = {
    {"plant depth vertex", Span<const u32>(kFoliageDepthVertexSpirv)},
    {"plant shadow vertex", Span<const u32>(kFoliageShadowVertexSpirv)},
    {"plant vertex", Span<const u32>(kFoliageForwardVertexSpirv)}};
const Module kFragmentModules[] = {{"plant depth", Span<const u32>(kFoliageDepthFragmentSpirv)},
                                   {"plant shadow", Span<const u32>(kFoliageShadowFragmentSpirv)},
                                   {"plant", Span<const u32>(kFoliageForwardFragmentSpirv)}};
static_assert(std::size(kKinds) == std::size(kVertexModules) &&
              std::size(kKinds) == std::size(kFragmentModules));

template <class Handle>
[[nodiscard]] Status keep(Expected<Handle, Error> made, Handle& into) noexcept {
    if (!made) {
        return make_unexpected(made.error());
    }
    into = *made;
    return ok();
}

/// The culling of a pass over geometry with an inside: `FramePipelines`' own.
[[nodiscard]] rhi::CullMode solid_cull(FramePipelineKind kind) noexcept {
    return kind == FramePipelineKind::Shadow ? rhi::CullMode::Front : rhi::CullMode::Back;
}

}  // namespace

void pack_place(Vec3 normal, const VertexPlace& place, u16 out_normal[4], Vec2& out_uv2) noexcept {
    pipeline::pack_normal_scalars(normal, place.openness, place.phase, out_normal);
    out_uv2 = Vec2{place.height, place.radial};
}

f32 instance_phase(f32 yaw) noexcept {
    const f32 turns = yaw / math::kTwoPi;
    return turns - std::floor(turns);
}

FoliageSurface::~FoliageSurface() {
    destroy();
}

void FoliageSurface::destroy() noexcept {
    if (device_ == nullptr) {
        return;
    }
    for (auto& sides : pipelines_) {
        for (rhi::GraphicsPipelineHandle& pipeline : sides) {
            if (!pipeline.is_null()) {
                device_->destroy_graphics_pipeline(pipeline);
            }
            pipeline = {};
        }
    }
    for (auto* modules : {&vertices_, &fragments_}) {
        for (rhi::ShaderModuleHandle& module : *modules) {
            if (!module.is_null()) {
                device_->destroy_shader_module(module);
            }
            module = {};
        }
    }
    if (!layout_.is_null()) {
        device_->destroy_pipeline_layout(layout_);
    }
    if (!set_layout_.is_null()) {
        device_->destroy_descriptor_set_layout(set_layout_);
    }
    if (!species_.is_null()) {
        device_->destroy_buffer(species_);
    }
    for (rhi::BufferHandle& buffer : frames_) {
        if (!buffer.is_null()) {
            device_->destroy_buffer(buffer);
        }
        buffer = {};
    }
    layout_ = {};
    set_layout_ = {};
    species_ = {};
    placed_once_ = false;
    device_ = nullptr;
}

bool FoliageSurface::supported(const rhi::Device& device) noexcept {
    return device.capabilities().native_shader_format() == rhi::ShaderFormat::Spirv &&
           device.capabilities().limits().max_bound_descriptor_sets >= kSetCount;
}

Status FoliageSurface::create(rhi::Device& device, const pipeline::FramePipelines& pipelines,
                              const MaterialWords& words,
                              Span<const WindResponse> responses) noexcept {
    destroy();
    if (!pipelines.ready() || responses.empty()) {
        return fail(ErrorCode::InvalidArgument,
                    "a foliage surface needs the frame's pipelines and a response a material");
    }
    if (!supported(device)) {
        return fail(ErrorCode::Unsupported,
                    "foliage needs a device that takes SPIR-V and binds four descriptor sets");
    }
    device_ = &device;
    words_ = words;
    Status made = create_modules();
    if (made) {
        made = create_layouts(pipelines);
    }
    if (made) {
        made = create_pipelines(pipelines);
    }
    if (made) {
        made = create_sets(responses);
    }
    if (!made) {
        destroy();
    }
    return made;
}

Status FoliageSurface::create_modules() noexcept {
    const auto create = [this](const Module& source, rhi::ShaderStage stage,
                               rhi::ShaderModuleHandle& out) noexcept {
        rhi::ShaderModuleDescription description;
        description.name = source.name;
        description.stage = stage;
        description.entry_point = "main";
        description.spirv = source.spirv;
        return keep(device_->create_shader_module(description), out);
    };
    for (u32 pass = 0; pass < kPasses; ++pass) {
        if (Status made = create(kVertexModules[pass], rhi::ShaderStage::Vertex, vertices_[pass]);
            !made) {
            return made;
        }
        if (Status made =
                create(kFragmentModules[pass], rhi::ShaderStage::Fragment, fragments_[pass]);
            !made) {
            return made;
        }
    }
    return ok();
}

Status FoliageSurface::create_layouts(const pipeline::FramePipelines& pipelines) noexcept {
    rhi::DescriptorBinding bindings[2];
    for (u32 binding = 0; binding < 2U; ++binding) {
        bindings[binding].binding = binding;
        bindings[binding].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[binding].stages = rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment;
    }
    rhi::DescriptorSetLayoutDescription set;
    set.name = "plants";
    set.bindings = Span<const rhi::DescriptorBinding>(bindings);
    if (Status made = keep(device_->create_descriptor_set_layout(set), set_layout_); !made) {
        return made;
    }
    rhi::DescriptorSetLayoutHandle sets[kSetCount];
    for (u32 index = 0; index < kFoliageSet; ++index) {
        sets[index] = pipelines.set_layout(index);
    }
    sets[kFoliageSet] = set_layout_;
    const rhi::PushConstantRange range{rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, 0,
                                       sizeof(pipeline::DrawPush)};
    rhi::PipelineLayoutDescription layout;
    layout.name = "plants";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(sets);
    layout.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    return keep(device_->create_pipeline_layout(layout), layout_);
}

Status FoliageSurface::create_pipelines(const pipeline::FramePipelines& pipelines) noexcept {
    for (u32 pass = 0; pass < kPasses; ++pass) {
        const rhi::CullMode culls[kSides] = {solid_cull(kKinds[pass]), rhi::CullMode::None};
        for (u32 side = 0; side < kSides; ++side) {
            if (Status made =
                    keep(pipelines.create_surface_variant(kKinds[pass], vertices_[pass], layout_,
                                                          fragments_[pass], culls[side]),
                         pipelines_[pass][side]);
                !made) {
                return made;
            }
        }
    }
    return ok();
}

Status FoliageSurface::create_buffer(const char* name, u64 bytes, rhi::BufferHandle& out) noexcept {
    rhi::BufferDescription description;
    description.name = name;
    description.size = bytes;
    description.usage = rhi::BufferUsage::Storage;
    description.memory = rhi::MemoryUse::Upload;
    if (Status made = keep(device_->create_buffer(description), out); !made) {
        return made;
    }
    return device_->buffer_mapped_pointer(out) != nullptr
               ? ok()
               : fail(ErrorCode::Internal, "a plant buffer is not mapped");
}

Status FoliageSurface::create_sets(Span<const WindResponse> responses) noexcept {
    if (Status made =
            create_buffer("plant species", responses.size() * sizeof(SpeciesWords), species_);
        !made) {
        return made;
    }
    auto* species = static_cast<std::byte*>(device_->buffer_mapped_pointer(species_));
    for (usize index = 0; index < responses.size(); ++index) {
        const SpeciesWords words{responses[index].amplitude, responses[index].stiffness,
                                 responses[index].terms, 0U};
        std::memcpy(species + (index * sizeof(words)), &words, sizeof(words));
    }
    for (u32 slot = 0; slot < rhi::kMaxFramesInFlight; ++slot) {
        if (Status made = create_buffer("plant wind", sizeof(FrameWords), frames_[slot]); !made) {
            return made;
        }
        if (Status made = keep(device_->allocate_descriptor_set(set_layout_, false), sets_[slot]);
            !made) {
            return made;
        }
        rhi::DescriptorWrite writes[2];
        writes[0].binding = kFrameBinding;
        writes[0].kind = rhi::DescriptorKind::StorageBuffer;
        writes[0].buffer = frames_[slot];
        writes[1].binding = kSpeciesBinding;
        writes[1].kind = rhi::DescriptorKind::StorageBuffer;
        writes[1].buffer = species_;
        if (Status written = device_->update_descriptor_set(
                sets_[slot], Span<const rhi::DescriptorWrite>(writes));
            !written) {
            return written;
        }
    }
    return ok();
}

void FoliageSurface::place(u32 slot, const WindFrame& wind) noexcept {
    const WindFrame before = placed_once_ ? placed_ : wind;
    placed_ = wind;
    placed_once_ = true;
    slot_ = slot % rhi::kMaxFramesInFlight;
    const FrameWords words{{wind.wind.x, wind.wind.y, wind.wind.z, wind.phase},
                           {before.wind.x, before.wind.y, before.wind.z, before.phase},
                           {wind.seconds, before.seconds},
                           words_.alpha_cutoff,
                           words_.subsurface_color,
                           words_.normal_texture,
                           words_.openness_texture,
                           {}};
    std::memcpy(device_->buffer_mapped_pointer(frames_[slot_]), &words, sizeof(words));
}

bool FoliageSurface::select(FramePipelineKind kind, bool two_sided,
                            pipeline::DrawPipelineSelection& out) const noexcept {
    for (u32 pass = 0; pass < kPasses; ++pass) {
        if (kKinds[pass] == kind) {
            out.pipeline = pipelines_[pass][two_sided ? 1U : 0U];
            out.layout = layout_;
            out.material_set = sets_[slot_];
            out.vertex_streams = pipeline::kForwardPassStreamCount;
            out.instanced = true;
            return true;
        }
    }
    return false;
}

}  // namespace cy::rendering::foliage
