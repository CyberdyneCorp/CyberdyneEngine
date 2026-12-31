// SPDX-License-Identifier: MIT
// The grass expansion pass and the blade draws. See grass_renderer.h.

#include <cy/foliage/grass_renderer.h>

#include <cy/core/math/scalar.h>

#include <cmath>
#include <cstring>
#include <iterator>

#include "grass_spirv.h"

namespace cy::foliage {
namespace {

namespace pipeline = rendering::pipeline;
using rendering::PassContext;
using rendering::RenderGraph;
using rendering::ResourceId;

constexpr const char* kTierNames[] = {"off", "low", "medium", "high"};

/// `cyGrassExpand`'s `[numthreads(64, 1, 1)]`, and so the blades of a chunk.
constexpr u32 kGroup = 64;
/// Vertex numbers from here up are a far blade's: `kFarVertex` in grass_blade.slang.
constexpr u16 kFarVertex = 16;
constexpr u32 kNearSegments = 4;
constexpr u32 kFarSegments = 2;
/// Each segment is two triangles, less the one the tip's point has no width for.
constexpr u32 kNearIndices = (kNearSegments * 6U) - 3U;
constexpr u32 kFarIndices = (kFarSegments * 6U) - 3U;
constexpr u32 kMaxPrimitives = 64;
constexpr u32 kMaxTrailCells = 256;
/// The eye's world position is wrapped here before it reaches the shader, which only anchors waves
/// and noise to it: a crossing shifts the gusts once.
constexpr f64 kAnchorWrap = 4096.0;

constexpr u32 kExpandBindings = 7;
constexpr u32 kFrameSets = 3;
constexpr u32 kDrawSet = kFrameSets;
constexpr u32 kStampCount = 6;

// --- grass_common.slang's structs ----------------------------------------------------------------

struct GpuFrame {
    f32 planes[6][4];
    u32 counts[4];
    f32 falloff[4];
    f32 trail[4];
    f32 anchor[4];
    f32 wind[4];
    f32 blade[4];
    f32 ground[4];
    u32 slots[4];
    f32 tip[4];
};
static_assert(sizeof(GpuFrame) == 240);
constexpr u64 kReceiverOffset = offsetof(GpuFrame, slots) + sizeof(u32);

struct GpuPatch {
    f32 origin_edge[4];
    f32 shape[4];
    u32 key[2];
    f32 yaw;
    f32 spread;
    u32 ranked;
    u32 reserved[3];
};
static_assert(sizeof(GpuPatch) == 64);

struct GpuChunk {
    u32 patch;
    u32 first;
    u32 count;
    u32 place;
};
static_assert(sizeof(GpuChunk) == 16);

constexpr usize kPatchWords = sizeof(GpuPatch) / sizeof(u32);
constexpr usize kChunkWords = sizeof(GpuChunk) / sizeof(u32);

struct GpuPrimitive {
    f32 place[4];
    f32 extent[2];
    u32 shape;
    u32 effect;
};
static_assert(sizeof(GpuPrimitive) == 32);

/// `VkDrawIndexedIndirectCommand`, twice: near blades, then far.
struct DrawArguments {
    u32 index_count;
    u32 instance_count;
    u32 first_index;
    i32 vertex_offset;
    u32 first_instance;
};
static_assert(sizeof(DrawArguments) == 20);

/// What the expansion leaves: the two draws, and how many blades each has. A draw's instances reach
/// to its last blade and include places left empty.
struct Expansion {
    DrawArguments draws[2];
    u32 blades[2];
};
static_assert(sizeof(Expansion) == 48);
constexpr u64 kArgumentBytes = sizeof(Expansion);

template <class T>
void write_to(rhi::Device& device, rhi::BufferHandle buffer, Span<const T> values) noexcept {
    if (!values.empty()) {
        std::memcpy(device.buffer_mapped_pointer(buffer), values.data(), values.size() * sizeof(T));
    }
}

[[nodiscard]] f32 relative(f64 world, f64 eye) noexcept {
    return static_cast<f32>(world - eye);
}

void destroy_buffer(rhi::Device& device, rhi::BufferHandle& buffer) noexcept {
    if (!buffer.is_null()) {
        device.destroy_buffer(buffer);
    }
    buffer = {};
}

[[nodiscard]] ResourceId import(RenderGraph& graph, const char* name, rhi::BufferHandle buffer,
                                u64 bytes, rhi::BufferUsage usage) noexcept {
    rendering::BufferRequest request;
    request.name = name;
    request.size = bytes;
    request.extra_usage = usage;
    return graph.import_buffer(request, buffer);
}

/// The indices of a blade of `segments`: a strip of quads ending in the tip's triangle.
u32 append_blade_indices(u32 segments, u16 first_vertex, u16* out) noexcept {
    u32 count = 0;
    for (u32 segment = 0; segment < segments; ++segment) {
        const auto base = static_cast<u16>(first_vertex + (segment * 2U));
        const u16 quad[] = {base,
                            static_cast<u16>(base + 1U),
                            static_cast<u16>(base + 2U),
                            static_cast<u16>(base + 2U),
                            static_cast<u16>(base + 1U),
                            static_cast<u16>(base + 3U)};
        const u32 corners = segment + 1U == segments ? 3U : 6U;
        for (u32 corner = 0; corner < corners; ++corner) {
            out[count++] = quad[corner];
        }
    }
    return count;
}

}  // namespace

// --- Tiers ---------------------------------------------------------------------------------------

const char* grass_tier_name(GrassTier tier) noexcept {
    return kTierNames[static_cast<u32>(tier)];
}

bool parse_grass_tier(const char* name, GrassTier& out) noexcept {
    for (u32 tier = 0; tier < std::size(kTierNames); ++tier) {
        if (std::strcmp(name, kTierNames[tier]) == 0) {
            out = static_cast<GrassTier>(tier);
            return true;
        }
    }
    return false;
}

GrassTierSettings grass_tier_settings(GrassTier tier) noexcept {
    GrassTierSettings settings;
    switch (tier) {
        case GrassTier::High:
            settings.budget.distance_metres = 70.0F;
            settings.budget.full_density_metres = 12.0F;
            settings.budget.max_blades = 400'000;
            settings.near_metres = 14.0F;
            break;
        case GrassTier::Medium:
            settings.budget.distance_metres = 48.0F;
            settings.budget.full_density_metres = 8.0F;
            settings.budget.density_scale = 0.75F;
            settings.budget.max_blades = 200'000;
            settings.near_metres = 9.0F;
            break;
        case GrassTier::Low:
            settings.budget.distance_metres = 30.0F;
            settings.budget.full_density_metres = 5.0F;
            settings.budget.density_scale = 0.45F;
            settings.budget.max_blades = 80'000;
            settings.near_metres = 5.0F;
            settings.min_pixels = 1.0F;
            break;
        case GrassTier::Off:
            settings.budget.density_scale = 0.0F;
            break;
    }
    return settings;
}

GrassChoice choose_grass(GrassTier wanted, const rhi::DeviceCapabilities& capabilities) noexcept {
    if (wanted == GrassTier::Off) {
        return {};
    }
    if (!capabilities.has(rhi::Capability::ComputeShaders)) {
        return {GrassTier::Off, "the device has no compute shaders to expand blades with"};
    }
    if (capabilities.native_shader_format() != rhi::ShaderFormat::Spirv) {
        return {GrassTier::Off, "the grass shaders are compiled for Vulkan only"};
    }
    if (capabilities.limits().max_bound_descriptor_sets <= kDrawSet) {
        return {GrassTier::Off, "the device binds fewer than four descriptor sets"};
    }
    return {wanted, nullptr};
}

// --- Creation ------------------------------------------------------------------------------------

GrassRenderer::~GrassRenderer() {
    destroy();
}

void GrassRenderer::destroy() noexcept {
    if (device_ == nullptr) {
        return;
    }
    timestamps_.destroy();
    for (rhi::GraphicsPipelineHandle* made : {&prepass_, &opaque_}) {
        if (!made->is_null()) {
            device_->destroy_graphics_pipeline(*made);
        }
        *made = {};
    }
    if (!expand_.is_null()) {
        device_->destroy_compute_pipeline(expand_);
    }
    for (rhi::PipelineLayoutHandle* layout : {&expand_pipeline_layout_, &draw_pipeline_layout_}) {
        if (!layout->is_null()) {
            device_->destroy_pipeline_layout(*layout);
        }
        *layout = {};
    }
    for (rhi::DescriptorSetLayoutHandle* layout : {&expand_layout_, &draw_layout_}) {
        if (!layout->is_null()) {
            device_->destroy_descriptor_set_layout(*layout);
        }
        *layout = {};
    }
    for (rhi::ShaderModuleHandle& module : modules_) {
        if (!module.is_null()) {
            device_->destroy_shader_module(module);
        }
        module = {};
    }
    destroy_buffer(*device_, indices_);
    for (Slot& slot : slots_) {
        for (rhi::BufferHandle* buffer :
             {&slot.frame, &slot.patches, &slot.chunks, &slot.primitives, &slot.trail, &slot.blades,
              &slot.arguments, &slot.cleared, &slot.counts, &slot.copied}) {
            destroy_buffer(*device_, *buffer);
        }
        slot = Slot{};
    }
    expand_ = {};
    declared_ = false;
    device_ = nullptr;
}

Status GrassRenderer::create(rhi::Device& device, const pipeline::FramePipelines& pipelines,
                             const GrassRendererDescription& description) noexcept {
    destroy();
    if (const GrassChoice choice = choose_grass(GrassTier::High, device.capabilities());
        choice.reason != nullptr) {
        return fail(ErrorCode::Unsupported, choice.reason);
    }
    if (description.max_blades == 0 || description.max_patches == 0) {
        return fail(ErrorCode::InvalidArgument, "the grass buffers must hold something");
    }
    device_ = &device;
    description_ = description;
    Status made = create_expand_pipeline();
    if (made) {
        made = create_draw_pipelines(pipelines);
    }
    if (made) {
        made = create_indices();
    }
    for (u32 slot = 0; slot < device.frames_in_flight() && made; ++slot) {
        made = create_slot(slots_[slot]);
    }
    if (!made) {
        destroy();
        return made;
    }
    timestamps_.create(device, "grass", kStampCount, description.frames_ahead);
    return ok();
}

Status GrassRenderer::create_module(const char* name, rhi::ShaderStage stage, Span<const u32> spirv,
                                    rhi::ShaderModuleHandle& out) noexcept {
    rhi::ShaderModuleDescription description;
    description.name = name;
    description.stage = stage;
    description.entry_point = "main";
    description.spirv = spirv;
    Expected<rhi::ShaderModuleHandle, Error> made = device_->create_shader_module(description);
    if (!made) {
        return make_unexpected(made.error());
    }
    out = *made;
    return ok();
}

Status GrassRenderer::create_expand_pipeline() noexcept {
    if (Status made = create_module("grass expand", rhi::ShaderStage::Compute,
                                    Span<const u32>(detail::kGrassExpandSpirv), modules_[0]);
        !made) {
        return made;
    }
    rhi::DescriptorBinding bindings[kExpandBindings];
    for (u32 binding = 0; binding < kExpandBindings; ++binding) {
        bindings[binding].binding = binding;
        bindings[binding].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[binding].stages = rhi::ShaderStage::Compute;
    }
    rhi::DescriptorSetLayoutDescription set;
    set.name = "grass expand";
    set.bindings = Span<const rhi::DescriptorBinding>(bindings);
    Expected<rhi::DescriptorSetLayoutHandle, Error> set_layout =
        device_->create_descriptor_set_layout(set);
    if (!set_layout) {
        return make_unexpected(set_layout.error());
    }
    expand_layout_ = *set_layout;
    rhi::PipelineLayoutDescription layout;
    layout.name = "grass expand";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(&expand_layout_, 1);
    Expected<rhi::PipelineLayoutHandle, Error> made_layout =
        device_->create_pipeline_layout(layout);
    if (!made_layout) {
        return make_unexpected(made_layout.error());
    }
    expand_pipeline_layout_ = *made_layout;
    rhi::ComputePipelineDescription description;
    description.name = "grass expand";
    description.layout = expand_pipeline_layout_;
    description.shader = modules_[0];
    description.workgroup_size[0] = kGroup;
    Expected<rhi::ComputePipelineHandle, Error> made =
        device_->create_compute_pipeline(description);
    if (!made) {
        return make_unexpected(made.error());
    }
    expand_ = *made;
    return ok();
}

Status GrassRenderer::create_draw_pipelines(const pipeline::FramePipelines& pipelines) noexcept {
    const pipeline::PipelineSetup& setup = pipelines.setup();
    if (!setup.prepass_normal || !setup.prepass_velocity) {
        return fail(
            ErrorCode::InvalidArgument,
            "grass writes the prepass's normal and velocity; the frame's setup has not both");
    }
    Status made = create_module("grass blade", rhi::ShaderStage::Vertex,
                                Span<const u32>(detail::kGrassVertexSpirv), modules_[1]);
    if (made) {
        made = create_module("grass prepass", rhi::ShaderStage::Fragment,
                             Span<const u32>(detail::kGrassDepthFragmentSpirv), modules_[2]);
    }
    if (made) {
        made = create_module("grass forward", rhi::ShaderStage::Fragment,
                             Span<const u32>(detail::kGrassForwardFragmentSpirv), modules_[3]);
    }
    if (!made) {
        return made;
    }
    rhi::DescriptorBinding bindings[2];
    for (u32 binding = 0; binding < 2U; ++binding) {
        bindings[binding].binding = binding;
        bindings[binding].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[binding].stages = rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment;
    }
    rhi::DescriptorSetLayoutDescription set;
    set.name = "grass draw";
    set.bindings = Span<const rhi::DescriptorBinding>(bindings);
    Expected<rhi::DescriptorSetLayoutHandle, Error> set_layout =
        device_->create_descriptor_set_layout(set);
    if (!set_layout) {
        return make_unexpected(set_layout.error());
    }
    draw_layout_ = *set_layout;

    rhi::DescriptorSetLayoutHandle sets[kDrawSet + 1U];
    for (u32 index = 0; index < kFrameSets; ++index) {
        sets[index] = pipelines.set_layout(index);
    }
    sets[kDrawSet] = draw_layout_;
    // The frame's own range, so its sets stay compatible with what the pass bound them through.
    const rhi::PushConstantRange range{rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, 0,
                                       sizeof(pipeline::DrawPush)};
    rhi::PipelineLayoutDescription layout;
    layout.name = "grass draw";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(sets);
    layout.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    Expected<rhi::PipelineLayoutHandle, Error> made_layout =
        device_->create_pipeline_layout(layout);
    if (!made_layout) {
        return make_unexpected(made_layout.error());
    }
    draw_pipeline_layout_ = *made_layout;

    Expected<rhi::GraphicsPipelineHandle, Error> prepass =
        create_draw_pipeline(setup, modules_[2], true);
    if (!prepass) {
        return make_unexpected(prepass.error());
    }
    prepass_ = *prepass;
    Expected<rhi::GraphicsPipelineHandle, Error> opaque =
        create_draw_pipeline(setup, modules_[3], false);
    if (!opaque) {
        return make_unexpected(opaque.error());
    }
    opaque_ = *opaque;
    return ok();
}

Expected<rhi::GraphicsPipelineHandle, Error> GrassRenderer::create_draw_pipeline(
    const pipeline::PipelineSetup& setup, rhi::ShaderModuleHandle fragment,
    bool prepass) const noexcept {
    // The frame's own state for the pass (`FramePipelines::create_geometry_pipeline`) but for two:
    // a blade is seen from both sides, and its vertices come from no stream.
    rhi::ColorAttachmentState colors[2];
    colors[0].format = prepass ? rhi::Format::Rgba16Sfloat : setup.color_format;
    colors[1].format = rhi::Format::Rg16Sfloat;
    rhi::GraphicsPipelineDescription description;
    description.name = prepass ? "grass prepass" : "grass opaque";
    description.layout = draw_pipeline_layout_;
    description.vertex_shader = modules_[1];
    description.fragment_shader = fragment;
    if (!prepass) {
        description.alternative_specialization = {&pipeline::kUnsizedLights, 1};
    }
    description.color_attachments =
        Span<const rhi::ColorAttachmentState>(colors, prepass ? 2U : 1U);
    description.sample_count = setup.sample_count;
    description.depth_stencil.format = setup.depth_format;
    description.depth_stencil.depth_test_enable = true;
    description.depth_stencil.depth_write_enable = prepass;
    description.depth_stencil.depth_compare =
        prepass ? rhi::CompareOp::GreaterOrEqual : rhi::CompareOp::Equal;
    description.rasterisation.cull_mode = rhi::CullMode::None;
    return device_->create_graphics_pipeline(description);
}

Status GrassRenderer::create_buffer(const char* name, u64 bytes, rhi::BufferUsage usage,
                                    rhi::MemoryUse memory, rhi::BufferHandle& out) noexcept {
    rhi::BufferDescription description;
    description.name = name;
    description.size = bytes;
    description.usage = usage;
    description.memory = memory;
    Expected<rhi::BufferHandle, Error> made = device_->create_buffer(description);
    if (!made) {
        return make_unexpected(made.error());
    }
    out = *made;
    if (memory != rhi::MemoryUse::DeviceLocal && device_->buffer_mapped_pointer(out) == nullptr) {
        return fail(ErrorCode::Internal, "a grass buffer is not mapped");
    }
    return ok();
}

Status GrassRenderer::create_indices() noexcept {
    u16 indices[kNearIndices + kFarIndices];
    const u32 near_count = append_blade_indices(kNearSegments, 0, indices);
    append_blade_indices(kFarSegments, kFarVertex, indices + near_count);
    if (Status made = create_buffer("grass indices", sizeof(indices), rhi::BufferUsage::Index,
                                    rhi::MemoryUse::Upload, indices_);
        !made) {
        return made;
    }
    write_to(*device_, indices_, Span<const u16>(indices));
    return ok();
}

Status GrassRenderer::create_slot(Slot& slot) noexcept {
    const u64 chunks = u64{description_.max_patches} + (description_.max_blades / kGroup) + 1U;
    const u64 blade_bytes = u64{description_.max_blades} * sizeof(GpuGrassBlade);
    const rhi::BufferUsage storage = rhi::BufferUsage::Storage;
    const rhi::BufferUsage copied_from = rhi::BufferUsage::TransferSource;
    const rhi::BufferUsage copied_to = rhi::BufferUsage::TransferDestination;
    struct Request {
        const char* name;
        u64 bytes;
        rhi::BufferUsage usage;
        rhi::MemoryUse memory;
        rhi::BufferHandle* out;
    };
    const Request requests[] = {
        {"grass frame", sizeof(GpuFrame), storage, rhi::MemoryUse::Upload, &slot.frame},
        {"grass patches", u64{description_.max_patches} * sizeof(GpuPatch), storage,
         rhi::MemoryUse::Upload, &slot.patches},
        {"grass chunks", chunks * sizeof(GpuChunk), storage, rhi::MemoryUse::Upload, &slot.chunks},
        {"grass interaction", u64{kMaxPrimitives} * sizeof(GpuPrimitive), storage,
         rhi::MemoryUse::Upload, &slot.primitives},
        {"grass trail", u64{kMaxTrailCells} * kMaxTrailCells, storage, rhi::MemoryUse::Upload,
         &slot.trail},
        {"grass blades", blade_bytes, storage | copied_from, rhi::MemoryUse::DeviceLocal,
         &slot.blades},
        {"grass arguments", kArgumentBytes,
         storage | copied_from | copied_to | rhi::BufferUsage::Indirect,
         rhi::MemoryUse::DeviceLocal, &slot.arguments},
        {"grass cleared arguments", kArgumentBytes, copied_from, rhi::MemoryUse::Upload,
         &slot.cleared},
        {"grass counts", kArgumentBytes, copied_to, rhi::MemoryUse::Readback, &slot.counts},
        {"grass blades copy", blade_bytes, copied_to, rhi::MemoryUse::Readback, &slot.copied},
    };
    for (const Request& request : requests) {
        if (request.out == &slot.copied && !description_.read_back) {
            continue;
        }
        if (Status made = create_buffer(request.name, request.bytes, request.usage, request.memory,
                                        *request.out);
            !made) {
            return made;
        }
    }
    const Expansion cleared{{{kNearIndices, 0, 0, 0, 0}, {kFarIndices, 0, kNearIndices, 0, 0}},
                            {0, 0}};
    write_to(*device_, slot.cleared, Span<const Expansion>(&cleared, 1));
    return write_sets(slot);
}

Status GrassRenderer::write_sets(Slot& slot) noexcept {
    const rhi::BufferHandle expand[kExpandBindings] = {slot.frame,      slot.patches, slot.chunks,
                                                       slot.primitives, slot.trail,   slot.blades,
                                                       slot.arguments};
    const rhi::BufferHandle draw[2] = {slot.frame, slot.blades};
    const auto write = [this](rhi::DescriptorSetLayoutHandle layout,
                              Span<const rhi::BufferHandle> buffers,
                              rhi::DescriptorSetHandle& out) noexcept -> Status {
        Expected<rhi::DescriptorSetHandle, Error> set =
            device_->allocate_descriptor_set(layout, false);
        if (!set) {
            return make_unexpected(set.error());
        }
        out = *set;
        rhi::DescriptorWrite writes[kExpandBindings];
        for (u32 binding = 0; binding < buffers.size(); ++binding) {
            writes[binding].binding = binding;
            writes[binding].kind = rhi::DescriptorKind::StorageBuffer;
            writes[binding].buffer = buffers[binding];
        }
        return device_->update_descriptor_set(
            out, Span<const rhi::DescriptorWrite>(writes, buffers.size()));
    };
    if (Status made = write(expand_layout_, Span<const rhi::BufferHandle>(expand), slot.expand_set);
        !made) {
        return made;
    }
    return write(draw_layout_, Span<const rhi::BufferHandle>(draw), slot.draw_set);
}

// --- A frame -------------------------------------------------------------------------------------

Status GrassRenderer::prepare(u32 slot, const GrassFrameInput& input) noexcept {
    const Status planned = plan(input);
    return planned ? upload(slot, input) : planned;
}

Status GrassRenderer::plan(const GrassFrameInput& input) noexcept {
    if (device_ == nullptr || input.field == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the grass has no device or no field");
    }
    const GrassBudget budget = budget_of(input);
    plan_.clear();
    Expected<GrassReport, Error> planned = input.field->plan(budget, input.view, plan_);
    if (!planned) {
        return make_unexpected(planned.error());
    }
    planned_ = *planned;
    // More patches than the buffer holds: the far ones go, and the report says so.
    for (usize index = description_.max_patches; index < plan_.size(); ++index) {
        planned_.blades_expanded -= plan_[index].blades;
        --planned_.patches_expanded;
        ++planned_.patches_over_budget;
    }
    return pack_patches(input);
}

Status GrassRenderer::upload(u32 slot, const GrassFrameInput& input) noexcept {
    if (device_ == nullptr || slot >= device_->frames_in_flight()) {
        return fail(ErrorCode::InvalidArgument, "that frame slot does not exist");
    }
    slot_ = slot;
    declared_ = false;
    read_last(slots_[slot]);
    chunks_ = static_cast<u32>(chunk_words_.size() / kChunkWords);
    write_to(*device_, slots_[slot].patches, Span<const u32>(patch_words_.span()));
    write_to(*device_, slots_[slot].chunks, Span<const u32>(chunk_words_.span()));
    upload_interaction(slots_[slot], input);
    upload_frame(slots_[slot], input, budget_of(input));
    return ok();
}

GrassBudget GrassRenderer::budget_of(const GrassFrameInput& input) const noexcept {
    GrassBudget budget = input.tier.budget;
    budget.max_blades = math::min(budget.max_blades, description_.max_blades);
    return budget;
}

Status GrassRenderer::pack_patches(const GrassFrameInput& input) noexcept {
    const world::WorldVec3d& eye = input.view.eye;
    const u32 count = math::min(static_cast<u32>(plan_.size()), description_.max_patches);
    usize chunk_count = 0;
    for (u32 index = 0; index < count; ++index) {
        chunk_count += (plan_[index].blades + kGroup - 1U) / kGroup;
    }
    if (Status sized = patch_words_.resize(count * kPatchWords); !sized) {
        return sized;
    }
    if (Status sized = chunk_words_.resize(chunk_count * kChunkWords); !sized) {
        return sized;
    }
    u32* chunk_out = chunk_words_.data();
    u32 place = 0;
    for (u32 index = 0; index < count; ++index) {
        const GrassPlanEntry& entry = plan_[index];
        const GrassPatch& patch = input.field->patch(entry.patch);
        const world::WorldVec3d origin = input.field->patch_origin(entry.patch);
        const u64 key = grass_draw_key(patch);
        const GpuPatch packed{
            {relative(origin.x, eye.x), relative(static_cast<f64>(patch.base_height), eye.y),
             relative(origin.z, eye.z), patch.edge_metres()},
            {patch.height_dx, patch.height_dz, static_cast<f32>(patch.height_cm) * 0.01F,
             static_cast<f32>(patch.height_variance_cm) * 0.01F},
            {static_cast<u32>(key), static_cast<u32>(key >> 32U)},
            static_cast<f32>(patch.orientation) * (math::kTwoPi / 256.0F),
            static_cast<f32>(patch.spread_degrees) * math::kDegToRad,
            entry.ranked,
            {}};
        std::memcpy(patch_words_.data() + (index * kPatchWords), &packed, sizeof(packed));
        for (u32 first = 0; first < entry.blades; first += kGroup) {
            const u32 blades = math::min(entry.blades - first, kGroup);
            const GpuChunk chunk{index, first, blades, place};
            std::memcpy(chunk_out, &chunk, sizeof(chunk));
            chunk_out += kChunkWords;
            place += blades;
        }
    }
    return ok();
}

void GrassRenderer::upload_interaction(const Slot& slot, const GrassFrameInput& input) noexcept {
    if (input.interaction == nullptr) {
        return;
    }
    auto* out = static_cast<GpuPrimitive*>(device_->buffer_mapped_pointer(slot.primitives));
    const world::WorldVec3d& eye = input.view.eye;
    const Span<const InteractionPrimitive> admitted = input.interaction->admitted();
    const u32 count = math::min(static_cast<u32>(admitted.size()), kMaxPrimitives);
    for (u32 index = 0; index < count; ++index) {
        const InteractionPrimitive& primitive = admitted[index];
        out[index] = GpuPrimitive{
            {relative(primitive.position.x, eye.x), relative(primitive.position.z, eye.z),
             primitive.radius_metres, primitive.strength},
            {primitive.extent.x, primitive.extent.z},
            static_cast<u32>(primitive.shape),
            static_cast<u32>(primitive.effect)};
    }
    if (input.interaction->bounds().trail_cells <= kMaxTrailCells) {
        write_to(*device_, slot.trail, input.interaction->trail());
    }
}

void GrassRenderer::upload_frame(const Slot& slot, const GrassFrameInput& input,
                                 const GrassBudget& budget) noexcept {
    GpuFrame frame = {};
    const world::WorldVec3d& eye = input.view.eye;
    frame.counts[0] = math::min(input.view.plane_count, 6U);
    for (u32 plane = 0; plane < frame.counts[0]; ++plane) {
        const f64(&edge)[4] = input.view.planes[plane];
        for (u32 axis = 0; axis < 3U; ++axis) {
            frame.planes[plane][axis] = static_cast<f32>(edge[axis]);
        }
        frame.planes[plane][3] =
            static_cast<f32>(edge[3] + (edge[0] * eye.x) + (edge[1] * eye.y) + (edge[2] * eye.z));
    }
    frame.falloff[0] = budget.distance_metres;
    frame.falloff[1] = budget.full_density_metres;
    frame.falloff[2] = budget.min_density;
    frame.falloff[3] = input.tier.near_metres;
    if (input.interaction != nullptr) {
        const InteractionBounds& bounds = input.interaction->bounds();
        const world::WorldVec3d corner = input.interaction->trail_origin();
        frame.counts[2] =
            math::min(static_cast<u32>(input.interaction->admitted().size()), kMaxPrimitives);
        const bool readable =
            !input.interaction->trail().empty() && bounds.trail_cells <= kMaxTrailCells;
        frame.counts[3] = readable ? bounds.trail_cells : 0;
        frame.trail[0] = relative(corner.x, eye.x);
        frame.trail[1] = relative(corner.z, eye.z);
        frame.trail[2] = bounds.trail_cell_metres();
    }
    frame.anchor[0] = static_cast<f32>(std::fmod(eye.x, kAnchorWrap));
    frame.anchor[1] = static_cast<f32>(std::fmod(eye.z, kAnchorWrap));
    frame.anchor[2] = input.time_seconds;
    frame.anchor[3] = input.previous_time_seconds;
    frame.wind[0] = input.wind.x;
    frame.wind[1] = input.wind.z;
    frame.wind[2] = input.previous_wind.x;
    frame.wind[3] = input.previous_wind.z;
    frame.blade[0] = input.look.width_metres;
    frame.blade[1] = input.pixel_at_one_metre;
    frame.blade[2] = input.tier.min_pixels;
    frame.blade[3] = input.look.transmission;
    frame.ground[0] = relative(input.ground.corner_x, eye.x);
    frame.ground[1] = relative(input.ground.corner_z, eye.z);
    frame.ground[2] = 1.0F / input.ground.metres;
    frame.slots[0] = input.ground.slot;
    frame.tip[0] = input.look.tip.x;
    frame.tip[1] = input.look.tip.y;
    frame.tip[2] = input.look.tip.z;
    frame.tip[3] = input.look.tip_share;
    write_to(*device_, slot.frame, Span<const GpuFrame>(&frame, 1));
}

void GrassRenderer::set_receiver(u32 draw_index) noexcept {
    if (device_ != nullptr) {
        auto* bytes = static_cast<u8*>(device_->buffer_mapped_pointer(slots_[slot_].frame));
        std::memcpy(bytes + kReceiverOffset, &draw_index, sizeof(draw_index));
    }
}

void GrassRenderer::read_last(Slot& slot) noexcept {
    if (slot.drawn) {
        Expansion last = {};
        std::memcpy(&last, device_->buffer_mapped_pointer(slot.counts), sizeof(last));
        drawn_.near_blades = last.blades[0];
        drawn_.far_blades = last.blades[1];
        slot.drawn = false;
    }
    u64 stamps[kStampCount] = {};
    if (timestamps_.read(Span<u64>(stamps))) {
        const auto between = [&stamps](u32 first) noexcept {
            return static_cast<f64>(stamps[first + 1U] - stamps[first]) * 1.0e-6;
        };
        drawn_.timed = true;
        drawn_.expand_ms = between(0);
        drawn_.prepass_ms = between(2);
        drawn_.opaque_ms = between(4);
    }
}

Status GrassRenderer::declare(RenderGraph& graph) noexcept {
    if (chunks_ == 0) {
        return ok();
    }
    using rhi::Access;
    using rhi::QueueKind;
    const Slot& slot = slots_[slot_];
    const u64 blade_bytes = u64{description_.max_blades} * sizeof(GpuGrassBlade);
    arguments_id_ = import(graph, "grass arguments", slot.arguments, kArgumentBytes,
                           rhi::BufferUsage::Storage | rhi::BufferUsage::Indirect);
    const ResourceId blades =
        import(graph, "grass blades", slot.blades, blade_bytes, rhi::BufferUsage::Storage);
    const ResourceId counts = import(graph, "grass counts", slot.counts, kArgumentBytes,
                                     rhi::BufferUsage::TransferDestination);
    timestamps_.advance();
    graph.add_pass("grass clear", QueueKind::Graphics)
        .write(arguments_id_, Access::TransferWrite)
        .record(&record_clear, this);
    graph.add_pass("grass expand", QueueKind::Graphics)
        .write(arguments_id_, Access::ComputeStorageReadWrite)
        .write(blades, Access::ComputeStorageWrite)
        .record(&record_expand, this);
    if (description_.read_back) {
        const ResourceId copied = import(graph, "grass blades copy", slot.copied, blade_bytes,
                                         rhi::BufferUsage::TransferDestination);
        graph.add_pass("grass copy", QueueKind::Graphics)
            .read(arguments_id_, Access::TransferRead)
            .read(blades, Access::TransferRead)
            .write(counts, Access::TransferWrite)
            .write(copied, Access::TransferWrite)
            .record(&record_copy, this);
        graph.add_pass("grass host", QueueKind::Graphics)
            .read(counts, Access::HostRead)
            .read(copied, Access::HostRead)
            .side_effect();
    } else {
        graph.add_pass("grass copy", QueueKind::Graphics)
            .read(arguments_id_, Access::TransferRead)
            .write(counts, Access::TransferWrite)
            .record(&record_copy, this);
        graph.add_pass("grass host", QueueKind::Graphics)
            .read(counts, Access::HostRead)
            .side_effect();
    }
    reads_[0] = rendering::FrameResourceRead{blades, Access::VertexStorageRead};
    reads_[1] = rendering::FrameResourceRead{arguments_id_, Access::IndirectCommandRead};
    declared_ = true;
    slots_[slot_].drawn = true;
    return graph.status();
}

Span<const rendering::FrameResourceRead> GrassRenderer::reads() const noexcept {
    return declared_ ? Span<const rendering::FrameResourceRead>(reads_)
                     : Span<const rendering::FrameResourceRead>();
}

Status GrassRenderer::extend(pipeline::FrameRecorder& recorder) noexcept {
    for (const rendering::FramePassKind kind :
         {rendering::FramePassKind::DepthPrepass, rendering::FramePassKind::Opaque}) {
        pipeline::PassExtension extension;
        extension.kind = kind;
        extension.record = &record_draw;
        extension.user = this;
        if (Status added = recorder.add_extension(extension); !added) {
            return added;
        }
    }
    return ok();
}

void GrassRenderer::record_clear(const PassContext& context, void* user) noexcept {
    const auto* self = static_cast<const GrassRenderer*>(user);
    const Slot& slot = self->slots_[self->slot_];
    if (self->timestamps_.created()) {
        self->timestamps_.reset(*context.commands);
    }
    rhi::BufferCopy region;
    region.size = kArgumentBytes;
    context.commands->copy_buffer(slot.cleared, slot.arguments,
                                  Span<const rhi::BufferCopy>(&region, 1));
}

void GrassRenderer::record_expand(const PassContext& context, void* user) noexcept {
    const auto* self = static_cast<const GrassRenderer*>(user);
    const Slot& slot = self->slots_[self->slot_];
    rhi::CommandBuffer& commands = *context.commands;
    if (self->timestamps_.created()) {
        self->timestamps_.stamp(commands, 0);
    }
    commands.bind_compute_pipeline(self->expand_);
    commands.bind_descriptor_sets(self->expand_pipeline_layout_, 0,
                                  Span<const rhi::DescriptorSetHandle>(&slot.expand_set, 1));
    commands.dispatch(self->chunks_, 1, 1);
    if (self->timestamps_.created()) {
        self->timestamps_.stamp(commands, 1);
    }
}

void GrassRenderer::record_copy(const PassContext& context, void* user) noexcept {
    const auto* self = static_cast<const GrassRenderer*>(user);
    const Slot& slot = self->slots_[self->slot_];
    rhi::BufferCopy region;
    region.size = kArgumentBytes;
    context.commands->copy_buffer(slot.arguments, slot.counts,
                                  Span<const rhi::BufferCopy>(&region, 1));
    if (self->description_.read_back) {
        region.size = u64{self->description_.max_blades} * sizeof(GpuGrassBlade);
        context.commands->copy_buffer(slot.blades, slot.copied,
                                      Span<const rhi::BufferCopy>(&region, 1));
    }
}

void GrassRenderer::record_draw(const pipeline::ExtensionContext& context, void* user) noexcept {
    auto* self = static_cast<GrassRenderer*>(user);
    if (!self->declared_) {
        return;
    }
    const Slot& slot = self->slots_[self->slot_];
    const bool prepass = context.kind == rendering::FramePassKind::DepthPrepass;
    const u32 stamp = prepass ? 2U : 4U;
    rhi::CommandBuffer& commands = *context.commands;
    if (self->timestamps_.created()) {
        self->timestamps_.stamp(commands, stamp);
    }
    context.recorder->bindings()->bind_lit(commands, prepass ? self->prepass_ : self->opaque_);
    commands.bind_descriptor_sets(self->draw_pipeline_layout_, kDrawSet,
                                  Span<const rhi::DescriptorSetHandle>(&slot.draw_set, 1));
    commands.bind_index_buffer(self->indices_, 0, false);
    commands.draw_indexed_indirect(slot.arguments, 0, 2, sizeof(DrawArguments));
    if (self->timestamps_.created()) {
        self->timestamps_.stamp(commands, stamp + 1U);
        if (!prepass) {
            self->timestamps_.complete();
        }
    }
}

Status GrassRenderer::read_blades(Array<GpuGrassBlade>& out) const noexcept {
    if (device_ == nullptr || !description_.read_back) {
        return fail(ErrorCode::InvalidArgument, "the grass was not created to be read back");
    }
    const Slot& slot = slots_[slot_];
    Expansion last = {};
    std::memcpy(&last, device_->buffer_mapped_pointer(slot.counts), sizeof(last));
    const auto* blades =
        static_cast<const GpuGrassBlade*>(device_->buffer_mapped_pointer(slot.copied));
    out.clear();
    if (Status kept = out.reserve(usize{last.blades[0]} + last.blades[1]); !kept) {
        return kept;
    }
    const u32 places = math::max(last.draws[0].instance_count, last.draws[1].instance_count);
    for (u32 place = 0; place < places; ++place) {
        if (blades[place].height_width != 0) {
            (void)out.push_back(blades[place]);
        }
    }
    return ok();
}

}  // namespace cy::foliage
