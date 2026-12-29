// SPDX-License-Identifier: MIT
#pragma once
// Something drawn over an authored world's picture by the frame that draws the world: a game's
// selection outlines (selection_overlay.h), its interface (viewport_interface.h).

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/vec.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/frame_recorder.h>

namespace cy::sample::editor_window {

/// What `AuthoredFrame` draws with.
struct OverlayTarget {
    rhi::Device* device = nullptr;
    const rendering::pipeline::FramePipelines* pipelines = nullptr;
    rhi::Format format = rhi::Format::Undefined;
    u32 width = 0;
    u32 height = 0;
};

/// What a frame is seen from.
struct OverlayView {
    /// Without the temporal jitter.
    Mat4 projection;
    /// The view's rotation alone: what a frame draws is relative to its eye.
    Mat4 relative_view;
    Vec3 eye;
    /// Of the world's clock.
    f32 seconds = 0.0F;
};

class FrameOverlay {
public:
    virtual ~FrameOverlay() = default;

    /// Once, before the first frame.
    [[nodiscard]] virtual Status create(const OverlayTarget& target) noexcept = 0;
    /// Each frame, before `declare`.
    [[nodiscard]] virtual Status look(const OverlayView& /*view*/) noexcept { return ok(); }
    /// Each frame, inside it: put its stage in `sinks`. `skinned` is what a pass that draws the
    /// world's meshes again waits for.
    [[nodiscard]] virtual Status declare(const rendering::pipeline::FrameRecorder& recorder,
                                         Span<const rendering::ResourceId> skinned,
                                         rendering::assembly::FrameSinks& sinks) noexcept = 0;
};

}  // namespace cy::sample::editor_window
