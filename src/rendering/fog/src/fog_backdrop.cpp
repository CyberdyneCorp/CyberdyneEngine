// SPDX-License-Identifier: MIT
#include <cy/rendering/fog/fog_backdrop.h>

#include <cy/backends/rhi/validation.h>

#include "fog_msl.h"
#include "fog_spirv.h"

namespace cy::rendering::fog {
namespace {

template <usize kWords, usize kCharacters>
[[nodiscard]] Expected<rhi::ShaderModuleHandle, Error> module(
    rhi::Device& device, rhi::ShaderStage stage, const char* entry, const u32 (&spirv)[kWords],
    const char (&msl)[kCharacters]) noexcept {
    rhi::ShaderModuleBundle bundle;
    bundle.spirv = {spirv, kWords};
    bundle.msl = {reinterpret_cast<const u8*>(msl), kCharacters - 1};
    bundle.msl_entry_point = entry;
    bundle.spirv_entry_point = "main";
    rhi::ValidationMessage message;
    auto chosen = rhi::select_shader_module(bundle, device.capabilities().native_shader_format(),
                                            entry, stage, message);
    if (!chosen.has_value()) {
        return make_unexpected(chosen.error());
    }
    return device.create_shader_module(*chosen);
}

}  // namespace

FogBackdrop::~FogBackdrop() {
    destroy();
}

Status FogBackdrop::create(rhi::Device& device, rhi::Format color, rhi::Format depth) noexcept {
    if (device_ != nullptr) {
        return fail(ErrorCode::InvalidArgument, "the fog's backdrop is already created");
    }
    device_ = &device;
    Status made = create_shaders();
    if (made) {
        made = create_layout();
    }
    if (made) {
        made = create_pipeline(color, depth);
    }
    if (!made) {
        destroy();
    }
    return made;
}

Status FogBackdrop::create_shaders() noexcept {
    auto vertex = module(*device_, rhi::ShaderStage::Vertex, "cyFogBackdropVertex",
                         kFogBackdropVertexSpirv, kFogBackdropVertexMsl);
    if (!vertex.has_value()) {
        return make_unexpected(vertex.error());
    }
    vertex_ = *vertex;
    auto fragment = module(*device_, rhi::ShaderStage::Fragment, "cyFogBackdropFragment",
                           kFogBackdropFragmentSpirv, kFogBackdropFragmentMsl);
    if (!fragment.has_value()) {
        return make_unexpected(fragment.error());
    }
    fragment_ = *fragment;
    return ok();
}

Status FogBackdrop::create_layout() noexcept {
    rhi::DescriptorBinding binding;
    binding.binding = 0;
    binding.kind = rhi::DescriptorKind::SampledTexture;
    binding.count = 1;
    binding.stages = rhi::ShaderStage::Fragment;
    rhi::DescriptorSetLayoutDescription set;
    set.name = "fog backdrop";
    set.bindings = Span<const rhi::DescriptorBinding>(&binding, 1);
    auto set_layout = device_->create_descriptor_set_layout(set);
    if (!set_layout.has_value()) {
        return make_unexpected(set_layout.error());
    }
    set_layout_ = *set_layout;
    rhi::PipelineLayoutDescription description;
    description.name = "fog backdrop";
    description.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(&set_layout_, 1);
    auto layout = device_->create_pipeline_layout(description);
    if (!layout.has_value()) {
        return make_unexpected(layout.error());
    }
    layout_ = *layout;
    return ok();
}

Status FogBackdrop::create_pipeline(rhi::Format color, rhi::Format depth) noexcept {
    // What the fog adds, over the picture times what it lets through. The picture's alpha stays.
    rhi::ColorAttachmentState blended;
    blended.format = color;
    blended.blend_enable = true;
    blended.source_color = rhi::BlendFactor::One;
    blended.destination_color = rhi::BlendFactor::SourceAlpha;
    blended.source_alpha = rhi::BlendFactor::Zero;
    blended.destination_alpha = rhi::BlendFactor::One;
    rhi::GraphicsPipelineDescription description;
    description.name = "fog backdrop";
    description.layout = layout_;
    description.vertex_shader = vertex_;
    description.fragment_shader = fragment_;
    description.color_attachments = Span<const rhi::ColorAttachmentState>(&blended, 1);
    description.rasterisation.cull_mode = rhi::CullMode::None;
    description.depth_stencil.format = depth;
    description.depth_stencil.depth_test_enable = true;
    description.depth_stencil.depth_write_enable = false;
    description.depth_stencil.depth_compare = rhi::CompareOp::Equal;
    auto pipeline = device_->create_graphics_pipeline(description);
    if (!pipeline.has_value()) {
        return make_unexpected(pipeline.error());
    }
    pipeline_ = *pipeline;
    return ok();
}

void FogBackdrop::destroy() noexcept {
    if (device_ == nullptr) {
        return;
    }
    if (!pipeline_.is_null()) {
        device_->destroy_graphics_pipeline(pipeline_);
    }
    if (!layout_.is_null()) {
        device_->destroy_pipeline_layout(layout_);
    }
    if (!set_layout_.is_null()) {
        device_->destroy_descriptor_set_layout(set_layout_);
    }
    for (const rhi::ShaderModuleHandle shader : {vertex_, fragment_}) {
        if (!shader.is_null()) {
            device_->destroy_shader_module(shader);
        }
    }
    pipeline_ = {};
    layout_ = {};
    set_layout_ = {};
    vertex_ = {};
    fragment_ = {};
    device_ = nullptr;
}

Status FogBackdrop::record(rhi::CommandBuffer& commands,
                           const FogBackdropFrame& frame) const noexcept {
    if (device_ == nullptr) {
        return fail(ErrorCode::Unavailable, "the fog's backdrop was not created");
    }
    Expected<rhi::DescriptorSetHandle, Error> set =
        device_->allocate_descriptor_set(set_layout_, true);
    if (!set.has_value()) {
        return make_unexpected(set.error());
    }
    rhi::DescriptorWrite volume;
    volume.binding = 0;
    volume.kind = rhi::DescriptorKind::SampledTexture;
    volume.texture_view = frame.volume;
    volume.use = rhi::ImageUse::SampledRead;
    if (Status written =
            device_->update_descriptor_set(*set, Span<const rhi::DescriptorWrite>(&volume, 1));
        !written) {
        return written;
    }
    rhi::RenderAttachment color;
    color.view = frame.color;
    color.load = rhi::LoadOp::Load;
    color.store = rhi::StoreOp::Store;
    rhi::RenderingInfo scope;
    scope.render_area = {0, 0, frame.width, frame.height};
    scope.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);
    scope.depth_attachment.view = frame.depth;
    scope.depth_attachment.load = rhi::LoadOp::Load;
    scope.depth_attachment.store = rhi::StoreOp::Store;
    commands.begin_rendering(scope);
    commands.set_viewport(
        {0.0F, 0.0F, static_cast<f32>(frame.width), static_cast<f32>(frame.height), 0.0F, 1.0F});
    commands.set_scissor(scope.render_area);
    commands.bind_graphics_pipeline(pipeline_);
    commands.bind_descriptor_sets(layout_, 0, Span<const rhi::DescriptorSetHandle>(&*set, 1));
    commands.draw(3, 1, 0, 0);
    commands.end_rendering();
    return ok();
}

}  // namespace cy::rendering::fog
