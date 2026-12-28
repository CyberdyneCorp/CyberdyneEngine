// SPDX-License-Identifier: MIT
#pragma once
// When a frame may build on the ones before it.

#include <cy/core/base/assert.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/hash.h>

namespace cy::sample::editor_window {

/// Where a frame is looked at from.
struct FrameView {
    /// Which camera it is. Another one is a cut.
    u64 camera = 0;
    Vec3 position;
    /// A unit vector.
    Vec3 forward;
};

/// Temporal anti-aliasing moves the camera a fraction of a pixel each frame and averages the
/// frames. A frame that drops its history shows that movement, so one dropped every frame shakes
/// the whole picture; one kept across a cut shows the old picture through the new.
///
/// Each frame: `begin`, `sign` everything it shades with, `settle` once, and `drawn` when it
/// worked. The signature is compared only in `settle`, when it is complete.
class FrameHistory {
public:
    /// A camera that turned by more than half a degree since the last frame. The picture then moves
    /// by some 7 of 720 rows, which hides the jitter, and what comes out from behind a near object
    /// has that object's colour for a history: a ghost of the player on the grass behind it, where
    /// the grass is uneven enough for the resolve to let it through.
    static constexpr f32 kLeastTurnCosine = 0.99996192F;
    /// One that went further than this shows another picture. The temporal framework itself cuts on
    /// a change of projection.
    static constexpr f32 kFarthestStep = 4.0F;

    void begin() noexcept {
        signature_ = 0;
        settled_ = false;
    }
    /// What the frame shades with, apart from where things are and what time it is: those move the
    /// picture, which the motion vectors follow.
    void sign(const void* data, usize size) noexcept {
        CY_ASSERT_MSG(!settled_, "signed after the frame's history was settled");
        signature_ = hash_combine(signature_, hash_bytes(data, size));
    }
    /// Something changed that no signed value says. Holds until a frame is drawn.
    void cut() noexcept { cut_ = true; }
    /// Whether nothing has asked for a cut yet. `settle` may still find one.
    [[nodiscard]] bool kept_so_far() const noexcept { return has_previous_ && !cut_; }

    /// Whether this frame drops its history.
    [[nodiscard]] bool settle(const FrameView& view) noexcept {
        settled_ = true;
        view_ = view;
        return !kept_so_far() || signature_ != previous_signature_ || jumped();
    }
    /// Whether the settled frame is of another place or world altogether. What is kept of places in
    /// the world, as the fog's froxels are, goes only then: it is found again however fast the
    /// camera turns, and the fog looks for changes of the light itself.
    [[nodiscard]] bool cuts_world() const noexcept {
        CY_ASSERT_MSG(settled_, "asked before the frame's history was settled");
        return !kept_so_far() || elsewhere();
    }
    void drawn() noexcept {
        previous_signature_ = signature_;
        previous_view_ = view_;
        has_previous_ = true;
        cut_ = false;
    }

private:
    [[nodiscard]] bool elsewhere() const noexcept {
        return view_.camera != previous_view_.camera ||
               length(view_.position - previous_view_.position) > kFarthestStep;
    }
    [[nodiscard]] bool jumped() const noexcept {
        return elsewhere() || dot(view_.forward, previous_view_.forward) < kLeastTurnCosine;
    }

    u64 signature_ = 0;
    u64 previous_signature_ = 0;
    FrameView view_;
    FrameView previous_view_;
    bool has_previous_ = false;
    bool cut_ = false;
    bool settled_ = false;
};

}  // namespace cy::sample::editor_window
