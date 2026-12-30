// SPDX-License-Identifier: MIT
#pragma once
// The two shader stages of a pass that draws over a part of a shadow atlas. Private to the layer.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>

namespace cy::rendering::pipeline {

template <usize Words>
[[nodiscard]] Span<const u32> shader_words(const u32 (&code)[Words]) noexcept {
    return {code, Words};
}

/// The text of an embedded Metal module, without the zero that ends it.
template <usize Length>
[[nodiscard]] Span<const char> shader_text(const char (&code)[Length]) noexcept {
    return {code, Length - 1U};
}

[[nodiscard]] inline Expected<rhi::ShaderModuleHandle, Error> make_shadow_module(
    rhi::Device& device, rhi::ShaderStage stage, const char* entry, Span<const u32> spirv,
    Span<const char> msl) noexcept {
    rhi::ShaderModuleDescription description;
    description.name = entry;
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

}  // namespace cy::rendering::pipeline
