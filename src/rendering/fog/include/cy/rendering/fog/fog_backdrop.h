// SPDX-License-Identifier: MIT
#pragma once
// The fog in front of what no surface covers, drawn over the sky once it is there.
//
// The forward pass sees each surface through `FogPass`'s volume. The sky, the clouds and a cleared
// picture have no surface to do it, so they would stand clear behind a fogged hill. This draws the
// volume's far plane over exactly those pixels, whoever drew them.
//
//     backdrop.create(device, color_format, depth_format);
//     // in the frame's sky stage, after the sky, with the volume a declared fragment read:
//     backdrop.record(commands, {color, depth, volume, width, height});

#include <cy/backends/rhi/command_buffer.h>
#include <cy/backends/rhi/device.h>
#include <cy/backends/rhi/handles.h>
#include <cy/backends/rhi/types.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>

namespace cy::rendering::fog {

/// One frame's picture, its depth, and `FogPass::target_view()`.
struct FogBackdropFrame {
    rhi::TextureViewHandle color;
    rhi::TextureViewHandle depth;
    rhi::TextureViewHandle volume;
    u32 width = 0;
    u32 height = 0;
};

class FogBackdrop {
public:
    FogBackdrop() = default;
    ~FogBackdrop();

    FogBackdrop(const FogBackdrop&) = delete;
    FogBackdrop& operator=(const FogBackdrop&) = delete;
    FogBackdrop(FogBackdrop&&) = delete;
    FogBackdrop& operator=(FogBackdrop&&) = delete;

    [[nodiscard]] Status create(rhi::Device& device, rhi::Format color, rhi::Format depth) noexcept;
    void destroy() noexcept;

    /// Outside a rendering scope: it opens its own over the picture and the depth, and keeps both.
    [[nodiscard]] Status record(rhi::CommandBuffer& commands,
                                const FogBackdropFrame& frame) const noexcept;

private:
    [[nodiscard]] Status create_shaders() noexcept;
    [[nodiscard]] Status create_layout() noexcept;
    [[nodiscard]] Status create_pipeline(rhi::Format color, rhi::Format depth) noexcept;

    rhi::Device* device_ = nullptr;
    rhi::ShaderModuleHandle vertex_;
    rhi::ShaderModuleHandle fragment_;
    rhi::DescriptorSetLayoutHandle set_layout_;
    rhi::PipelineLayoutHandle layout_;
    rhi::GraphicsPipelineHandle pipeline_;
};

}  // namespace cy::rendering::fog
