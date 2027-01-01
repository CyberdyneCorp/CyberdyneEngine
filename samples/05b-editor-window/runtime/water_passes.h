// SPDX-License-Identifier: MIT
#pragma once
// What the passes of an authored world's waters are made of: a shader in either form, a pipeline of
// two of them, and a descriptor layout.

#include <cy/backends/rhi/device.h>
#include <cy/backends/rhi/pipeline.h>

#include <iterator>

namespace cy::sample::editor_window {

struct WaterCode {
    const char* name;
    rhi::ShaderStage stage;
    Span<const u8> metal;
    Span<const u32> spirv;
};

template <class Metal, usize M>
[[nodiscard]] WaterCode water_code(const char* name, rhi::ShaderStage stage, const Metal& metal,
                                   const u32 (&spirv)[M]) noexcept {
    return WaterCode{name,
                     stage,
                     {reinterpret_cast<const u8*>(std::data(metal)), std::size(metal) - 1},
                     {spirv, M}};
}

/// `desc` with the two shaders, which are gone again when it is made or refused.
[[nodiscard]] Status make_water_pipeline(rhi::Device& device,
                                         rhi::GraphicsPipelineDescription& desc,
                                         const WaterCode& vertex, const WaterCode& fragment,
                                         rhi::GraphicsPipelineHandle& result) noexcept;

/// One of each of `kinds`, for a fragment shader.
[[nodiscard]] Status make_water_layout(rhi::Device& device, const char* name,
                                       Span<const rhi::DescriptorKind> kinds,
                                       rhi::DescriptorSetLayoutHandle& result) noexcept;

[[nodiscard]] rhi::DescriptorWrite read_texture(u32 binding, rhi::TextureViewHandle view) noexcept;
[[nodiscard]] rhi::DescriptorWrite read_buffer(u32 binding, rhi::BufferHandle buffer) noexcept;

}  // namespace cy::sample::editor_window
