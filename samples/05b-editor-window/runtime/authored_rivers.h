// SPDX-License-Identifier: MIT
#pragma once
// The rivers of an authored world: any number of them, each a line of points with a width, a depth
// and a speed, that water runs along.
//
// One component, `River`, read from the world every frame:
//
//   enabled          (bool)
//   points           (text) "x y z width depth speed; ..." from its head down, in metres and metres
//                    a second. y is the water's level there. Relative to the node's Transform, of
//                    which only the translation counts
//   clarity_metres, silt, ripples, foam, caustic_strength: as a `Lake`'s, authored_lakes.h
//
// `src/water`'s river network makes the course of the points: the curve through them, and the flow,
// which is faster where the channel is narrower or shallower than at the head. On top of it, a
// river is faster where it falls, never runs uphill, and ends in the water it comes to.

#include "authored_lakes.h"

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/scene/serialization/worldfile.h>

#include <optional>
#include <string_view>
#include <vector>

namespace cy::sample::editor_window {

struct AuthoredRiverPoint {
    /// In the world, on the surface.
    Vec3 at;
    f32 width_metres = 6.0F;
    f32 depth_metres = 1.0F;
    f32 speed_mps = 1.2F;

    friend bool operator==(const AuthoredRiverPoint&, const AuthoredRiverPoint&) = default;
};

/// The most points one river has.
inline constexpr usize kMostRiverPoints = 256;

struct AuthoredRiver : InlandWater {
    u64 identity = 0;
    /// Two or more, from the head down.
    std::vector<AuthoredRiverPoint> points;

    friend bool operator==(const AuthoredRiver&, const AuthoredRiver&) = default;
};

/// The world's shown and enabled rivers that have a course, in the world's order.
[[nodiscard]] std::vector<AuthoredRiver> read_rivers(const scene::serialization::World& world);

/// The points that `text` lists, up to the first that is not six numbers.
[[nodiscard]] std::vector<AuthoredRiverPoint> river_points(std::string_view text);

/// One place along a river's course.
struct RiverStation {
    /// The middle of the surface.
    Vec3 at;
    /// Downstream and level, a metre long.
    Vec3 along{1.0F, 0.0F, 0.0F};
    /// How far the water reaches to the left and to the right of `along`.
    f32 left = 0.0F;
    f32 right = 0.0F;
    f32 depth = 0.0F;
    f32 speed = 0.0F;
    /// Metres it falls in a metre.
    f32 fall = 0.0F;
    /// How white the water is, 0 to 1.
    f32 foam = 0.0F;
    /// Seconds that the water takes from the head to here.
    f32 travelled = 0.0F;
    /// 1, down to 0 where it has become the water it runs into, or is still that it comes from.
    f32 share = 1.0F;
};

/// The course of `river` among `lakes` and a sea at `sea_level`, if the world has one. Empty for a
/// river whose points are all in one place.
[[nodiscard]] std::vector<RiverStation> river_course(const AuthoredRiver& river,
                                                     const std::vector<AuthoredLake>& lakes,
                                                     std::optional<f32> sea_level);

}  // namespace cy::sample::editor_window
