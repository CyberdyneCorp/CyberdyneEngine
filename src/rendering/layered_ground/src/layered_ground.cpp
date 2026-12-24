// SPDX-License-Identifier: MIT
// See layered_ground.h.

#include <cy/rendering/layered_ground/layered_ground.h>
#include <cy/rendering/layered_surface/layered_surface.h>

#include <algorithm>
#include <cstring>

#include "layered_ground_spirv.h"

namespace cy::rendering::layered {
namespace {

constexpr const char* kTierNames[] = {"baked", "low", "medium", "high"};
/// The frame's three sets and the ground's.
constexpr u32 kSetCount = 4;
constexpr u32 kGroundSet = kSetCount - 1U;
constexpr u32 kTableBinding = 0;
constexpr u32 kPlaceBinding = 1;
/// Room for the most layers a region declares, so another table without heights replaces this one
/// in place whatever its layers are. One with heights is held to the size of the first.
constexpr u32 kTableWords = kLayerTableHeaderWords + (kMaxRegionLayers * kLayerRecordWords);

}  // namespace

const char* ground_tier_name(GroundTier tier) noexcept {
    return kTierNames[static_cast<u32>(tier)];
}

bool parse_ground_tier(const char* name, GroundTier& out) noexcept {
    for (u32 tier = 0; tier < std::size(kTierNames); ++tier) {
        if (std::strcmp(name, kTierNames[tier]) == 0) {
            out = static_cast<GroundTier>(tier);
            return true;
        }
    }
    return false;
}

u32 ground_tier_features(GroundTier tier) noexcept {
    switch (tier) {
        case GroundTier::High:
            return kLayerAllFeatures;
        case GroundTier::Medium:
            return kLayerNormalMaps | kLayerSideProjection | kLayerWetShore | kLayerMeetsMeshes;
        case GroundTier::Low:
        case GroundTier::Baked:
            break;
    }
    return 0;
}

GroundChoice choose_ground(GroundTier wanted, u32 needed, u32 free_slots,
                           u32 max_descriptor_sets) noexcept {
    if (wanted == GroundTier::Baked) {
        return {};
    }
    if (max_descriptor_sets < kSetCount) {
        return {GroundTier::Baked, "the device binds fewer than four descriptor sets"};
    }
    if (needed > free_slots) {
        return {GroundTier::Baked, "the frame's texture table has no room for the layers"};
    }
    return {wanted, nullptr};
}

f32 ground_anisotropy(GroundTier tier) noexcept {
    return tier == GroundTier::High ? 8.0F : 1.0F;
}

bool samples_layer_blocks(const rhi::DeviceCapabilities& capabilities) noexcept {
    const rhi::Format formats[] = {rhi::Format::Bc7Srgb, rhi::Format::Bc7Unorm,
                                   rhi::Format::Bc5Unorm};
    return std::ranges::all_of(formats, [&](rhi::Format format) {
        return rhi::has_feature(capabilities.format_features(format),
                                rhi::FormatFeature::SampledImage);
    });
}

Vec3 eye_from_corner(Vec3 eye, f64 corner_x, f64 corner_z) noexcept {
    return Vec3{static_cast<f32>(static_cast<f64>(eye.x) - corner_x), eye.y,
                static_cast<f32>(static_cast<f64>(eye.z) - corner_z)};
}

LayeredGround::~LayeredGround() {
    destroy();
}

void LayeredGround::destroy() noexcept {
    if (device_ == nullptr) {
        return;
    }
    for (const rhi::GraphicsPipelineHandle pipeline : {pipeline_, standing_pipeline_}) {
        if (!pipeline.is_null()) {
            device_->destroy_graphics_pipeline(pipeline);
        }
    }
    if (!layout_.is_null()) {
        device_->destroy_pipeline_layout(layout_);
    }
    if (!set_layout_.is_null()) {
        device_->destroy_descriptor_set_layout(set_layout_);
    }
    for (const rhi::ShaderModuleHandle fragment : {fragment_, standing_fragment_}) {
        if (!fragment.is_null()) {
            device_->destroy_shader_module(fragment);
        }
    }
    if (!table_.is_null()) {
        device_->destroy_buffer(table_);
    }
    for (rhi::BufferHandle& buffer : places_) {
        if (!buffer.is_null()) {
            device_->destroy_buffer(buffer);
        }
        buffer = {};
    }
    pipeline_ = {};
    standing_pipeline_ = {};
    layout_ = {};
    set_layout_ = {};
    fragment_ = {};
    standing_fragment_ = {};
    table_ = {};
    table_words_ = 0;
    meets_ = false;
    device_ = nullptr;
}

Status LayeredGround::create(rhi::Device& device, const pipeline::FramePipelines& pipelines,
                             Span<const u32> table) noexcept {
    destroy();
    if (!layer_table_valid(table)) {
        return fail(ErrorCode::InvalidArgument, "the ground's layer table is not valid");
    }
    device_ = &device;
    Status made = create_layout(pipelines);
    if (made) {
        made = create_variant(pipelines, "layered ground",
                              Span<const u32>(kLayeredGroundFragmentSpirv), fragment_, pipeline_);
    }
    if (made && layer_table_meets(table)) {
        made = create_variant(pipelines, "mesh on layered ground",
                              Span<const u32>(kStandingMeshFragmentSpirv), standing_fragment_,
                              standing_pipeline_);
    }
    if (made) {
        table_words_ = std::max<usize>(kTableWords, table.size());
        made = create_buffer("ground layers", table_words_ * sizeof(u32), table_);
    }
    if (made) {
        made = set_table(table);
    }
    for (u32 slot = 0; slot < rhi::kMaxFramesInFlight && made; ++slot) {
        made = create_buffer("ground place", 4U * sizeof(f32), places_[slot]);
    }
    if (made) {
        made = create_sets();
    }
    if (!made) {
        destroy();
    }
    return made;
}

Status LayeredGround::set_table(Span<const u32> table) noexcept {
    if (!layer_table_valid(table)) {
        return fail(ErrorCode::InvalidArgument, "the ground's layer table is not valid");
    }
    if (table_.is_null()) {
        return fail(ErrorCode::Unavailable, "the ground was not created");
    }
    if (table.size() > table_words_) {
        return fail(ErrorCode::InvalidArgument,
                    "the ground's layer table is larger than the one it was created with");
    }
    std::memcpy(device_->buffer_mapped_pointer(table_), table.data(), table.size() * sizeof(u32));
    meets_ = layer_table_meets(table);
    return ok();
}

Status LayeredGround::create_layout(const pipeline::FramePipelines& pipelines) noexcept {
    rhi::DescriptorBinding bindings[2];
    for (u32 binding = 0; binding < 2U; ++binding) {
        bindings[binding].binding = binding;
        bindings[binding].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[binding].stages = rhi::ShaderStage::Fragment;
    }
    rhi::DescriptorSetLayoutDescription set;
    set.name = "layered ground";
    set.bindings = Span<const rhi::DescriptorBinding>(bindings);
    auto set_layout = device_->create_descriptor_set_layout(set);
    if (!set_layout) {
        return make_unexpected(set_layout.error());
    }
    set_layout_ = *set_layout;

    rhi::DescriptorSetLayoutHandle sets[kSetCount];
    for (u32 index = 0; index < kGroundSet; ++index) {
        sets[index] = pipelines.set_layout(index);
    }
    sets[kGroundSet] = set_layout_;
    const rhi::PushConstantRange range{rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, 0,
                                       sizeof(pipeline::DrawPush)};
    rhi::PipelineLayoutDescription layout;
    layout.name = "layered ground";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(sets);
    layout.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    auto made_layout = device_->create_pipeline_layout(layout);
    if (!made_layout) {
        return make_unexpected(made_layout.error());
    }
    layout_ = *made_layout;
    return ok();
}

Status LayeredGround::create_variant(const pipeline::FramePipelines& pipelines, const char* name,
                                     Span<const u32> spirv, rhi::ShaderModuleHandle& fragment,
                                     rhi::GraphicsPipelineHandle& out) noexcept {
    rhi::ShaderModuleDescription module;
    module.name = name;
    module.stage = rhi::ShaderStage::Fragment;
    module.entry_point = "main";
    module.spirv = spirv;
    auto made = device_->create_shader_module(module);
    if (!made) {
        return make_unexpected(made.error());
    }
    fragment = *made;
    auto variant = pipelines.create_vertex_variant(pipeline::FramePipelineKind::Opaque,
                                                   pipelines.forward_vertex(), layout_, fragment);
    if (!variant) {
        return make_unexpected(variant.error());
    }
    out = *variant;
    return ok();
}

Status LayeredGround::create_buffer(const char* name, u64 bytes, rhi::BufferHandle& out) noexcept {
    rhi::BufferDescription description;
    description.name = name;
    description.size = bytes;
    description.usage = rhi::BufferUsage::Storage;
    description.memory = rhi::MemoryUse::Upload;
    auto made = device_->create_buffer(description);
    if (!made) {
        return make_unexpected(made.error());
    }
    out = *made;
    if (device_->buffer_mapped_pointer(out) == nullptr) {
        return fail(ErrorCode::Internal, "a ground buffer is not mapped");
    }
    return ok();
}

Status LayeredGround::create_sets() noexcept {
    for (u32 slot = 0; slot < rhi::kMaxFramesInFlight; ++slot) {
        auto set = device_->allocate_descriptor_set(set_layout_, false);
        if (!set) {
            return make_unexpected(set.error());
        }
        sets_[slot] = *set;
        rhi::DescriptorWrite writes[2];
        writes[0].binding = kTableBinding;
        writes[0].kind = rhi::DescriptorKind::StorageBuffer;
        writes[0].buffer = table_;
        writes[1].binding = kPlaceBinding;
        writes[1].kind = rhi::DescriptorKind::StorageBuffer;
        writes[1].buffer = places_[slot];
        if (Status written = device_->update_descriptor_set(
                sets_[slot], Span<const rhi::DescriptorWrite>(writes));
            !written) {
            return written;
        }
    }
    return ok();
}

void LayeredGround::place(u32 slot, Vec3 eye_from_corner, f32 water) noexcept {
    slot_ = slot % rhi::kMaxFramesInFlight;
    const f32 words[4] = {eye_from_corner.x, eye_from_corner.y, eye_from_corner.z, water};
    std::memcpy(device_->buffer_mapped_pointer(places_[slot_]), words, sizeof(words));
}

Vec3 LayeredGround::placed(u32 slot) const noexcept {
    f32 words[3] = {};
    std::memcpy(words, device_->buffer_mapped_pointer(places_[slot % rhi::kMaxFramesInFlight]),
                sizeof(words));
    return Vec3{words[0], words[1], words[2]};
}

f32 LayeredGround::placed_water(u32 slot) const noexcept {
    f32 words[4] = {};
    std::memcpy(words, device_->buffer_mapped_pointer(places_[slot % rhi::kMaxFramesInFlight]),
                sizeof(words));
    return words[3];
}

void LayeredGround::select(pipeline::DrawPipelineSelection& out) const noexcept {
    select(pipeline_, out);
}

bool LayeredGround::select_standing(pipeline::DrawPipelineSelection& out) const noexcept {
    if (!meets_ || standing_pipeline_.is_null()) {
        return false;
    }
    select(standing_pipeline_, out);
    return true;
}

void LayeredGround::select(rhi::GraphicsPipelineHandle pipeline,
                           pipeline::DrawPipelineSelection& out) const noexcept {
    out.pipeline = pipeline;
    out.layout = layout_;
    out.material_set = sets_[slot_];
    out.vertex_streams = pipeline::kForwardPassStreamCount;
}

}  // namespace cy::rendering::layered
