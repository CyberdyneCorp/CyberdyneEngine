// SPDX-License-Identifier: MIT
#pragma once
// The outlines of what a game's behaviours marked (`World.highlight`), drawn by the engine's
// `OutlinePass` over the world's picture. Marks are keyed by node identity, as the draws are:
// `AuthoredPlay::gather_marks` writes them.

#include <cy/rendering/selection/highlight.h>
#include <cy/rendering/selection/outline_pass.h>

#include "frame_overlay.h"

namespace cy::sample::editor_window {

class SelectionOverlay final : public FrameOverlay {
public:
    explicit SelectionOverlay(Allocator& allocator) noexcept : marks_(allocator) {}

    /// This frame's marks, for the caller to fill.
    [[nodiscard]] rendering::selection::HighlightSet& marks() noexcept { return marks_; }
    /// What the last frame drew.
    [[nodiscard]] const rendering::selection::OutlineReport& report() const noexcept {
        return pass_.report();
    }

    [[nodiscard]] Status create(const OverlayTarget& target) noexcept override;
    [[nodiscard]] Status declare(const rendering::pipeline::FrameRecorder& recorder,
                                 Span<const rendering::ResourceId> skinned,
                                 rendering::assembly::FrameSinks& sinks) noexcept override;

private:
    rendering::selection::HighlightSet marks_;
    rendering::selection::OutlinePass pass_;
    bool ready_ = false;
};

}  // namespace cy::sample::editor_window
