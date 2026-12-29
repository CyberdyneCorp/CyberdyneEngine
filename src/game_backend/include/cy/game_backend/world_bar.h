// SPDX-License-Identifier: MIT
#pragma once
// A health bar, from the battle that says where it is to the interface that draws it.

#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>

namespace cy::game_backend {

/// A health bar over somebody in the world, in the window's pixels.
struct WorldBar {
    Vec2 middle;
    Vec2 size;
    /// The part of it that is full, from the left.
    f32 left = 0.0F;
    /// 0xRRGGBB.
    u32 colour = 0;
};

}  // namespace cy::game_backend
