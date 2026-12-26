// SPDX-License-Identifier: MIT
// The solid part of placed plants: each tree's declared trunk (`plant_look.h`) where the tree is
// drawn. Shared by the editor's Play mode, a packaged world and the third-person sample.

#pragma once

#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/foliage/painting.h>
#include <cy/game_backend/trunk_colliders.h>

#include <string>

namespace sample::plants {

/// The edge of the square of ground whose trunks are one body: a painted cluster's.
inline constexpr cy::f32 kTrunkCellMetres = 16.0F;

/// A plant as `plant_placement` takes it.
struct StandingPlant {
    /// An index into the plants' names.
    cy::u32 plant = 0;
    cy::Vec3 position;
    cy::f32 tilt_x = 0.0F;
    cy::f32 tilt_z = 0.0F;
    cy::f32 yaw = 0.0F;
    cy::f32 scale = 1.0F;
};

/// The trunks of `standing`, whose plants are named by `plants`. A plant that declares no trunk —
/// a bush, a fern, grass — has none. Equal arguments give an equal stand.
[[nodiscard]] cy::game_backend::TrunkStand trunks_of(cy::Span<const StandingPlant> standing,
                                                     cy::Span<const std::string> plants);

/// The trunks of painted foliage. `keys` has one for each of `painted.species()`.
[[nodiscard]] cy::game_backend::TrunkStand trunks_of(const cy::foliage::PaintedFoliage& painted,
                                                     cy::Span<const std::string> keys);

}  // namespace sample::plants
