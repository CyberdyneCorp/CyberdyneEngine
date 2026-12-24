// SPDX-License-Identifier: MIT
#include <cy/terrain/road.h>

#include <algorithm>
#include <cmath>

namespace cy::terrain {
namespace {

[[nodiscard]] f64 distance(const RoadPoint& a, const RoadPoint& b) noexcept {
    const f64 dx = b.x - a.x;
    const f64 dz = b.z - a.z;
    return std::sqrt((dx * dx) + (dz * dz));
}

/// How the curve passes through a point: its direction, and its climb per metre.
struct Tangent {
    f64 x = 0.0;
    f64 z = 0.0;
    f64 climb = 0.0;
};

/// Straight toward the only neighbour at an end; elsewhere along the chord between the neighbours,
/// measured by the length walked so that unevenly placed points do not make a loop.
[[nodiscard]] Tangent tangent_at(Span<const RoadPoint> points, usize index) noexcept {
    const RoadPoint& before = points[index == 0 ? 0 : index - 1];
    const RoadPoint& after = points[std::min(index + 1, points.size() - 1)];
    const RoadPoint& here = points[index];
    const f64 behind = distance(before, here);
    const f64 ahead = distance(here, after);
    Tangent out;
    out.x = (after.x - before.x) / (behind + ahead);
    out.z = (after.z - before.z) / (behind + ahead);
    if (behind <= 0.0 || ahead <= 0.0) {
        out.climb = static_cast<f64>(after.height - before.height) / (behind + ahead);
        return out;
    }
    // The harmonic mean of the two climbs, and level at a crest or a dip: what keeps a cubic
    // between its two ends.
    const f64 in = static_cast<f64>(here.height - before.height) / behind;
    const f64 on = static_cast<f64>(after.height - here.height) / ahead;
    out.climb = (in * on > 0.0) ? (2.0 * in * on) / (in + on) : 0.0;
    return out;
}

[[nodiscard]] f64 hermite(f64 from, f64 leaving, f64 to, f64 arriving, f64 t) noexcept {
    const f64 t2 = t * t;
    const f64 t3 = t2 * t;
    return (((2.0 * t3) - (3.0 * t2) + 1.0) * from) + ((t3 - (2.0 * t2) + t) * leaving) +
           (((3.0 * t2) - (2.0 * t3)) * to) + ((t3 - t2) * arriving);
}

}  // namespace

Status smooth_road(Span<const RoadPoint> controls, f32 step_metres,
                   Array<RoadPoint>& out) noexcept {
    if (!std::isfinite(step_metres) || !(step_metres > 0.0F)) {
        return fail(ErrorCode::InvalidArgument, "terrain: a road's step is a positive length");
    }
    Array<RoadPoint> distinct(out.allocator());
    for (const RoadPoint& at : controls) {
        if (!std::isfinite(at.x) || !std::isfinite(at.z) || !std::isfinite(at.height)) {
            return fail(ErrorCode::InvalidArgument, "terrain: a road point is not finite");
        }
        if (!distinct.empty() && !(distance(distinct[distinct.size() - 1], at) > 0.0)) {
            continue;
        }
        if (Status pushed = distinct.push_back(at); !pushed) {
            return pushed;
        }
    }
    if (distinct.size() < 2) {
        return fail(ErrorCode::InvalidArgument, "terrain: a road has at least two distinct points");
    }

    const Span<const RoadPoint> points = distinct.span();
    if (Status first = out.push_back(points[0]); !first) {
        return first;
    }
    for (usize index = 1; index < points.size(); ++index) {
        const RoadPoint& a = points[index - 1];
        const RoadPoint& b = points[index];
        const f64 length = distance(a, b);
        const Tangent from = tangent_at(points, index - 1);
        const Tangent to = tangent_at(points, index);
        const f64 wanted = std::ceil(length / static_cast<f64>(step_metres));
        const auto steps =
            static_cast<u32>(std::clamp(wanted, 1.0, static_cast<f64>(kMaxRoadSteps)));
        for (u32 step = 1; step < steps; ++step) {
            const f64 t = static_cast<f64>(step) / static_cast<f64>(steps);
            const f64 height = hermite(static_cast<f64>(a.height), from.climb * length,
                                       static_cast<f64>(b.height), to.climb * length, t);
            const RoadPoint at{hermite(a.x, from.x * length, b.x, to.x * length, t),
                               hermite(a.z, from.z * length, b.z, to.z * length, t),
                               static_cast<f32>(height)};
            if (Status pushed = out.push_back(at); !pushed) {
                return pushed;
            }
        }
        if (Status pushed = out.push_back(b); !pushed) {
            return pushed;
        }
    }
    return ok();
}

}  // namespace cy::terrain
