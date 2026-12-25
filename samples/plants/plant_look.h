// SPDX-License-Identifier: MIT
// How the cooked plants are drawn: their materials' numbers, how each stands in the wind, and when
// each of its levels is on screen. One table, because the third-person sample and the editor's
// viewport draw the same trees.

#pragma once

#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/vec.h>
#include <cy/rendering/foliage_surface/foliage_surface.h>

#include <string_view>

namespace sample::plants {

struct PlantLook {
    std::string_view plant;
    cy::Vec3 leaf_colour;
    /// The light a leaf lets through, a channel at a time.
    cy::Vec3 transmission;
    cy::rendering::foliage::WindResponse wind;
};

inline constexpr PlantLook kPlantLooks[] = {
    {"fir", {1.7F, 1.7F, 1.7F}, {0.30F, 0.42F, 0.12F}, {0.035F, 0.35F, 4U}},
    {"broadleaf", {1.7F, 1.7F, 1.7F}, {0.55F, 0.70F, 0.20F}, {0.030F, 0.25F, 4U}},
    {"shrub", {1.7F, 1.7F, 1.7F}, {0.50F, 0.65F, 0.20F}, {0.020F, 0.20F, 4U}},
    {"fern", {1.7F, 1.7F, 1.7F}, {0.50F, 0.70F, 0.20F}, {0.012F, 0.10F, 4U}},
};
inline constexpr cy::f32 kLeafRoughness = 0.85F;
inline constexpr cy::f32 kWoodRoughness = 0.90F;
/// The width of a level's cross-fade as a share of its threshold: a metre or two of a walk.
inline constexpr cy::f32 kLevelFadeBand = 0.18F;

/// Null for a plant with no entry.
[[nodiscard]] const PlantLook* look_of(std::string_view plant) noexcept;

/// The share of the screen's height a plant's bounding sphere covers while `level` of `levels` is
/// drawn; the last is whatever is smaller.
[[nodiscard]] cy::f32 level_coverage(cy::usize level, cy::usize levels) noexcept;

/// Where a plant stands: turned by `yaw` about its trunk, then leaning about the x and z axes.
[[nodiscard]] cy::Mat4 plant_placement(cy::Vec3 position, cy::f32 tilt_x, cy::f32 tilt_z,
                                       cy::f32 yaw, cy::f32 scale) noexcept;

}  // namespace sample::plants
