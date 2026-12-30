// SPDX-License-Identifier: MIT
// model_surface.cpp — see model_surface.h.

#include <cy/rendering/model_surface/model_surface.h>

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>

#include "model_surface_spirv.h"

namespace cy::rendering::model {
namespace {

using pipeline::FramePipelineKind;
using pipeline::SeeThroughEffect;

/// The frame's three sets and the materials' rows.
constexpr u32 kSetCount = 4;
constexpr u32 kRowSet = kSetCount - 1U;

/// `ModelSurfaceRow` in model_surface.slang.
struct SurfaceRow {
    f32 cutoff = 0.0F;
    u32 wrap = 0;
    u32 two_sided = 0;
    f32 transmission = 0.0F;
    u32 texels[kMapCount] = {};
};
static_assert(sizeof(SurfaceRow) == 32 && offsetof(SurfaceRow, texels) == 16);

constexpr FramePipelineKind kKinds[] = {FramePipelineKind::Depth, FramePipelineKind::Shadow,
                                        FramePipelineKind::Opaque};

struct Module {
    const char* name;
    Span<const u32> spirv;
};
const Module kVertexModules[][3] = {
    {{"model depth vertex", Span<const u32>(kModelDepthVertexSpirv)},
     {"model shadow vertex", Span<const u32>(kModelShadowVertexSpirv)},
     {"model vertex", Span<const u32>(kModelForwardVertexSpirv)}},
    {{"skinned model depth vertex", Span<const u32>(kModelSkinnedDepthVertexSpirv)},
     // The shadow map reads no normal, which is all that differs.
     {"skinned model shadow vertex", Span<const u32>(kModelShadowVertexSpirv)},
     {"skinned model vertex", Span<const u32>(kModelSkinnedForwardVertexSpirv)}}};
const Module kFragmentModules[] = {{"model depth", Span<const u32>(kModelDepthFragmentSpirv)},
                                   {"model shadow", Span<const u32>(kModelShadowFragmentSpirv)},
                                   {"model", Span<const u32>(kModelForwardFragmentSpirv)}};

/// The light a see-through surface sends, and what it leaves of the picture behind.
const Module kSeeThroughModules[] = {
    {"model see-through", Span<const u32>(kModelSeeThroughFragmentSpirv)},
    {"model tint", Span<const u32>(kModelTintFragmentSpirv)}};

/// The alpha from which a blended texel is in the shadow map.
constexpr f32 kCastsFrom = 0.5F;

/// The surroundings as the shader has them.
using SurroundingsBlock = Vec4[3];

template <class Handle>
[[nodiscard]] Status keep(Expected<Handle, Error> made, Handle& into) noexcept {
    if (!made) {
        return make_unexpected(made.error());
    }
    into = *made;
    return ok();
}

/// The culling of a surface with one side: `FramePipelines`' own.
[[nodiscard]] rhi::CullMode solid_cull(FramePipelineKind kind) noexcept {
    return kind == FramePipelineKind::Shadow ? rhi::CullMode::Front : rhi::CullMode::Back;
}

[[nodiscard]] SurfaceRow row_of(const SurfaceTraits& traits) noexcept {
    SurfaceRow row;
    row.cutoff = traits.cutoff;
    if (traits.see_through != SeeThrough::None) {
        // Which is how the shader tells the two alphas from one another.
        const bool cover = traits.see_through == SeeThrough::Blend || traits.alpha_is_cover;
        row.cutoff = cover ? kCastsFrom : 0.0F;
        row.transmission = traits.see_through == SeeThrough::Glass ? traits.transmission : 0.0F;
    }
    row.two_sided = traits.two_sided ? 1U : 0U;
    for (u32 map = 0; map < kMapCount; ++map) {
        const MapTraits& from = traits.maps[map];
        const u32 modes = static_cast<u32>(from.u) | (static_cast<u32>(from.v) << 2U);
        row.wrap |= modes << (map * 4U);
        row.texels[map] = std::min(from.width, 0xFFFFU) | (std::min(from.height, 0xFFFFU) << 16U);
    }
    return row;
}

}  // namespace

bool SurfaceTraits::wraps() const noexcept {
    return std::ranges::any_of(
        maps, [](const MapTraits& map) { return map.u != Wrap::Repeat || map.v != Wrap::Repeat; });
}

ModelSurface::~ModelSurface() {
    destroy();
}

void ModelSurface::destroy() noexcept {
    if (device_ == nullptr) {
        return;
    }
    const auto release = [this](auto& handle, auto method) {
        if (!handle.is_null()) {
            (device_->*method)(handle);
        }
        handle = {};
    };
    for (u32 vertex = 0; vertex < kVertexKinds; ++vertex) {
        for (u32 pass = 0; pass < kPasses; ++pass) {
            for (rhi::GraphicsPipelineHandle& pipeline : pipelines_[vertex][pass]) {
                release(pipeline, &rhi::Device::destroy_graphics_pipeline);
            }
            release(vertices_[vertex][pass], &rhi::Device::destroy_shader_module);
        }
        for (auto& effect : see_through_[vertex]) {
            for (rhi::GraphicsPipelineHandle& pipeline : effect) {
                release(pipeline, &rhi::Device::destroy_graphics_pipeline);
            }
        }
    }
    for (rhi::ShaderModuleHandle& module : fragments_) {
        release(module, &rhi::Device::destroy_shader_module);
    }
    for (rhi::ShaderModuleHandle& module : see_through_fragments_) {
        release(module, &rhi::Device::destroy_shader_module);
    }
    release(layout_, &rhi::Device::destroy_pipeline_layout);
    release(set_layout_, &rhi::Device::destroy_descriptor_set_layout);
    for (rhi::BufferHandle& buffer : rows_) {
        release(buffer, &rhi::Device::destroy_buffer);
    }
    for (rhi::BufferHandle& buffer : about_) {
        release(buffer, &rhi::Device::destroy_buffer);
    }
    device_ = nullptr;
}

bool ModelSurface::supported(const rhi::Device& device) noexcept {
    return device.capabilities().native_shader_format() == rhi::ShaderFormat::Spirv &&
           device.capabilities().limits().max_bound_descriptor_sets >= kSetCount;
}

Status ModelSurface::create(rhi::Device& device, const pipeline::FramePipelines& pipelines,
                            u32 materials, bool skinned) noexcept {
    destroy();
    if (!pipelines.ready() || materials == 0) {
        return fail(ErrorCode::InvalidArgument,
                    "a model surface needs the frame's pipelines and a material slot");
    }
    if (!supported(device)) {
        return fail(ErrorCode::Unsupported,
                    "a model surface needs a device that takes SPIR-V and binds four sets");
    }
    device_ = &device;
    Status made = create_modules();
    if (made) {
        made = create_layouts(pipelines);
    }
    if (made) {
        made = create_pipelines(pipelines, skinned);
    }
    if (made) {
        made = create_sets(materials);
    }
    if (!made) {
        destroy();
    }
    return made;
}

Status ModelSurface::create_modules() noexcept {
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
        for (u32 vertex = 0; vertex < kVertexKinds; ++vertex) {
            if (Status made = create(kVertexModules[vertex][pass], rhi::ShaderStage::Vertex,
                                     vertices_[vertex][pass]);
                !made) {
                return made;
            }
        }
        if (Status made =
                create(kFragmentModules[pass], rhi::ShaderStage::Fragment, fragments_[pass]);
            !made) {
            return made;
        }
    }
    for (usize index = 0; index < std::size(kSeeThroughModules); ++index) {
        if (Status made = create(kSeeThroughModules[index], rhi::ShaderStage::Fragment,
                                 see_through_fragments_[index]);
            !made) {
            return made;
        }
    }
    return ok();
}

