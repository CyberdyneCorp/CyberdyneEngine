// SPDX-License-Identifier: MIT
// See water_passes.h.

#include "water_passes.h"

namespace cy::sample::editor_window {
namespace {

constexpr usize kMostBindings = 8;

[[nodiscard]] Expected<rhi::ShaderModuleHandle, Error> module(rhi::Device& device,
                                                              const WaterCode& code) noexcept {
    rhi::ShaderModuleDescription desc;
    desc.name = code.name;
    desc.stage = code.stage;
    if (device.capabilities().native_shader_format() == rhi::ShaderFormat::Msl) {
        desc.native_format = rhi::ShaderFormat::Msl;
        desc.native = code.metal;
        desc.entry_point = code.name;
    } else {
        desc.spirv = code.spirv;
        desc.entry_point = "main";
    }
    return device.create_shader_module(desc);
}

}  // namespace

Status make_water_pipeline(rhi::Device& device, rhi::GraphicsPipelineDescription& desc,
                           const WaterCode& vertex, const WaterCode& fragment,
                           rhi::GraphicsPipelineHandle& result) noexcept {
    const auto first = module(device, vertex);
    if (!first) {
        return make_unexpected(first.error());
    }
    const auto second = module(device, fragment);
    if (!second) {
        device.destroy_shader_module(*first);
        return make_unexpected(second.error());
    }
    desc.vertex_shader = *first;
    desc.fragment_shader = *second;
    const auto made = device.create_graphics_pipeline(desc);
    device.destroy_shader_module(*second);
    device.destroy_shader_module(*first);
    if (!made) {
        return make_unexpected(made.error());
    }
    result = *made;
    return ok();
}

Status make_water_layout(rhi::Device& device, const char* name,
                         Span<const rhi::DescriptorKind> kinds,
                         rhi::DescriptorSetLayoutHandle& result) noexcept {
    rhi::DescriptorBinding bindings[kMostBindings]{};
    if (kinds.size() > kMostBindings) {
        return fail(ErrorCode::InvalidArgument, "too many bindings for a water's pass");
    }
    for (u32 index = 0; index < kinds.size(); ++index) {
        bindings[index].binding = index;
        bindings[index].kind = kinds[index];
        bindings[index].count = 1;
        bindings[index].stages = rhi::ShaderStage::Fragment;
    }
    rhi::DescriptorSetLayoutDescription desc;
    desc.name = name;
    desc.bindings = {bindings, kinds.size()};
    const auto made = device.create_descriptor_set_layout(desc);
    if (!made) {
        return make_unexpected(made.error());
    }
    result = *made;
    return ok();
}

rhi::DescriptorWrite read_texture(u32 binding, rhi::TextureViewHandle view) noexcept {
    rhi::DescriptorWrite write;
    write.binding = binding;
    write.kind = rhi::DescriptorKind::SampledTexture;
    write.texture_view = view;
    write.use = rhi::ImageUse::SampledRead;
    return write;
}

rhi::DescriptorWrite read_buffer(u32 binding, rhi::BufferHandle buffer) noexcept {
    rhi::DescriptorWrite write;
    write.binding = binding;
    write.kind = rhi::DescriptorKind::StorageBuffer;
    write.buffer = buffer;
    return write;
}

}  // namespace cy::sample::editor_window
