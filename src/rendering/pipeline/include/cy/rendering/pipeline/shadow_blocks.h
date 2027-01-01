// SPDX-License-Identifier: MIT
#pragma once
// What stands nearest the light in each sixteen by sixteen texels of a shadow atlas, as a texture
// of its own. `cy/shadow_blocks.slang` draws it.
//
// WHAT IT IS FOR. A soft edge is as wide as what throws it is far away (`soft_shadows.h`), so a
// place has to ask first what is in the way at all. Of the atlas that is a question of many texels,
// asked for nothing over most of a picture; of this it is one of nine or so, and nothing is missed
// however thin it is.
//
// Only a frame with a light that has a size has one.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/rendering/graph/frame_timestamps.h>
#include <cy/rendering/graph/graph.h>

namespace cy::rendering::pipeline {

/// `kCyShadowBlock`, texels.
inline constexpr u32 kShadowBlock = 16;

class ShadowBlocks {
public:
    ShadowBlocks() = default;
    ~ShadowBlocks();
    ShadowBlocks(const ShadowBlocks&) = delete;
    ShadowBlocks& operator=(const ShadowBlocks&) = delete;
    ShadowBlocks(ShadowBlocks&&) = delete;
    ShadowBlocks& operator=(ShadowBlocks&&) = delete;

    void destroy() noexcept;
    /// What it holds is not to be kept, because its atlas's was not or a frame failed.
    void forget() noexcept { written_ = false; }
    /// Be the blocks of an atlas of this size. With no frame in flight, before the view is bound.
    [[nodiscard]] Status make_room(rhi::Device& device, u32 width, u32 height) noexcept;
    [[nodiscard]] bool created() const noexcept { return !view_.is_null(); }
    [[nodiscard]] rhi::TextureViewHandle view() const noexcept { return view_; }
    [[nodiscard]] u64 bytes() const noexcept;

    /// This frame's name for the blocks. Once a frame, before `declare`.
    [[nodiscard]] ResourceId import_into(RenderGraph& graph) noexcept;
    /// Declare the pass that looks at `tiles` of `atlas` again. The rest is kept. After the pass
    /// that draws the atlas; `tiles` lives until the graph has run.
    void declare(RenderGraph& graph, ResourceId atlas, Span<const rhi::Rect2D> tiles) noexcept;
    /// Device time of the newest frame known to have ended, milliseconds.
    [[nodiscard]] f64 device_ms() const noexcept;

private:
    [[nodiscard]] Status create_pipeline() noexcept;
    [[nodiscard]] Status create_target(u32 width, u32 height) noexcept;
    void destroy_target() noexcept;
    static void record(const PassContext& context, void* user) noexcept;
    void draw(const PassContext& context) noexcept;

    rhi::Device* device_ = nullptr;
    rhi::TextureHandle texture_;
    rhi::TextureViewHandle view_;
    rhi::ShaderModuleHandle modules_[2];
    rhi::SamplerHandle sampler_;
    rhi::DescriptorSetLayoutHandle set_;
    rhi::PipelineLayoutHandle layout_;
    rhi::GraphicsPipelineHandle pipeline_;
    FrameTimestamps timer_;
    Span<const rhi::Rect2D> tiles_;
    ResourceId atlas_ = kInvalidResource;
    ResourceId target_ = kInvalidResource;
    u32 width_ = 0;
    u32 height_ = 0;
    bool written_ = false;
    bool idle_ = true;
};

}  // namespace cy::rendering::pipeline