Status ModelSurface::create_layouts(const pipeline::FramePipelines& pipelines) noexcept {
    rhi::DescriptorBinding bindings[2];
    for (u32 index = 0; index < 2; ++index) {
        bindings[index].binding = index;
        bindings[index].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[index].stages = rhi::ShaderStage::Fragment;
    }
    rhi::DescriptorSetLayoutDescription set;
    set.name = "model surfaces";
    set.bindings = Span<const rhi::DescriptorBinding>(bindings);
    if (Status made = keep(device_->create_descriptor_set_layout(set), set_layout_); !made) {
        return made;
    }
    rhi::DescriptorSetLayoutHandle sets[kSetCount];
    for (u32 index = 0; index < kRowSet; ++index) {
        sets[index] = pipelines.set_layout(index);
    }
    sets[kRowSet] = set_layout_;
    const rhi::PushConstantRange range{rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, 0,
                                       sizeof(pipeline::DrawPush)};
    rhi::PipelineLayoutDescription layout;
    layout.name = "model surfaces";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(sets);
    layout.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    return keep(device_->create_pipeline_layout(layout), layout_);
}

Status ModelSurface::create_pipelines(const pipeline::FramePipelines& pipelines,
                                      bool skinned) noexcept {
    for (u32 vertex = 0; vertex < (skinned ? 2U : 1U); ++vertex) {
        for (u32 pass = 0; pass < kPasses; ++pass) {
            const rhi::CullMode culls[kSides] = {solid_cull(kKinds[pass]), rhi::CullMode::None};
            for (u32 side = 0; side < kSides; ++side) {
                if (Status made = keep(pipelines.create_surface_variant(
                                           kKinds[pass], vertices_[vertex][pass], layout_,
                                           fragments_[pass], culls[side], vertex == 1U),
                                       pipelines_[vertex][pass][side]);
                    !made) {
                    return made;
                }
            }
        }
        if (Status made = create_see_through(pipelines, vertex); !made) {
            return made;
        }
    }
    return ok();
}

