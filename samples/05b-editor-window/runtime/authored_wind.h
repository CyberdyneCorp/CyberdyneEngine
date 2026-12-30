// SPDX-License-Identifier: MIT
#pragma once
// The wind of an authored world, one for everything that it moves: painted plants, grass and mist.

#include <cy/core/math/vec.h>

namespace cy::sample::editor_window {

/// Metres a second. The wind of the third-person sample's hillside, at rest between gusts.
inline constexpr Vec3 kWorldWind{2.6F, 0.0F, 1.5F};

}  // namespace cy::sample::editor_window
