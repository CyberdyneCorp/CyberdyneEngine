// SPDX-License-Identifier: MIT
#pragma once
// The curve a road runs along: a smooth line through the points an author placed, with a height at
// every place on it.
//
// An author places few points and a road bends between them, so the points are joined by a cubic
// curve and handed to the modifier stack as short straight segments (`ModifierStack::add_road`).
//
// THE CURVE IS LOCAL. The part between two points depends on those two and one more on either side,
// so moving a point changes at most four parts and the tiles they reach.
//
// HEIGHTS DO NOT OVERSHOOT. Between two points the road climbs or falls from one height to the
// other and never beyond either, so a road through level ground stays level beside a hill.

#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>

namespace cy::terrain {

/// One place on a road, in absolute world metres.
struct RoadPoint {
    f64 x = 0.0;
    f64 z = 0.0;
    f32 height = 0.0F;
};

/// The most straight segments the curve between two authored points becomes.
inline constexpr u32 kMaxRoadSteps = 16;

/// Append the curve through `controls` as points about `step_metres` apart. The curve passes
/// through every control point; ones that repeat the point before them are passed over. Refuses
/// fewer than two distinct points, a step that is not positive, and anything not finite.
[[nodiscard]] Status smooth_road(Span<const RoadPoint> controls, f32 step_metres,
                                 Array<RoadPoint>& out) noexcept;

}  // namespace cy::terrain