Status ModelSurface::create_see_through(const pipeline::FramePipelines& pipelines,
                                        u32 vertex) noexcept {
    constexpr rhi::CullMode kFaces[kSides] = {rhi::CullMode::Front, rhi::CullMode::Back};
    for (u32 effect = 0; effect < kEffects; ++effect) {
        const auto which = static_cast<SeeThroughEffect>(effect);
        for (u32 side = 0; side < kSides; ++side) {
            if (Status made =
                    keep(pipelines.create_see_through_variant(
                             vertices_[vertex][kPasses - 1U], layout_,
                             see_through_fragments_[which == SeeThroughEffect::Tint ? 1 : 0], which,
                             kFaces[side], vertex == 1U),
                         see_through_[vertex][effect][side]);
                !made) {
                return made;
            }
        }
    }
    return ok();
}

Status ModelSurface::create_sets(u32 materials) noexcept {
    capacity_ = materials;
    rhi::BufferDescription about;
    about.name = "model surroundings";
    about.size = sizeof(SurroundingsBlock);
    about.usage = rhi::BufferUsage::Storage;
    about.memory = rhi::MemoryUse::Upload;
    rhi::BufferDescription description;
    description.name = "model surface rows";
    description.size = u64{materials} * sizeof(SurfaceRow);
    description.usage = rhi::BufferUsage::Storage;
    description.memory = rhi::MemoryUse::Upload;
    for (u32 slot = 0; slot < rhi::kMaxFramesInFlight; ++slot) {
        if (Status made = keep(device_->create_buffer(description), rows_[slot]); !made) {
            return made;
        }
        if (Status made = keep(device_->create_buffer(about), about_[slot]); !made) {
            return made;
        }
        if (device_->buffer_mapped_pointer(rows_[slot]) == nullptr ||
            device_->buffer_mapped_pointer(about_[slot]) == nullptr) {
            return fail(ErrorCode::Internal, "a model surface buffer is not mapped");
        }
        if (Status made = keep(device_->allocate_descriptor_set(set_layout_, false), sets_[slot]);
            !made) {
            return made;
        }
        rhi::DescriptorWrite writes[2];
        for (u32 index = 0; index < 2; ++index) {
            writes[index].binding = index;
            writes[index].kind = rhi::DescriptorKind::StorageBuffer;
            writes[index].buffer = index == 0 ? rows_[slot] : about_[slot];
        }
        if (Status written = device_->update_descriptor_set(
                sets_[slot], Span<const rhi::DescriptorWrite>(writes));
            !written) {
            return written;
        }
    }
    return ok();
}

void ModelSurface::set(u32 slot, const SurfaceTraits& traits) {
    if (slot >= traits_.size()) {
        if (!traits.any()) {
            return;
        }
        traits_.resize(usize{slot} + 1U);
    }
    traits_[slot] = traits;
}

