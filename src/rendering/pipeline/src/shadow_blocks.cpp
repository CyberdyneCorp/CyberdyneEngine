// SPDX-License-Identifier: MIT
#include <cy/rendering/pipeline/shadow_blocks.h>

#include <cy/rendering/graph/executor.h>

#include "frame_msl.h"
#include "frame_spirv.h"
#include "shadow_module.h"

namespace cy::rendering::pipeline {
namespace {

[[nodiscard]] rhi::Rect2D blocks_of(const rhi::Rect2D& tile) noexcept {
    constexpr auto kSide = static_cast<i32>(kShadowBlock);
    return {tile.x / kSide, tile.y / kSide, tile.width / kShadowBlock, tile.height / kShadowBlock};
}

}  // namespace

ShadowBlocks::~ShadowBlocks() {
    destroy();
}

void ShadowBlocks::destroy_target() noexcept {
    if (!view_.is_null()) {
        device_->destroy_texture_view(view_);
    }
    if (!texture_.is_null()) {
        device_->destroy_texture(texture_);
    }
    view_ = {};
    texture_ = {};
    width_ = 0;
    height_ = 0;
    written_ = false;
}

void ShadowBlocks::destroy() noexcept {
    if (device_ == nullptr) {
        return;
    }
    destroy_target();
    timer_.destroy();
    if (!pipeline_.is_null()) {
        device_->destroy_graphics_pipeline(pipeline_);
    }
    if (!layout_.is_null()) {
        device_->destroy_pipeline_layout(layout_);
    }
    if (!set_.is_null()) {
        device_->destroy_descriptor_set_layout(set_);
    }
    if (!sampler_.is_null()) {
        device_->destroy_sampler(sampler_);
    }
    for (rhi::ShaderModuleHandle& module : modules_) {
        if (!module.is_null()) {
            device_->destroy_shader_module(module);
        }
        module = {};
    }
    pipeline_ = {};
    layout_ = {};
    set_ = {};
    sampler_ = {};
    device_ = nullptr;
}

Status ShadowBlocks::create_pipeline() noexcept {
    Expected<rhi::ShaderModuleHandle, Error> vertex = make_shadow_module(
        *device_, rhi::ShaderStage::Vertex, "fullscreenVertex",
        shader_words(kFrameResolveVertexSpirv), shader_text(kFrameResolveVertexMsl));
    if (!vertex) {
        return make_unexpected(vertex.error());
    }
    modules_[0] = *vertex;
    Expected<rhi::ShaderModuleHandle, Error> fragment = make_shadow_module(
        *device_, rhi::ShaderStage::Fragment, "shadowBlocks", shader_words(kFrameShadowBlocksSpirv),
        shader_text(kFrameShadowBlocksMsl));
    if (!fragment) {
        return make_unexpected(fragment.error());
    }
    modules_[1] = *fragment;

    rhi::SamplerDescription nearest;
    nearest.name = "shadow blocks";
    nearest.min_filter = rhi::Filter::Nearest;
    nearest.mag_filter = rhi::Filter::Nearest;
    nearest.mipmap_mode = rhi::MipmapMode::Nearest;
    nearest.address_u = rhi::AddressMode::ClampToEdge;
    nearest.address_v = rhi::AddressMode::ClampToEdge;
    nearest.address_w = rhi::AddressMode::ClampToEdge;
    Expected<rhi::SamplerHandle, Error> sampler = device_->create_sampler(nearest);
    if (!sampler) {
        return make_unexpected(sampler.error());
    }
    sampler_ = *sampler;

    rhi::DescriptorBinding bindings[2];
    bindings[0].binding = 0;
    bindings[0].kind = rhi::DescriptorKind::SampledTexture;
    bindings[0].stages = rhi::ShaderStage::Fragment;
    bindings[1].binding = 1;
    bindings[1].kind = rhi::DescriptorKind::Sampler;
    bindings[1].stages = rhi::ShaderStage::Fragment;
    rhi::DescriptorSetLayoutDescription set;
    set.name = "shadow blocks";
    set.bindings = bindings;
    Expected<rhi::DescriptorSetLayoutHandle, Error> made_set =
        device_->create_descriptor_set_layout(set);
    if (!made_set) {
        return make_unexpected(made_set.error());
    }
    set_ = *made_set;
    rhi::PipelineLayoutDescription layout;
    layout.name = "shadow blocks";
    layout.set_layouts = {&set_, 1};
    Expected<rhi::PipelineLayoutHandle, Error> made_layout =
        device_->create_pipeline_layout(layout);
    if (!made_layout) {
        return make_unexpected(made_layout.error());
    }
    layout_ = *made_layout;

    rhi::ColorAttachmentState color;
    color.format = rhi::Format::R32Sfloat;
    rhi::GraphicsPipelineDescription description;
    description.name = "shadow blocks";
    description.layout = layout_;
    description.vertex_shader = modules_[0];
    description.fragment_shader = modules_[1];
    description.color_attachments = {&color, 1};
    description.rasterisation.cull_mode = rhi::CullMode::None;
    description.depth_stencil.format = rhi::Format::Undefined;
    description.depth_stencil.depth_test_enable = false;
    description.depth_stencil.depth_write_enable = false;
    Expected<rhi::GraphicsPipelineHandle, Error> pipeline =
        device_->create_graphics_pipeline(description);
    if (!pipeline) {
        return make_unexpected(pipeline.error());
    }
    pipeline_ = *pipeline;
    return ok();
}

Status ShadowBlocks::create_target(u32 width, u32 height) noexcept {
    rhi::TextureDescription texture;
    texture.name = "shadow blocks";
    texture.format = rhi::Format::R32Sfloat;
    texture.extent = rhi::Extent3D{width, height, 1};
    texture.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled;
    Expected<rhi::TextureHandle, Error> made = device_->create_texture(texture);
    if (!made) {
        return make_unexpected(made.error());
    }
    texture_ = *made;
    rhi::TextureViewDescription sampled;
    sampled.name = "shadow blocks sampled";
    sampled.texture = texture_;
    Expected<rhi::TextureViewHandle, Error> view = device_->create_texture_view(sampled);
    if (!view) {
        return make_unexpected(view.error());
    }
    view_ = *view;
    width_ = width;
    height_ = height;
    return ok();
}

Status ShadowBlocks::make_room(rhi::Device& device, u32 width, u32 height) noexcept {
    const u32 across = width / kShadowBlock;
    const u32 down = height / kShadowBlock;
    if (created() && across == width_ && down == height_) {
        return ok();
    }
    if (device_ == nullptr) {
        device_ = &device;
        if (Status made = create_pipeline(); !made) {
            destroy();
            return made;
        }
        timer_.create(device, "shadow block timestamps", 2, device.frames_in_flight() - 1U);
    }
    destroy_target();
    if (Status made = create_target(across, down); !made) {
        destroy();
        return made;
    }
    return ok();
}

u64 ShadowBlocks::bytes() const noexcept {
    return u64{width_} * height_ * sizeof(f32);
}

ResourceId ShadowBlocks::import_into(RenderGraph& graph) noexcept {
    idle_ = true;
    TextureRequest request;
    request.name = "shadow blocks";
    request.format = rhi::Format::R32Sfloat;
    request.width = width_;
    request.height = height_;
    target_ = graph.import_texture(
        request, texture_, written_ ? rhi::ImageUse::SampledRead : rhi::ImageUse::Undefined);
    return target_;
}

void ShadowBlocks::declare(RenderGraph& graph, ResourceId atlas,
                           Span<const rhi::Rect2D> tiles) noexcept {
    if (atlas == kInvalidResource || tiles.empty()) {
        return;
    }
    idle_ = false;
    tiles_ = tiles;
    atlas_ = atlas;
    graph.add_pass("shadow blocks", rhi::QueueKind::Graphics)
        .read(atlas_, rhi::Access::FragmentSampledRead)
        .use(target_, rhi::Access::ColorAttachmentReadWrite)
        .record(&record, this);
}

void ShadowBlocks::record(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<ShadowBlocks*>(user);
    if (self.timer_.created()) {
        self.timer_.advance();
        self.timer_.reset(*context.commands);
        self.timer_.stamp(*context.commands, 0);
    }
    self.draw(context);
    if (self.timer_.created()) {
        self.timer_.stamp(*context.commands, 1);
        self.timer_.complete();
    }
}

void ShadowBlocks::draw(const PassContext& context) noexcept {
    Expected<rhi::DescriptorSetHandle, Error> set = device_->allocate_descriptor_set(set_, true);
    if (!set) {
        return;
    }
    rhi::DescriptorWrite writes[2];
    writes[0].binding = 0;
    writes[0].kind = rhi::DescriptorKind::SampledTexture;
    writes[0].texture_view = context.executor->view(atlas_);
    writes[1].binding = 1;
    writes[1].kind = rhi::DescriptorKind::Sampler;
    writes[1].sampler = sampler_;
    if (!device_->update_descriptor_set(*set, writes)) {
        return;
    }
    rhi::RenderAttachment color;
    color.view = context.executor->view(target_);
    color.load = written_ ? rhi::LoadOp::Load : rhi::LoadOp::Clear;
    color.store = rhi::StoreOp::Store;
    // Reversed Z: nothing in the way is the far plane, zero.
    for (f32& channel : color.clear.color) {
        channel = 0.0F;
    }
    rhi::RenderingInfo info;
    info.render_area = rhi::Rect2D{0, 0, width_, height_};
    info.color_attachments = {&color, 1};
    rhi::CommandBuffer& commands = *context.commands;
    commands.begin_rendering(info);
    commands.set_viewport(
        rhi::Viewport{0.0F, 0.0F, static_cast<f32>(width_), static_cast<f32>(height_), 0.0F, 1.0F});
    commands.bind_graphics_pipeline(pipeline_);
    commands.bind_descriptor_sets(layout_, 0, {&*set, 1});
    for (const rhi::Rect2D& tile : tiles_) {
        commands.set_scissor(blocks_of(tile));
        commands.draw(3, 1, 0, 0);
    }
    commands.end_rendering();
    written_ = true;
}

f64 ShadowBlocks::device_ms() const noexcept {
    u64 stamps[2] = {};
    const bool timed = !idle_ && timer_.read(Span<u64>(stamps)) && stamps[1] >= stamps[0];
    return timed ? static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6 : 0.0;
}

}  // namespace cy::rendering::pipeline
