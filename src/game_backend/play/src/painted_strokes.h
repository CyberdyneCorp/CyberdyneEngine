// SPDX-License-Identifier: MIT
#pragma once
// Whether an authored world has plants painted on its terrain.

#include <cy/scene/serialization/worldfile.h>

namespace cy::game_backend {

/// True when a live, enabled stroke of the world paints plants. The world holds the strokes and not
/// what grows from them, so this says that there is something to grow.
[[nodiscard]] bool paints_plants(const scene::serialization::World& world) noexcept;

}  // namespace cy::game_backend