bool ModelSurface::wanted() const noexcept {
    return std::ranges::any_of(traits_, &SurfaceTraits::any);
}

SeeThrough ModelSurface::see_through(u32 material) const noexcept {
    const bool held = device_ != nullptr && material < traits_.size() && material < capacity_;
    return held ? traits_[material].see_through : SeeThrough::None;
}

bool ModelSurface::casts_when_opaque(u32 material) const noexcept {
    return see_through(material) != SeeThrough::None && traits_[material].casts_when_opaque();
}

bool ModelSurface::sees_through() const noexcept {
    return device_ != nullptr && std::ranges::any_of(traits_, [](const SurfaceTraits& traits) {
               return traits.see_through != SeeThrough::None;
           });
}

void ModelSurface::place(u32 slot) noexcept {
    if (device_ == nullptr) {
        return;
    }
    slot_ = slot % rhi::kMaxFramesInFlight;
    auto* rows = static_cast<std::byte*>(device_->buffer_mapped_pointer(rows_[slot_]));
    const usize count = std::min<usize>(traits_.size(), capacity_);
    for (usize index = 0; index < count; ++index) {
        const SurfaceRow row = row_of(traits_[index]);
        std::memcpy(rows + (index * sizeof(row)), &row, sizeof(row));
    }
}

void ModelSurface::surround(const Surroundings& light) noexcept {
    if (device_ == nullptr) {
        return;
    }
    SurroundingsBlock about;
    const Vec3 colours[] = {light.zenith, light.horizon, light.ground};
    for (usize index = 0; index < std::size(colours); ++index) {
        about[index] = Vec4{colours[index].x, colours[index].y, colours[index].z, 0.0F};
    }
    std::memcpy(device_->buffer_mapped_pointer(about_[slot_]), &about, sizeof(about));
}

void ModelSurface::select_see_through(const SurfaceTraits& traits, u32 vertex,
                                      pipeline::DrawPipelineSelection& out) const noexcept {
    // The far side before the near one, and where it is glass each dims before it adds.
    rhi::GraphicsPipelineHandle drawn[1U + pipeline::DrawPipelineSelection::kMaxRepeats];
    u8 count = 0;
    const auto& effects = see_through_[vertex];
    for (u32 side = traits.two_sided ? 0U : 1U; side < kSides; ++side) {
        if (traits.see_through == SeeThrough::Glass) {
            drawn[count++] = effects[static_cast<usize>(SeeThroughEffect::Tint)][side];
            drawn[count++] = effects[static_cast<usize>(SeeThroughEffect::Add)][side];
        } else {
            drawn[count++] = effects[static_cast<usize>(SeeThroughEffect::Cover)][side];
        }
    }
    out.pipeline = drawn[0];
    out.again_count = static_cast<u8>(count - 1U);
    std::copy_n(drawn + 1, out.again_count, out.again);
}

bool ModelSurface::select(FramePipelineKind kind, u32 material, bool skinned,
                          pipeline::DrawPipelineSelection& out) const noexcept {
    if (device_ == nullptr || material >= traits_.size() || material >= capacity_) {
        return false;
    }
    const SurfaceTraits& traits = traits_[material];
    const u32 vertex = skinned ? 1U : 0U;
    if (kind == FramePipelineKind::Transparent && traits.see_through != SeeThrough::None) {
        select_see_through(traits, vertex, out);
    } else {
        const auto* found = std::ranges::find(kKinds, kind);
        // How a texture wraps is nothing to the prepass's or the shadow map's.
        const bool drawn = kind == FramePipelineKind::Opaque
                               ? traits.any()
                               : traits.changes_cover() || traits.casts_when_opaque();
        if (!drawn || found == std::end(kKinds)) {
            return false;
        }
        out.pipeline = pipelines_[vertex][found - std::begin(kKinds)][traits.two_sided ? 1U : 0U];
    }
    if (out.pipeline.is_null()) {
        return false;
    }
    out.layout = layout_;
    out.material_set = sets_[slot_];
    out.vertex_streams = pipeline::kForwardPassStreamCount;
    out.skinned = skinned;
    return true;
}

}  // namespace cy::rendering::model
