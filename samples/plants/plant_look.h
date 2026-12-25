// SPDX-License-Identifier: MIT
// How the cooked plants are drawn and which of their wood is solid: their materials' numbers, how
// each stands in the wind, when each of its levels is on screen, and each tree's trunk. One table,
// because the third-person sample and the editor's viewport draw the same trees.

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

/// A point up a trunk's middle, and how thick the trunk is from there to the next.
struct TrunkPoint {
    cy::Vec3 at;
    cy::f32 radius = 0.0F;
};

/// Measured from content/vegetation's models at unit scale. integration.plant_trunks holds them to
/// the cooked meshes. A fir's two shapes share a trunk to within a centimetre; above 4.5 m it is
/// thinner than a wrist. The broadleaf bends, and at 3 m it has parted into branches.
inline constexpr TrunkPoint kFirTrunk[] = {{{0.01F, 0.0F, 0.0F}, 0.038F},
                                           {{0.05F, 2.0F, -0.045F}, 0.031F},
                                           {{0.13F, 4.5F, -0.055F}, 0.021F}};
inline constexpr TrunkPoint kBroadleafTrunk[] = {{{0.0F, 0.0F, -0.02F}, 0.078F},
                                                 {{0.08F, 0.75F, 0.02F}, 0.072F},
                                                 {{0.17F, 1.5F, 0.25F}, 0.070F},
                                                 {{0.04F, 2.25F, 0.63F}, 0.058F},
                                                 {{0.20F, 3.0F, 1.18F}, 0.049F}};

/// The line of a plant's trunk from the ground up, or nothing for a plant that is walked through.
[[nodiscard]] cy::Span<const TrunkPoint> trunk_of(std::string_view plant) noexcept;

/// The plant a map's species is drawn as, or null.
[[nodiscard]] const char* plant_of(std::string_view species) noexcept;

/// Null for a plant with no entry.
[[nodiscard]] const PlantLook* look_of(std::string_view plant) noexcept;

/// The share of the screen's height a plant's bounding sphere covers while `level` of `levels` is
/// drawn; the last is whatever is smaller.
[[nodiscard]] cy::f32 level_coverage(cy::usize level, cy::usize levels) noexcept;

/// Where a plant stands: turned by `yaw` about its trunk, then leaning about the x and z axes.
[[nodiscard]] cy::Mat4 plant_placement(cy::Vec3 position, cy::f32 tilt_x, cy::f32 tilt_z,
                                       cy::f32 yaw, cy::f32 scale) noexcept;

}  // namespace sample::plants
