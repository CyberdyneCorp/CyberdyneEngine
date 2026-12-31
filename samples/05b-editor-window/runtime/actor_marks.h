// SPDX-License-Identifier: MIT
#pragma once
// The marks the editor's view draws for objects without a surface to click: a lamp, a camera, a
// sound, a decal. A click near one takes its object.

#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/servers/render/model.h>

#include "pick_wire.h"

namespace cy::sample::editor_window {

/// The object without one.
inline constexpr u64 kNoMark = ~u64{0};

struct ActorMark {
    u64 identity = 0;
    Vec3 position;
};

/// The frame that was clicked: its view, where its camera was, and its picture's own size, however
/// small the scene in it was drawn.
struct MarkedFrame {
    const render::View* view = nullptr;
    Vec3 eye;
    u32 width = 0;
    u32 height = 0;
};

/// Where the mark of a place is on the picture, or false where it is not on it.
[[nodiscard]] bool mark_pixel(const MarkedFrame& frame, Vec3 position, Vec2& pixel) noexcept;

/// The object of the first mark under a click, which is in the picture's pixels, or `kNoMark`.
[[nodiscard]] u64 picked_mark(const MarkedFrame& frame, const PickRequest& pick,
                              Span<const ActorMark> marks) noexcept;

}  // namespace cy::sample::editor_window
