// The pipeline state objects the frame's passes bind. M8.c task 1b.1.

#include <cy/rendering/pipeline/frame_pipelines.h>

#include "frame_msl.h"
#include "frame_spirv.h"

#include <cy/core/math/vec.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

namespace cy::rendering::pipeline {
namespace {

template <typename T, usize N>
[[nodiscard]] Span<const u32> words(const T (&module)[N]) noexcept {
    return Span<const u32>(module, N);
}

/// One binding of the view set. All seven are visible to both stages: the depth pipeline reads the
/// frame block and the instance rows in its vertex stage, and the forward one reads the material
/// table in its fragment stage, so a per-stage split would be two layouts describing one buffer.
[[nodiscard]] rhi::DescriptorBinding view_binding(u32 binding, rhi::DescriptorKind kind) noexcept {
    rhi::DescriptorBinding entry;
    entry.binding = binding;
    entry.kind = kind;
    entry.count = 1;
    entry.stages = rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment;
    return entry;
}

[[nodiscard]] bool sample_count_is_legal(u32 samples) noexcept {
    return samples == 1 || samples == 2 || samples == 4 || samples == 8;
}

/// IEEE 754 binary32 to binary16, round-to-nearest-even, with no intrinsic and no library.
///
/// Written out because the engine has no half type: `core-math` carries `f32` and `f64` and
/// nothing between them, and the one place a half is needed is a vertex attribute format. Denormals
/// flush to zero, which is what every consumer of a normal vector wants and what the hardware does
/// on the read side anyway.
[[nodiscard]] u16 to_half(f32 value) noexcept {
    u32 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    const u32 sign = (bits >> 16U) & 0x8000U;
    i32 exponent = static_cast<i32>((bits >> 23U) & 0xFFU) - 127 + 15;
    u32 mantissa = bits & 0x007FFFFFU;
    if (exponent >= 0x1F) {
        return static_cast<u16>(sign | 0x7C00U | (mantissa != 0 ? 0x0200U : 0U));
    }
    if (exponent <= 0) {
        return static_cast<u16>(sign);
    }
    // Round to nearest even on the ten bits kept.
    const u32 rounded = mantissa + 0x00000FFFU + ((mantissa >> 13U) & 1U);
    if ((rounded & 0x00800000U) != 0) {
        ++exponent;
        mantissa = 0;
    } else {
        mantissa = rounded;
    }
    if (exponent >= 0x1F) {
        return static_cast<u16>(sign | 0x7C00U);
    }
    return static_cast<u16>(sign | (static_cast<u32>(exponent) << 10U) | (mantissa >> 13U));
}

/// The octahedral encoding `cy/packing.slang`'s `decodeOctahedral` inverts.
///
/// The [0, 1] range is the standard library's, not a choice made here: `encodeOctahedral` ends with
/// `* 0.5 + 0.5` and `decodeOctahedral` begins with `* 2.0 - 1.0`, so this function has to end the
/// same way or every normal in the frame is folded through the wrong octant.
[[nodiscard]] Vec2 encode_octahedral(Vec3 vector) noexcept {
    const f32 length = std::fabs(vector.x) + std::fabs(vector.y) + std::fabs(vector.z);
    const f32 scale = length > 0.0F ? 1.0F / length : 0.0F;
    f32 x = vector.x * scale;
    f32 y = vector.y * scale;
    if (vector.z < 0.0F) {
        const f32 folded_x = (1.0F - std::fabs(y)) * (x >= 0.0F ? 1.0F : -1.0F);
        const f32 folded_y = (1.0F - std::fabs(x)) * (y >= 0.0F ? 1.0F : -1.0F);
        x = folded_x;
        y = folded_y;
    }
    return Vec2{(x * 0.5F) + 0.5F, (y * 0.5F) + 0.5F};
}

}  // namespace

void pack_normal_stream(Vec3 normal, Vec3 tangent, u16 out[4]) noexcept {
    const Vec2 encoded_normal = encode_octahedral(normal);
    const Vec2 encoded_tangent = encode_octahedral(tangent);
    out[0] = to_half(encoded_normal.x);
    out[1] = to_half(encoded_normal.y);
    out[2] = to_half(encoded_tangent.x);
    out[3] = to_half(encoded_tangent.y);
}

void pack_normal_scalars(Vec3 normal, f32 first, f32 second, u16 out[4]) noexcept {
    const Vec2 encoded = encode_octahedral(normal);
    out[0] = to_half(encoded.x);
    out[1] = to_half(encoded.y);
    out[2] = to_half(first);
    out[3] = to_half(second);
}

const char* frame_pipeline_kind_name(FramePipelineKind kind) noexcept {
    switch (kind) {
        case FramePipelineKind::Depth:
            return "depth";
        case FramePipelineKind::Opaque:
            return "opaque";
        case FramePipelineKind::Transparent:
            return "transparent";
        case FramePipelineKind::Resolve:
            return "resolve";
        case FramePipelineKind::Temporal:
            return "temporal";
        case FramePipelineKind::Shadow:
            return "shadow";
        case FramePipelineKind::Count:
            break;
    }
    return "unknown";
}

FramePipelines::~FramePipelines() {
    shutdown();
}

rhi::DescriptorSetLayoutHandle FramePipelines::set_layout(u32 set) const noexcept {
    if (set >= kSetCount) {
        return rhi::DescriptorSetLayoutHandle{};
    }
    return sets_[set];
}

rhi::GraphicsPipelineHandle FramePipelines::pipeline(FramePipelineKind kind) const noexcept {
    const auto index = static_cast<u32>(kind);
    if (index >= kFramePipelineKindCount) {
        return rhi::GraphicsPipelineHandle{};
    }
    return pipelines_[index];
}

rhi::GraphicsPipelineHandle FramePipelines::skinned_pipeline(
    FramePipelineKind kind) const noexcept {
    if (!setup_.skinned) {
        return rhi::GraphicsPipelineHandle{};
    }
    if (kind == FramePipelineKind::Shadow) {
        return pipelines_[static_cast<u32>(FramePipelineKind::Shadow)];
    }
    const auto index = static_cast<u32>(kind);
    return index < kFramePipelineKindCount ? skinned_[index] : rhi::GraphicsPipelineHandle{};
}

rhi::GraphicsPipelineHandle FramePipelines::viewmodel_pipeline(FramePipelineKind kind,
                                                               bool skinned) const noexcept {
    if (!setup_.viewmodel || (skinned && !setup_.skinned)) {
        return rhi::GraphicsPipelineHandle{};
    }
    if (kind == FramePipelineKind::Shadow) {
        return pipelines_[static_cast<u32>(FramePipelineKind::Shadow)];
    }
    const auto index = static_cast<u32>(kind);
    if (index >= kFramePipelineKindCount) {
        return rhi::GraphicsPipelineHandle{};
    }
    return skinned ? skinned_viewmodel_[index] : viewmodel_[index];
}

Expected<rhi::GraphicsPipelineHandle, Error> FramePipelines::create_vertex_variant(
    FramePipelineKind kind, rhi::ShaderModuleHandle vertex, rhi::PipelineLayoutHandle layout,
    rhi::ShaderModuleHandle fragment) const noexcept {
    if (!ready_ || vertex.is_null() || layout.is_null()) {
        return fail(ErrorCode::InvalidArgument,
                    "vertex variant requires a ready frame and shaders");
    }
    if (kind == FramePipelineKind::Shadow) {
        if (!fragment.is_null()) {
            return fail(ErrorCode::InvalidArgument, "shadow variant has a fixed fragment output");
        }
        return make_shadow_pipeline(*device_, vertex, layout, true);
    }
    if (kind != FramePipelineKind::Depth && kind != FramePipelineKind::Opaque &&
        kind != FramePipelineKind::Transparent) {
        return fail(ErrorCode::InvalidArgument, "vertex variant requires a geometry pass");
    }
    if (kind == FramePipelineKind::Depth && !fragment.is_null()) {
        return fail(ErrorCode::InvalidArgument, "depth variant has a fixed fragment output");
    }
    return make_geometry_pipeline(*device_, setup_, kind, vertex, layout, true, fragment);
}

Expected<rhi::GraphicsPipelineHandle, Error> FramePipelines::create_surface_variant(
    FramePipelineKind kind, rhi::ShaderModuleHandle vertex, rhi::PipelineLayoutHandle layout,
    rhi::ShaderModuleHandle fragment, rhi::CullMode cull, bool skinned) const noexcept {
    if (!ready_ || vertex.is_null() || layout.is_null() || fragment.is_null()) {
        return fail(ErrorCode::InvalidArgument,
                    "surface variant requires a ready frame and both shaders");
    }
    if (kind == FramePipelineKind::Shadow) {
        return make_shadow_pipeline(*device_, vertex, layout, true, fragment, cull, skinned);
    }
    if (kind != FramePipelineKind::Depth && kind != FramePipelineKind::Opaque) {
        return fail(ErrorCode::InvalidArgument,
                    "surface variant requires the depth, shadow or opaque pass");
    }
    return make_geometry_pipeline(*device_, setup_, kind, vertex, layout, true, fragment, skinned,
                                  cull);
}

Expected<rhi::GraphicsPipelineHandle, Error> FramePipelines::create_see_through_variant(
    rhi::ShaderModuleHandle vertex, rhi::PipelineLayoutHandle layout,
    rhi::ShaderModuleHandle fragment, SeeThroughEffect effect, rhi::CullMode cull,
    bool skinned) const noexcept {
    if (!ready_ || vertex.is_null() || layout.is_null() || fragment.is_null()) {
        return fail(ErrorCode::InvalidArgument,
                    "see-through variant requires a ready frame and both shaders");
    }
    return make_geometry_pipeline(*device_, setup_, FramePipelineKind::Transparent, vertex, layout,
                                  true, fragment, skinned, cull, &effect);
}

Status FramePipelines::create_modules(rhi::Device& device) noexcept {
    struct Request {
        const char* name;
        rhi::ShaderStage stage;
        const char* msl_entry;
        Span<const u32> spirv;
        const char* msl;
        usize msl_bytes;
        rhi::ShaderModuleHandle* out;
    };
    const Request requests[] = {
        {"cy frame depth vertex", rhi::ShaderStage::Vertex, "cyDepthVertex",
         words(kFrameDepthVertexSpirv), kFrameDepthVertexMsl, sizeof(kFrameDepthVertexMsl) - 1,
         &depth_vertex_},
        {"cy frame depth fragment", rhi::ShaderStage::Fragment, "cyDepthFragment",
         words(kFrameDepthFragmentSpirv), kFrameDepthFragmentMsl,
         sizeof(kFrameDepthFragmentMsl) - 1, &depth_fragment_},
        {"cy frame shadow vertex", rhi::ShaderStage::Vertex, "cyShadowVertex",
         words(kFrameShadowVertexSpirv), kFrameShadowVertexMsl, sizeof(kFrameShadowVertexMsl) - 1,
         &shadow_vertex_},
        {"cy frame shadow fragment", rhi::ShaderStage::Fragment, "cyShadowFragment",
         words(kFrameShadowFragmentSpirv), kFrameShadowFragmentMsl,
         sizeof(kFrameShadowFragmentMsl) - 1, &shadow_fragment_},
        {"cy frame forward vertex", rhi::ShaderStage::Vertex, "cyForwardVertex",
         words(kFrameForwardVertexSpirv), kFrameForwardVertexMsl,
         sizeof(kFrameForwardVertexMsl) - 1, &forward_vertex_},
        {"cy frame forward fragment", rhi::ShaderStage::Fragment, "cyForwardFragment",
         words(kFrameForwardFragmentSpirv), kFrameForwardFragmentMsl,
         sizeof(kFrameForwardFragmentMsl) - 1, &forward_fragment_},
        {"cy frame resolve vertex", rhi::ShaderStage::Vertex, "fullscreenVertex",
         words(kFrameResolveVertexSpirv), kFrameResolveVertexMsl,
         sizeof(kFrameResolveVertexMsl) - 1, &resolve_vertex_},
        {"cy frame resolve fragment", rhi::ShaderStage::Fragment, "fullscreenResolve",
         words(kFrameResolveFragmentSpirv), kFrameResolveFragmentMsl,
         sizeof(kFrameResolveFragmentMsl) - 1, &resolve_fragment_},
        {"cy frame temporal fragment", rhi::ShaderStage::Fragment, "temporalResolve",
         words(kFrameTemporalFragmentSpirv), kFrameTemporalFragmentMsl,
         sizeof(kFrameTemporalFragmentMsl) - 1, &temporal_fragment_},
    };
    // The skinned vertex stages exist only for a frame that draws skinned meshes, so a frame that
    // does not creates exactly the modules it always created.
    const Request skinned[] = {
        {"cy frame skinned depth vertex", rhi::ShaderStage::Vertex, "cySkinnedDepthVertex",
         words(kFrameSkinnedDepthVertexSpirv), kFrameSkinnedDepthVertexMsl,
         sizeof(kFrameSkinnedDepthVertexMsl) - 1, &skinned_depth_vertex_},
        {"cy frame skinned forward vertex", rhi::ShaderStage::Vertex, "cySkinnedForwardVertex",
         words(kFrameSkinnedForwardVertexSpirv), kFrameSkinnedForwardVertexMsl,
         sizeof(kFrameSkinnedForwardVertexMsl) - 1, &skinned_forward_vertex_},
    };
    // The weapon view's vertex stages, likewise only for a frame that draws one — and their skinned
    // forms only for a frame that also draws skinned meshes.
    const Request viewmodel[] = {
        {"cy frame viewmodel depth vertex", rhi::ShaderStage::Vertex, "cyViewmodelDepthVertex",
         words(kFrameViewmodelDepthVertexSpirv), kFrameViewmodelDepthVertexMsl,
         sizeof(kFrameViewmodelDepthVertexMsl) - 1, &viewmodel_depth_vertex_},
        {"cy frame viewmodel forward vertex", rhi::ShaderStage::Vertex, "cyViewmodelForwardVertex",
         words(kFrameViewmodelForwardVertexSpirv), kFrameViewmodelForwardVertexMsl,
         sizeof(kFrameViewmodelForwardVertexMsl) - 1, &viewmodel_forward_vertex_},
        {"cy frame skinned viewmodel depth vertex", rhi::ShaderStage::Vertex,
         "cySkinnedViewmodelDepthVertex", words(kFrameSkinnedViewmodelDepthVertexSpirv),
         kFrameSkinnedViewmodelDepthVertexMsl, sizeof(kFrameSkinnedViewmodelDepthVertexMsl) - 1,
         &skinned_viewmodel_depth_vertex_},
        {"cy frame skinned viewmodel forward vertex", rhi::ShaderStage::Vertex,
         "cySkinnedViewmodelForwardVertex", words(kFrameSkinnedViewmodelForwardVertexSpirv),
         kFrameSkinnedViewmodelForwardVertexMsl, sizeof(kFrameSkinnedViewmodelForwardVertexMsl) - 1,
         &skinned_viewmodel_forward_vertex_},
    };
    const bool metal = device.capabilities().native_shader_format() == rhi::ShaderFormat::Msl;
    const usize skinned_count = setup_.skinned ? sizeof(skinned) / sizeof(skinned[0]) : 0U;
    // The rigid pair, and the skinned pair after it only with skinned draws.
    usize viewmodel_count = 0;
    if (setup_.viewmodel) {
        viewmodel_count = setup_.skinned ? 4U : 2U;
    }
    const Request* selected[(sizeof(requests) / sizeof(requests[0])) + 2U + 4U] = {};
    usize total = 0;
    for (const Request& request : requests) {
        selected[total++] = &request;
    }
    for (usize index = 0; index < skinned_count; ++index) {
        selected[total++] = &skinned[index];
    }
    for (usize index = 0; index < viewmodel_count; ++index) {
        selected[total++] = &viewmodel[index];
    }
    for (usize index = 0; index < total; ++index) {
        const Request& request = *selected[index];
        rhi::ShaderModuleDescription description;
        description.name = request.name;
        description.stage = request.stage;
        if (metal) {
            description.entry_point = request.msl_entry;
            description.native =
                Span<const u8>(reinterpret_cast<const u8*>(request.msl), request.msl_bytes);
            description.native_format = rhi::ShaderFormat::Msl;
        } else {
            description.entry_point = "main";
            description.spirv = request.spirv;
        }
        Expected<rhi::ShaderModuleHandle, Error> module = device.create_shader_module(description);
        if (!module.has_value()) {
            return make_unexpected(module.error());
        }
        *request.out = *module;
    }
    return ok();
}

Status FramePipelines::create_layouts(rhi::Device& device, f32 material_anisotropy) noexcept {
    // SET 0 CARRIES BOTH, which is M11.c task 3.7's last mile — see frame_pipelines.h. The array
    // is PARTIALLY BOUND because a material texture table has holes in it by construction: a frame
    // names the slots it made resident and no others, and a slot nothing wrote is a descriptor no
    // draw reads. Without the flag, binding this set with one unwritten slot is undefined for the
    // whole set rather than for that slot.
    //
    // THE BINDINGS ARE DECLARED ON EVERY DEVICE AND THE FLAG IS NOT, and the asymmetry is the
    // Vulkan rule rather than a preference: a pipeline layout must carry every descriptor its
    // shader statically uses, and the compiled `cyForwardFragment` names `cyMaterialTextures[]`
    // whatever the device can do — while `create_descriptor_set_layout` refuses a partially bound
    // binding on the compatibility path by name. A device on that path therefore gets the set with
    // the array in it and no slot ever made resident, and the frame it uploads carries
    // `kNoMaterialTexture`, so nothing indexes the array at all: the reduced capability shows up
    // as a picture shaded from the constants, which is the picture that path had before this.
    rhi::DescriptorBinding material_textures =
        view_binding(kGlobalBindingMaterialTextures, rhi::DescriptorKind::SampledTexture);
    material_textures.count = kMaterialTextureSlots;
    material_textures.partially_bound = device.descriptor_model() == rhi::DescriptorModel::Bindless;
    rhi::DescriptorBinding environment_fields =
        view_binding(kGlobalBindingEnvironmentFields, rhi::DescriptorKind::StorageBuffer);
    environment_fields.count = kEnvironmentFieldSlots;
    environment_fields.partially_bound =
        device.descriptor_model() == rhi::DescriptorModel::Bindless;
    const rhi::DescriptorBinding globals[] = {
        view_binding(kGlobalBindingGlobals, rhi::DescriptorKind::UniformBuffer),
        material_textures,
        view_binding(kGlobalBindingMaterialSampler, rhi::DescriptorKind::Sampler),
        environment_fields,
    };
    const rhi::DescriptorBinding view[] = {
        view_binding(kViewBindingFrame, rhi::DescriptorKind::UniformBuffer),
        view_binding(kViewBindingLights, rhi::DescriptorKind::StorageBuffer),
        view_binding(kViewBindingClusterHeaders, rhi::DescriptorKind::StorageBuffer),
        view_binding(kViewBindingClusterIndices, rhi::DescriptorKind::StorageBuffer),
        view_binding(kViewBindingDrawInstances, rhi::DescriptorKind::StorageBuffer),
        view_binding(kViewBindingInstances, rhi::DescriptorKind::StorageBuffer),
        view_binding(kViewBindingMaterials, rhi::DescriptorKind::StorageBuffer),
    };
    const rhi::DescriptorBinding pass[] = {
        view_binding(kPassBindingSceneColor, rhi::DescriptorKind::SampledTexture),
        view_binding(kPassBindingSampler, rhi::DescriptorKind::Sampler),
        view_binding(kPassBindingHistory, rhi::DescriptorKind::SampledTexture),
        view_binding(kPassBindingVelocity, rhi::DescriptorKind::SampledTexture),
        view_binding(kPassBindingDepth, rhi::DescriptorKind::SampledTexture),
    };

    struct SetRequest {
        const char* name;
        Span<const rhi::DescriptorBinding> bindings;
    };
    const SetRequest sets[kSetCount] = {
        {"cy frame globals", Span<const rhi::DescriptorBinding>(globals, kGlobalBindingCount)},
        {"cy frame view", Span<const rhi::DescriptorBinding>(view, kViewBindingCount)},
        {"cy frame pass", Span<const rhi::DescriptorBinding>(pass, kPassBindingCount)},
    };
    for (u32 index = 0; index < kSetCount; ++index) {
        rhi::DescriptorSetLayoutDescription description;
        description.name = sets[index].name;
        description.bindings = sets[index].bindings;
        Expected<rhi::DescriptorSetLayoutHandle, Error> layout =
            device.create_descriptor_set_layout(description);
        if (!layout.has_value()) {
            return make_unexpected(layout.error());
        }
        sets_[index] = *layout;
    }

    const rhi::PushConstantRange range{rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, 0,
                                       sizeof(DrawPush)};
    rhi::PipelineLayoutDescription layout;
    layout.name = "cy frame layout";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(sets_, kSetCount);
    layout.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    Expected<rhi::PipelineLayoutHandle, Error> created = device.create_pipeline_layout(layout);
    if (!created.has_value()) {
        return make_unexpected(created.error());
    }
    layout_ = *created;

    rhi::SamplerDescription sampler;
    sampler.name = "cy frame linear clamp";
    sampler.address_u = rhi::AddressMode::ClampToEdge;
    sampler.address_v = rhi::AddressMode::ClampToEdge;
    sampler.address_w = rhi::AddressMode::ClampToEdge;
    Expected<rhi::SamplerHandle, Error> made = device.create_sampler(sampler);
    if (!made.has_value()) {
        return make_unexpected(made.error());
    }
    sampler_ = *made;

    // `cyMaterialSampler`. Repeat and a mip chain, which is what an authored texture wants and
    // what the post chain's clamped sampler above is not — see `material_sampler()`. The defaults
    // of `SamplerDescription` are already repeat and linear mipmapping, so what this says out loud
    // is the name and the intent.
    rhi::SamplerDescription material;
    material.name = "cy frame material";
    material.address_u = rhi::AddressMode::Repeat;
    material.address_v = rhi::AddressMode::Repeat;
    material.address_w = rhi::AddressMode::Repeat;
    material.mipmap_mode = rhi::MipmapMode::Linear;
    material.max_anisotropy =
        std::min(material_anisotropy, device.capabilities().limits().max_sampler_anisotropy);
    Expected<rhi::SamplerHandle, Error> material_made = device.create_sampler(material);
    if (!material_made.has_value()) {
        return make_unexpected(material_made.error());
    }
    material_sampler_ = *material_made;
    material_sampler_description_ = material;
    return ok();
}

Status FramePipelines::create_geometry_pipeline(rhi::Device& device, const PipelineSetup& setup,
                                                FramePipelineKind kind) noexcept {
    auto created = make_geometry_pipeline(
        device, setup, kind, kind == FramePipelineKind::Depth ? depth_vertex_ : forward_vertex_,
        layout_, false);
    if (!created) {
        return make_unexpected(created.error());
    }
    pipelines_[static_cast<u32>(kind)] = *created;
    ++created_;
    return ok();
}

Status FramePipelines::create_skinned_pipelines(rhi::Device& device,
                                                const PipelineSetup& setup) noexcept {
    const FramePipelineKind kinds[] = {FramePipelineKind::Depth, FramePipelineKind::Opaque,
                                       FramePipelineKind::Transparent};
    for (const FramePipelineKind kind : kinds) {
        if (kind == FramePipelineKind::Transparent && !setup.transparency) {
            continue;
        }
        const rhi::ShaderModuleHandle vertex =
            kind == FramePipelineKind::Depth ? skinned_depth_vertex_ : skinned_forward_vertex_;
        auto created =
            make_geometry_pipeline(device, setup, kind, vertex, layout_, false, {}, true);
        if (!created) {
            return make_unexpected(created.error());
        }
        skinned_[static_cast<u32>(kind)] = *created;
        ++created_;
    }
    return ok();
}

Status FramePipelines::create_viewmodel_pipelines(rhi::Device& device,
                                                  const PipelineSetup& setup) noexcept {
    const FramePipelineKind kinds[] = {FramePipelineKind::Depth, FramePipelineKind::Opaque,
                                       FramePipelineKind::Transparent};
    for (const bool skinned : {false, true}) {
        if (skinned && !setup.skinned) {
            continue;
        }
        for (const FramePipelineKind kind : kinds) {
            if (kind == FramePipelineKind::Transparent && !setup.transparency) {
                continue;
            }
            const bool depth = kind == FramePipelineKind::Depth;
            const rhi::ShaderModuleHandle rigid =
                depth ? viewmodel_depth_vertex_ : viewmodel_forward_vertex_;
            const rhi::ShaderModuleHandle deformed =
                depth ? skinned_viewmodel_depth_vertex_ : skinned_viewmodel_forward_vertex_;
            const rhi::ShaderModuleHandle vertex = skinned ? deformed : rigid;
            auto created =
                make_geometry_pipeline(device, setup, kind, vertex, layout_, false, {}, skinned);
            if (!created) {
                return make_unexpected(created.error());
            }
            (skinned ? skinned_viewmodel_ : viewmodel_)[static_cast<u32>(kind)] = *created;
            ++created_;
        }
    }
    return ok();
}

namespace {

/// The blend of one effect. The picture's own alpha is left as it was.
void blend_see_through(SeeThroughEffect effect, rhi::ColorAttachmentState& color) noexcept {
    const bool tint = effect == SeeThroughEffect::Tint;
    color.blend_enable = true;
    color.source_color = tint ? rhi::BlendFactor::Zero : rhi::BlendFactor::One;
    color.destination_color = tint ? rhi::BlendFactor::SourceColor : rhi::BlendFactor::One;
    if (effect == SeeThroughEffect::Cover) {
        color.destination_color = rhi::BlendFactor::OneMinusSourceAlpha;
    }
    color.source_alpha = rhi::BlendFactor::Zero;
    color.destination_alpha = rhi::BlendFactor::One;
}

}  // namespace

Expected<rhi::GraphicsPipelineHandle, Error> FramePipelines::make_geometry_pipeline(
    rhi::Device& device, const PipelineSetup& setup, FramePipelineKind kind,
    rhi::ShaderModuleHandle vertex, rhi::PipelineLayoutHandle layout, bool graph_vertex,
    rhi::ShaderModuleHandle fragment, bool skinned, rhi::CullMode cull,
    const SeeThroughEffect* effect) const noexcept {
    const bool depth_only = kind == FramePipelineKind::Depth;
    const bool blended = kind == FramePipelineKind::Transparent;
    // A SKINNED DRAW'S FRAME IS THE SKINNING PASS'S OUTPUT, `render::PackedNormalTangent`, bound
    // as it was written. The rigid streams carry the half-float form `pack_normal_stream` writes.
    const rhi::Format normal_format =
        skinned ? rhi::Format::Rgba16Snorm : rhi::Format::Rgba16Sfloat;

    const rhi::VertexBinding forward_bindings[] = {
        {kPositionStream, kPositionStreamStride, rhi::VertexInputRate::PerVertex},
        {kNormalStream, kNormalStreamStride, rhi::VertexInputRate::PerVertex},
        {kUvStream, kUvStreamStride, rhi::VertexInputRate::PerVertex},
        {kLightmapUvStream, kLightmapUvStreamStride, rhi::VertexInputRate::PerVertex},
    };
    const rhi::VertexAttribute forward_attributes[] = {
        {0, kPositionStream, rhi::Format::Rgb32Sfloat, 0},
        {1, kNormalStream, normal_format, 0},
        {2, kUvStream, rhi::Format::Rg32Sfloat, 0},
        {3, kLightmapUvStream, rhi::Format::Rg32Sfloat, 0},
    };
    // A skinned surface variant's prepass wants the UVs and last frame's positions both, and has no
    // use for the lightmap's coordinates: `DrawPipelineSelection::skinned`.
    const rhi::VertexBinding skinned_bindings[] = {
        forward_bindings[0],
        forward_bindings[1],
        forward_bindings[2],
        {kLightmapUvStream, kPositionStreamStride, rhi::VertexInputRate::PerVertex}};
    const rhi::VertexAttribute skinned_attributes[] = {
        forward_attributes[0],
        forward_attributes[1],
        forward_attributes[2],
        {3, kLightmapUvStream, rhi::Format::Rgb32Sfloat, 0}};
    // The depth pipeline's third attribute is LAST FRAME'S POSITION, which `cyDepthVertex` derives
    // per-object motion from — see `kPreviousPositionStream`.
    const rhi::VertexBinding depth_bindings[] = {
        {kPositionStream, kPositionStreamStride, rhi::VertexInputRate::PerVertex},
        {kNormalStream, kNormalStreamStride, rhi::VertexInputRate::PerVertex},
        {kPreviousPositionStream, kPositionStreamStride, rhi::VertexInputRate::PerVertex},
    };
    const rhi::VertexAttribute depth_attributes[] = {
        {0, kPositionStream, rhi::Format::Rgb32Sfloat, 0},
        {1, kNormalStream, normal_format, 0},
        {2, kPreviousPositionStream, rhi::Format::Rgb32Sfloat, 0},
    };
    static_assert(std::size(forward_bindings) == kForwardPassStreamCount);
    static_assert(std::size(depth_bindings) == kDepthPassStreamCount);
    // A GRAPH VERTEX VARIANT'S PREPASS TAKES THE FORWARD STREAMS: its graph may read the UVs, and
    // it derives the previous position by evaluating the graph at the previous time, not from a
    // stream.
    const bool depth_streams = depth_only && !graph_vertex;
    const rhi::VertexBinding* bindings = depth_streams ? depth_bindings : forward_bindings;
    const rhi::VertexAttribute* attributes = depth_streams ? depth_attributes : forward_attributes;
    if (depth_only && graph_vertex && skinned) {
        bindings = skinned_bindings;
        attributes = skinned_attributes;
    }
    // THE DEPTH PIPELINE'S STREAMS ARE NOT THE FORWARD ONES, and the constants are
    // `frame_pipelines.h`'s so that the RECORDER binds the same number — which it did not between
    // `6514c3d` and M11.c task 3.7, and every depth draw in between fetched attribute 1 from a
    // binding nothing was bound to.
    //
    // It was one stream until the prepass grew a normal output: `render::kDepthPassStreams` is
    // `stream_bit(Position)` and a depth pass that declared three bindings would need three buffers
    // bound to draw, which is the bandwidth the stream split exists to avoid — so the pass takes
    // the position and the packed normal and still leaves the UVs unbound. Its third binding is the
    // previous position, and for a rigid mesh that is the position buffer bound a second time: the
    // same bytes, fetched twice, and no UV read.
    const usize stream_count = depth_streams ? kDepthPassStreamCount : kForwardPassStreamCount;

    rhi::ColorAttachmentState colors[2];
    colors[0].format = depth_only ? rhi::Format::Rgba16Sfloat : setup.color_format;
    colors[1].format = rhi::Format::Rg16Sfloat;
    if (blended) {
        // `rendering-forward-clustered`: transparent draws are sorted back to front and composited
        // with source-alpha blending. The pipeline says so rather than the pass.
        colors[0].blend_enable = true;
        colors[0].source_color = rhi::BlendFactor::SourceAlpha;
        colors[0].destination_color = rhi::BlendFactor::OneMinusSourceAlpha;
        colors[0].source_alpha = rhi::BlendFactor::One;
        colors[0].destination_alpha = rhi::BlendFactor::OneMinusSourceAlpha;
    }
    if (effect != nullptr) {
        blend_see_through(*effect, colors[0]);
    }

    rhi::GraphicsPipelineDescription description;
    description.name = frame_pipeline_kind_name(kind);
    description.layout = layout;
    description.vertex_shader = vertex;
    description.fragment_shader = fragment;
    if (fragment.is_null()) {
        description.fragment_shader = depth_only ? depth_fragment_ : forward_fragment_;
    }
    if (!depth_only) {
        description.alternative_specialization = {&kUnsizedLights, 1};
    }
    description.vertex_bindings = Span<const rhi::VertexBinding>(bindings, stream_count);
    description.vertex_attributes = Span<const rhi::VertexAttribute>(attributes, stream_count);
    usize color_count = 1U;
    if (depth_only) {
        if (setup.prepass_velocity) {
            color_count = 2U;
        } else if (setup.prepass_normal) {
            color_count = 1U;
        } else {
            color_count = 0U;
        }
    }
    description.color_attachments = Span<const rhi::ColorAttachmentState>(colors, color_count);
    description.sample_count = setup.sample_count;
    description.depth_stencil.format = setup.depth_format;
    description.depth_stencil.depth_test_enable = true;
    // REVERSED-Z, AND THE THREE CASES ARE NOT THE SAME. The prepass writes depth and compares
    // GreaterOrEqual. The opaque pass tests EQUAL against what the prepass wrote and does not write
    // — `rendering-forward-clustered` states that outright, and `ForwardFrame` declares
    // `DepthStencilAttachmentRead` for it so the graph derives a read barrier rather than a write
    // one. A transparent draw tests GreaterOrEqual against the opaque depth and does not write it.
    description.depth_stencil.depth_write_enable = depth_only;
    description.depth_stencil.depth_compare =
        kind == FramePipelineKind::Opaque ? rhi::CompareOp::Equal : rhi::CompareOp::GreaterOrEqual;
    description.rasterisation.cull_mode = blended && effect == nullptr ? rhi::CullMode::None : cull;
    description.rasterisation.front_face = rhi::FrontFace::CounterClockwise;

    Expected<rhi::GraphicsPipelineHandle, Error> created =
        device.create_graphics_pipeline(description);
    if (!created.has_value()) {
        return make_unexpected(created.error());
    }
    return *created;
}

Status FramePipelines::create_resolve_pipeline(rhi::Device& device,
                                               const PipelineSetup& setup) noexcept {
    // `cy/fullscreen.slang`'s own two entry points, unmodified: one oversized triangle derived from
    // `SV_VertexID` with no vertex buffer, and the exposure-plus-tonemap resolve over it. The
    // standard library supplies the pass; this module supplies the state it runs in.
    rhi::ColorAttachmentState color;
    color.format = setup.output_format;

    rhi::GraphicsPipelineDescription description;
    description.name = "resolve";
    description.layout = layout_;
    description.vertex_shader = resolve_vertex_;
    description.fragment_shader = resolve_fragment_;
    description.color_attachments = Span<const rhi::ColorAttachmentState>(&color, 1);
    description.rasterisation.cull_mode = rhi::CullMode::None;
    // No depth attachment at all: the post chain writes the output and reads the scene colour, and
    // `ForwardFrame`'s post-process pass declares neither a depth read nor a depth write.
    description.depth_stencil.format = rhi::Format::Undefined;
    description.depth_stencil.depth_test_enable = false;
    description.depth_stencil.depth_write_enable = false;

    Expected<rhi::GraphicsPipelineHandle, Error> created =
        device.create_graphics_pipeline(description);
    if (!created.has_value()) {
        return make_unexpected(created.error());
    }
    pipelines_[static_cast<u32>(FramePipelineKind::Resolve)] = *created;
    ++created_;
    return ok();
}

Status FramePipelines::create_shadow_pipeline(rhi::Device& device) noexcept {
    auto created = make_shadow_pipeline(device, shadow_vertex_, layout_, false);
    if (!created) {
        return make_unexpected(created.error());
    }
    pipelines_[static_cast<u32>(FramePipelineKind::Shadow)] = *created;
    ++created_;
    return ok();
}

Expected<rhi::GraphicsPipelineHandle, Error> FramePipelines::make_shadow_pipeline(
    rhi::Device& device, rhi::ShaderModuleHandle vertex, rhi::PipelineLayoutHandle layout,
    bool graph_vertex, rhi::ShaderModuleHandle fragment, rhi::CullMode cull,
    bool skinned) const noexcept {
    // A graph vertex variant takes the forward streams, which the recorder binds for it; the
    // standard shadow pipeline reads the position alone.
    const rhi::VertexBinding bindings[] = {
        {kPositionStream, kPositionStreamStride, rhi::VertexInputRate::PerVertex},
        {kNormalStream, kNormalStreamStride, rhi::VertexInputRate::PerVertex},
        {kUvStream, kUvStreamStride, rhi::VertexInputRate::PerVertex},
        {kLightmapUvStream, skinned ? kPositionStreamStride : kLightmapUvStreamStride,
         rhi::VertexInputRate::PerVertex},
    };
    const rhi::VertexAttribute attributes[] = {
        {0, kPositionStream, rhi::Format::Rgb32Sfloat, 0},
        {1, kNormalStream, skinned ? rhi::Format::Rgba16Snorm : rhi::Format::Rgba16Sfloat, 0},
        {2, kUvStream, rhi::Format::Rg32Sfloat, 0},
        {3, kLightmapUvStream, skinned ? rhi::Format::Rgb32Sfloat : rhi::Format::Rg32Sfloat, 0},
    };
    static_assert(std::size(bindings) == kForwardPassStreamCount);
    const usize stream_count = graph_vertex ? kForwardPassStreamCount : 1;
    rhi::ColorAttachmentState color;
    color.format = rhi::Format::R32Sfloat;
    rhi::GraphicsPipelineDescription description;
    description.name = "directional shadow depth";
    description.layout = layout;
    description.vertex_shader = vertex;
    description.fragment_shader =
        fragment.is_null() && !setup_.shadow_depth_only ? shadow_fragment_ : fragment;
    description.vertex_bindings = Span<const rhi::VertexBinding>(bindings, stream_count);
    description.vertex_attributes = Span<const rhi::VertexAttribute>(attributes, stream_count);
    description.color_attachments =
        Span<const rhi::ColorAttachmentState>(&color, setup_.shadow_depth_only ? 0U : 1U);
    description.depth_stencil.format = rhi::Format::D32Sfloat;
    description.depth_stencil.depth_test_enable = true;
    description.depth_stencil.depth_write_enable = true;
    description.depth_stencil.depth_compare = rhi::CompareOp::GreaterOrEqual;
    description.rasterisation.cull_mode = cull;
    description.rasterisation.front_face = rhi::FrontFace::CounterClockwise;
    Expected<rhi::GraphicsPipelineHandle, Error> created =
        device.create_graphics_pipeline(description);
    if (!created) {
        return make_unexpected(created.error());
    }
    return *created;
}

Status FramePipelines::create_temporal_pipeline(rhi::Device& device,
                                                const PipelineSetup& setup) noexcept {
    rhi::ColorAttachmentState color;
    color.format = setup.color_format;

    rhi::GraphicsPipelineDescription description;
    description.name = "temporal resolve";
    description.layout = layout_;
    description.vertex_shader = resolve_vertex_;
    description.fragment_shader = temporal_fragment_;
    description.color_attachments = Span<const rhi::ColorAttachmentState>(&color, 1);
    description.rasterisation.cull_mode = rhi::CullMode::None;
    description.depth_stencil.format = rhi::Format::Undefined;
    Expected<rhi::GraphicsPipelineHandle, Error> created =
        device.create_graphics_pipeline(description);
    if (!created.has_value()) {
        return make_unexpected(created.error());
    }
    pipelines_[static_cast<u32>(FramePipelineKind::Temporal)] = *created;
    ++created_;
    return ok();
}

Status FramePipelines::create_pipelines(rhi::Device& device, const PipelineSetup& setup) noexcept {
    if (Status made = create_shadow_pipeline(device); !made) {
        return made;
    }
    if (Status made = create_geometry_pipeline(device, setup, FramePipelineKind::Depth); !made) {
        return made;
    }
    if (Status made = create_geometry_pipeline(device, setup, FramePipelineKind::Opaque); !made) {
        return made;
    }
    if (setup.transparency) {
        if (Status made = create_geometry_pipeline(device, setup, FramePipelineKind::Transparent);
            !made) {
            return made;
        }
    }
    if (setup.skinned) {
        if (Status made = create_skinned_pipelines(device, setup); !made) {
            return made;
        }
    }
    if (setup.viewmodel) {
        if (Status made = create_viewmodel_pipelines(device, setup); !made) {
            return made;
        }
    }
    if (setup.tonemap) {
        if (Status made = create_resolve_pipeline(device, setup); !made) {
            return made;
        }
    }
    if (Status made = create_temporal_pipeline(device, setup); !made) {
        return made;
    }
    return ok();
}

Status FramePipelines::initialize(rhi::Device& device, const PipelineSetup& setup) noexcept {
    if (ready_) {
        return fail(ErrorCode::InvalidArgument, "frame pipelines: already initialized");
    }
    if (!sample_count_is_legal(setup.sample_count)) {
        return fail(ErrorCode::InvalidArgument, "frame pipelines: MSAA must be 1, 2, 4 or 8");
    }
    if (setup.color_format == rhi::Format::Undefined ||
        setup.depth_format == rhi::Format::Undefined) {
        return fail(ErrorCode::InvalidArgument,
                    "frame pipelines: the colour and depth formats must be the frame's");
    }
    if (setup.prepass_velocity && !setup.prepass_normal) {
        return fail(ErrorCode::InvalidArgument,
                    "frame pipelines: a velocity prepass also writes normal-roughness");
    }
    device_ = &device;
    setup_ = setup;
    created_ = 0;
    if (Status made = create_modules(device); !made) {
        shutdown();
        return made;
    }
    if (Status made = create_layouts(device, setup.material_anisotropy); !made) {
        shutdown();
        return made;
    }
    if (Status made = create_pipelines(device, setup); !made) {
        shutdown();
        return made;
    }
    ready_ = true;
    return ok();
}

void FramePipelines::shutdown() noexcept {
    if (device_ == nullptr) {
        return;
    }
    rhi::Device& device = *device_;
    for (rhi::GraphicsPipelineHandle& handle : pipelines_) {
        if (!handle.is_null()) {
            device.destroy_graphics_pipeline(handle);
            handle = rhi::GraphicsPipelineHandle{};
        }
    }
    for (rhi::GraphicsPipelineHandle* family : {skinned_, viewmodel_, skinned_viewmodel_}) {
        for (u32 index = 0; index < kFramePipelineKindCount; ++index) {
            if (!family[index].is_null()) {
                device.destroy_graphics_pipeline(family[index]);
                family[index] = rhi::GraphicsPipelineHandle{};
            }
        }
    }
    if (!sampler_.is_null()) {
        device.destroy_sampler(sampler_);
        sampler_ = rhi::SamplerHandle{};
    }
    if (!material_sampler_.is_null()) {
        device.destroy_sampler(material_sampler_);
        material_sampler_ = rhi::SamplerHandle{};
    }
    if (!layout_.is_null()) {
        device.destroy_pipeline_layout(layout_);
        layout_ = rhi::PipelineLayoutHandle{};
    }
    for (rhi::DescriptorSetLayoutHandle& handle : sets_) {
        if (!handle.is_null()) {
            device.destroy_descriptor_set_layout(handle);
            handle = rhi::DescriptorSetLayoutHandle{};
        }
    }
    rhi::ShaderModuleHandle* modules[] = {&depth_vertex_,
                                          &depth_fragment_,
                                          &shadow_vertex_,
                                          &shadow_fragment_,
                                          &forward_vertex_,
                                          &forward_fragment_,
                                          &resolve_vertex_,
                                          &resolve_fragment_,
                                          &temporal_fragment_,
                                          &skinned_depth_vertex_,
                                          &skinned_forward_vertex_,
                                          &viewmodel_depth_vertex_,
                                          &viewmodel_forward_vertex_,
                                          &skinned_viewmodel_depth_vertex_,
                                          &skinned_viewmodel_forward_vertex_};
    for (rhi::ShaderModuleHandle* handle : modules) {
        if (!handle->is_null()) {
            device.destroy_shader_module(*handle);
            *handle = rhi::ShaderModuleHandle{};
        }
    }
    device_ = nullptr;
    created_ = 0;
    ready_ = false;
}

}  // namespace cy::rendering::pipeline
