// SPDX-License-Identifier: MIT
// The texture of `lamp_shadows.h`, and the pass that draws the planned tiles into it.
//
// THE TEXTURE OUTLIVES THE FRAME, so its attachment is loaded and a tile is emptied by drawing the
// far plane over it: a clear is of a whole attachment on one of the backends, whatever area the
// pass names.
#include <cy/rendering/pipeline/lamp_shadows.h>

#include <cy/core/math/scalar.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/pipeline/frame_recorder.h>

#include "frame_msl.h"
#include "frame_spirv.h"
#include "shadow_module.h"

#include <algorithm>

namespace cy::rendering::pipeline {
namespace {

[[nodiscard]] rhi::Rect2D bounds_of(Span<const rhi::Rect2D> tiles) noexcept {
    i32 left = tiles[0].x;
    i32 top = tiles[0].y;
    i32 right = left;
    i32 bottom = top;
    for (const rhi::Rect2D& tile : tiles) {
        left = std::min(left, tile.x);
        top = std::min(top, tile.y);
        right = std::max(right, tile.x + static_cast<i32>(tile.width));
        bottom = std::max(bottom, tile.y + static_cast<i32>(tile.height));
    }
    return {left, top, static_cast<u32>(right - left), static_cast<u32>(bottom - top)};
}

}  // namespace

LampShadowAtlas::~LampShadowAtlas() {
    destroy();
}

void LampShadowAtlas::destroy_targets() noexcept {
    if (!view_.is_null()) {
        device_->destroy_texture_view(view_);
    }
    if (!depth_.is_null()) {
        device_->destroy_texture(depth_);
    }
    view_ = {};
    depth_ = {};
    height_ = 0;
    written_ = false;
}

void LampShadowAtlas::destroy() noexcept {
    if (device_ == nullptr) {
        return;
    }
    destroy_targets();
    timer_.destroy();
    if (!clear_.is_null()) {
        device_->destroy_graphics_pipeline(clear_);
    }
    if (!clear_layout_.is_null()) {
        device_->destroy_pipeline_layout(clear_layout_);
    }
    if (!clear_vertex_.is_null()) {
        device_->destroy_shader_module(clear_vertex_);
    }
    clear_vertex_ = {};
    clear_ = {};
    clear_layout_ = {};
    device_ = nullptr;
}

Status LampShadowAtlas::create_clear() noexcept {
    Expected<rhi::ShaderModuleHandle, Error> vertex = make_shadow_module(
        *device_, rhi::ShaderStage::Vertex, "fullscreenVertex",
        shader_words(kFrameResolveVertexSpirv), shader_text(kFrameResolveVertexMsl));
    if (!vertex) {
        return make_unexpected(vertex.error());
    }
    clear_vertex_ = *vertex;
    rhi::PipelineLayoutDescription layout;
    layout.name = "shadow tile clear";
    Expected<rhi::PipelineLayoutHandle, Error> made_layout =
        device_->create_pipeline_layout(layout);
    if (!made_layout) {
        return make_unexpected(made_layout.error());
    }
    clear_layout_ = *made_layout;
    rhi::GraphicsPipelineDescription description;
    description.name = "shadow tile clear";
    description.layout = clear_layout_;
    description.vertex_shader = *vertex;
    description.rasterisation.cull_mode = rhi::CullMode::None;
    description.depth_stencil.format = rhi::Format::D32Sfloat;
    description.depth_stencil.depth_test_enable = true;
    description.depth_stencil.depth_write_enable = true;
    description.depth_stencil.depth_compare = rhi::CompareOp::Always;
    Expected<rhi::GraphicsPipelineHandle, Error> pipeline =
        device_->create_graphics_pipeline(description);
    if (!pipeline) {
        return make_unexpected(pipeline.error());
    }
    clear_ = *pipeline;
    return ok();
}

Status LampShadowAtlas::create_targets(u32 height) noexcept {
    rhi::TextureDescription texture;
    texture.name = "lamp shadow atlas";
    texture.format = rhi::Format::D32Sfloat;
    texture.extent = rhi::Extent3D{kLampAtlasWidth, height, 1};
    texture.usage = rhi::TextureUsage::DepthStencilAttachment | rhi::TextureUsage::Sampled |
                    rhi::TextureUsage::TransferSource;
    Expected<rhi::TextureHandle, Error> depth = device_->create_texture(texture);
    if (!depth) {
        return make_unexpected(depth.error());
    }
    depth_ = *depth;
    rhi::TextureViewDescription sampled;
    sampled.name = "lamp shadow atlas sampled";
    sampled.texture = depth_;
    Expected<rhi::TextureViewHandle, Error> view = device_->create_texture_view(sampled);
    if (!view) {
        return make_unexpected(view.error());
    }
    view_ = *view;
    height_ = height;
    return ok();
}

Expected<bool, Error> LampShadowAtlas::make_room(rhi::Device& device, u32 cells) noexcept {
    const u32 height = lamp_atlas_height(cells);
    if (created() && height == height_) {
        return false;
    }
    if (device_ == nullptr) {
        device_ = &device;
        if (Status made = create_clear(); !made) {
            destroy();
            return make_unexpected(made.error());
        }
        timer_.create(device, "lamp shadow timestamps", 2, device.frames_in_flight() - 1U);
    }
    destroy_targets();
    if (Status made = create_targets(height); !made) {
        destroy();
        return make_unexpected(made.error());
    }
    return true;
}

u64 LampShadowAtlas::bytes() const noexcept {
    return u64{kLampAtlasWidth} * height_ * sizeof(f32);
}

ResourceId LampShadowAtlas::declare(RenderGraph& graph, FrameRecorder& recorder,
                                    const LampShadowMaps& maps,
                                    Span<const ResourceId> vertex_reads) noexcept {
    idle_ = true;
    if (!created() || !maps.holds_anything()) {
        return kInvalidResource;
    }
    TextureRequest request;
    request.name = "lamp shadow atlas";
    request.format = rhi::Format::D32Sfloat;
    request.width = kLampAtlasWidth;
    request.height = height_;
    request.extra_usage = rhi::TextureUsage::TransferSource;
    target_ = graph.import_texture(
        request, depth_, written_ ? rhi::ImageUse::SampledRead : rhi::ImageUse::Undefined);
    if (maps.tiles().empty()) {
        return target_;
    }
    idle_ = false;
    recorder_ = &recorder;
    maps_ = &maps;
    first_ = !written_;
    PassBuilder pass = graph.add_pass("lamp shadows", rhi::QueueKind::Graphics);
    for (const ResourceId vertices : vertex_reads) {
        pass.read(vertices, rhi::Access::VertexAttributeRead);
    }
    pass.write(target_, rhi::Access::DepthStencilAttachmentWrite).record(&record, this);
    return target_;
}

void LampShadowAtlas::record(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<LampShadowAtlas*>(user);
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
    self.written_ = true;
}

f64 LampShadowAtlas::device_ms() const noexcept {
    u64 stamps[2] = {};
    const bool timed = !idle_ && timer_.read(Span<u64>(stamps)) && stamps[1] >= stamps[0];
    return timed ? static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6 : 0.0;
}

void LampShadowAtlas::draw(const PassContext& context) const noexcept {
    const Span<const rhi::Rect2D> tiles = maps_->tiles();
    rhi::RenderAttachment depth;
    depth.view = context.executor->view(target_);
    depth.load = first_ ? rhi::LoadOp::Clear : rhi::LoadOp::Load;
    depth.store = rhi::StoreOp::Store;
    // Reversed Z: nothing in the way is the far plane, zero.
    depth.clear = rhi::reversed_z_depth_clear();
    rhi::RenderingInfo info;
    info.render_area = first_ ? rhi::Rect2D{0, 0, kLampAtlasWidth, height_} : bounds_of(tiles);
    info.depth_attachment = depth;
    rhi::CommandBuffer& commands = *context.commands;
    commands.begin_rendering(info);
    for (u32 index = 0; index < tiles.size(); ++index) {
        const rhi::Rect2D& tile = tiles[index];
        rhi::Viewport viewport{static_cast<f32>(tile.x),
                               static_cast<f32>(tile.y),
                               static_cast<f32>(tile.width),
                               static_cast<f32>(tile.height),
                               0.0F,
                               0.0F};
        commands.set_scissor(tile);
        if (!first_) {
            // Whatever depth the triangle has, this viewport makes it the far plane's.
            commands.set_viewport(viewport);
            commands.bind_graphics_pipeline(clear_);
            commands.draw(3, 1, 0, 0);
        }
        viewport.max_depth = 1.0F;
        commands.set_viewport(viewport);
        recorder_->draw_spot_shadow(context, index);
    }
    commands.end_rendering();
}

}  // namespace cy::rendering::pipeline
