// SPDX-License-Identifier: MIT
// The texture of `lamp_shadows.h`, and the pass that draws the planned tiles into it.
//
// THE TEXTURE OUTLIVES THE FRAME, so its attachment is loaded and a tile is emptied by drawing over
// it: a clear is of a whole attachment on one of the backends, whatever area the pass names. The
// depth beside it is of one pass and is cleared whole.
#include <cy/rendering/pipeline/lamp_shadows.h>

#include <cy/core/math/scalar.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/pipeline/frame_recorder.h>

#include "frame_msl.h"
#include "frame_spirv.h"

#include <algorithm>

namespace cy::rendering::pipeline {
namespace {

template <usize Words>
[[nodiscard]] Span<const u32> words(const u32 (&code)[Words]) noexcept {
    return {code, Words};
}

[[nodiscard]] Expected<rhi::ShaderModuleHandle, Error> make_module(rhi::Device& device,
                                                                   rhi::ShaderStage stage,
                                                                   const char* entry,
                                                                   Span<const u32> spirv,
                                                                   Span<const char> msl) noexcept {
    rhi::ShaderModuleDescription description;
    description.name = "shadow tile clear";
    description.stage = stage;
    if (device.capabilities().native_shader_format() == rhi::ShaderFormat::Msl) {
        description.entry_point = entry;
        description.native = {reinterpret_cast<const u8*>(msl.data()), msl.size()};
        description.native_format = rhi::ShaderFormat::Msl;
    } else {
        description.entry_point = "main";
        description.spirv = spirv;
    }
    return device.create_shader_module(description);
}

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
    if (!color_.is_null()) {
        device_->destroy_texture(color_);
    }
    if (!depth_.is_null()) {
        device_->destroy_texture(depth_);
    }
    view_ = {};
    color_ = {};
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
    for (rhi::ShaderModuleHandle& module : clear_modules_) {
        if (!module.is_null()) {
            device_->destroy_shader_module(module);
        }
        module = {};
    }
    clear_ = {};
    clear_layout_ = {};
    device_ = nullptr;
}

Status LampShadowAtlas::create_clear() noexcept {
    Expected<rhi::ShaderModuleHandle, Error> vertex = make_module(
        *device_, rhi::ShaderStage::Vertex, "fullscreenVertex", words(kFrameResolveVertexSpirv),
        {kFrameResolveVertexMsl, sizeof(kFrameResolveVertexMsl) - 1U});
    if (!vertex) {
        return make_unexpected(vertex.error());
    }
    clear_modules_[0] = *vertex;
    Expected<rhi::ShaderModuleHandle, Error> fragment = make_module(
        *device_, rhi::ShaderStage::Fragment, "shadowTileClear", words(kFrameShadowTileClearSpirv),
        {kFrameShadowTileClearMsl, sizeof(kFrameShadowTileClearMsl) - 1U});
    if (!fragment) {
        return make_unexpected(fragment.error());
    }
    clear_modules_[1] = *fragment;
    rhi::PipelineLayoutDescription layout;
    layout.name = "shadow tile clear";
    Expected<rhi::PipelineLayoutHandle, Error> made_layout =
        device_->create_pipeline_layout(layout);
    if (!made_layout) {
        return make_unexpected(made_layout.error());
    }
    clear_layout_ = *made_layout;
    rhi::ColorAttachmentState color;
    color.format = rhi::Format::R32Sfloat;
    rhi::GraphicsPipelineDescription description;
    description.name = "shadow tile clear";
    description.layout = clear_layout_;
    description.vertex_shader = *vertex;
    description.fragment_shader = *fragment;
    description.color_attachments = {&color, 1};
    description.rasterisation.cull_mode = rhi::CullMode::None;
    description.depth_stencil.format = rhi::Format::D32Sfloat;
    description.depth_stencil.depth_test_enable = false;
    description.depth_stencil.depth_write_enable = false;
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
    texture.format = rhi::Format::R32Sfloat;
    texture.extent = rhi::Extent3D{kLampAtlasWidth, height, 1};
    texture.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled |
                    rhi::TextureUsage::TransferSource;
    Expected<rhi::TextureHandle, Error> color = device_->create_texture(texture);
    if (!color) {
        return make_unexpected(color.error());
    }
    color_ = *color;
    texture.name = "lamp shadow atlas depth";
    texture.format = rhi::Format::D32Sfloat;
    texture.usage = rhi::TextureUsage::DepthStencilAttachment;
    Expected<rhi::TextureHandle, Error> depth = device_->create_texture(texture);
    if (!depth) {
        return make_unexpected(depth.error());
    }
    depth_ = *depth;
    rhi::TextureViewDescription sampled;
    sampled.name = "lamp shadow atlas sampled";
    sampled.texture = color_;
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
    return u64{kLampAtlasWidth} * height_ * 2U * sizeof(f32);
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
    request.format = rhi::Format::R32Sfloat;
    request.width = kLampAtlasWidth;
    request.height = height_;
    request.extra_usage = rhi::TextureUsage::TransferSource;
    color_target_ = graph.import_texture(
        request, color_, written_ ? rhi::ImageUse::SampledRead : rhi::ImageUse::Undefined);
    if (maps.tiles().empty()) {
        return color_target_;
    }
    idle_ = false;
    recorder_ = &recorder;
    maps_ = &maps;
    first_ = !written_;
    request.name = "lamp shadow atlas depth";
    request.format = rhi::Format::D32Sfloat;
    request.extra_usage = {};
    depth_target_ = graph.import_texture(request, depth_, rhi::ImageUse::Undefined);
    PassBuilder pass = graph.add_pass("lamp shadows", rhi::QueueKind::Graphics);
    for (const ResourceId vertices : vertex_reads) {
        pass.read(vertices, rhi::Access::VertexAttributeRead);
    }
    pass.use(color_target_, rhi::Access::ColorAttachmentReadWrite)
        .write(depth_target_, rhi::Access::DepthStencilAttachmentWrite)
        .record(&record, this);
    return color_target_;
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
    rhi::RenderAttachment color;
    color.view = context.executor->view(color_target_);
    color.load = first_ ? rhi::LoadOp::Clear : rhi::LoadOp::Load;
    color.store = rhi::StoreOp::Store;
    // Reversed Z: nothing in the way is the far plane, zero.
    for (f32& channel : color.clear.color) {
        channel = 0.0F;
    }
    rhi::RenderAttachment depth;
    depth.view = context.executor->view(depth_target_);
    depth.load = rhi::LoadOp::Clear;
    depth.store = rhi::StoreOp::DontCare;
    depth.clear = rhi::reversed_z_depth_clear();
    rhi::RenderingInfo info;
    info.render_area = first_ ? rhi::Rect2D{0, 0, kLampAtlasWidth, height_} : bounds_of(tiles);
    info.color_attachments = {&color, 1};
    info.depth_attachment = depth;
    rhi::CommandBuffer& commands = *context.commands;
    commands.begin_rendering(info);
    for (u32 index = 0; index < tiles.size(); ++index) {
        const rhi::Rect2D& tile = tiles[index];
        commands.set_viewport(rhi::Viewport{static_cast<f32>(tile.x), static_cast<f32>(tile.y),
                                            static_cast<f32>(tile.width),
                                            static_cast<f32>(tile.height), 0.0F, 1.0F});
        commands.set_scissor(tile);
        if (!first_) {
            commands.bind_graphics_pipeline(clear_);
            commands.draw(3, 1, 0, 0);
        }
        recorder_->draw_spot_shadow(context, index);
    }
    commands.end_rendering();
}

}  // namespace cy::rendering::pipeline
