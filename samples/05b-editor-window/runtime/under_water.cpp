// SPDX-License-Identifier: MIT
// See under_water.h.

#include "under_water.h"

#include "water_body.h"

#include <cy/core/math/scalar.h>

#include <algorithm>
#include <utility>

namespace cy::sample::editor_window {
namespace {

/// The share of scattered light that goes back to where it came from.
constexpr f32 kScatteredBack = 0.2F;

/// Metres that the surface at the glass may be off the plane of the triangle over the eye.
constexpr f32 kUneven = 0.05F;

/// The plane that three corners are in, at `x`, `z`, unless it stands upright.
std::optional<SurfaceThere> plane_of(Vec3 a, Vec3 b, Vec3 c, f32 x, f32 z) noexcept {
    const Vec3 up = cross(b - a, c - a);
    if (std::abs(up.y) < 1.0e-9F) {
        return std::nullopt;
    }
    SurfaceThere there;
    there.along_x = -up.x / up.y;
    there.along_z = -up.z / up.y;
    there.height = a.y + (there.along_x * (x - a.x)) + (there.along_z * (z - a.z));
    return there;
}

}  // namespace

void keep_near(Vec3 a, Vec3 b, Vec3 c, f32 reach, SurfaceNear& about) {
    const Vec3 low = cwise_min(a, cwise_min(b, c));
    const Vec3 high = cwise_max(a, cwise_max(b, c));
    if (low.x > reach || high.x < -reach || low.z > reach || high.z < -reach) {
        return;
    }
    const auto there = triangle_there(a, b, c, 0.0F, 0.0F);
    if (there && !about.there) {
        about.there = there;
    }
    if (const auto plane = plane_of(a, b, c, 0.0F, 0.0F)) {
        const f32 falls = reach * (std::abs(plane->along_x) + std::abs(plane->along_z));
        about.lowest = math::min(about.lowest, plane->height - falls);
    }
    if (about.corners.size() < kMostNear * 3) {
        about.corners.insert(about.corners.end(), {a, b, c});
    }
}

f32 reach_of(const Glass& glass) noexcept {
    f32 reach = 0.0F;
    for (const Vec3 corner : glass) {
        reach = math::max(reach, length(corner));
    }
    return reach;
}

std::optional<SurfaceThere> triangle_there(Vec3 a, Vec3 b, Vec3 c, f32 x, f32 z) noexcept {
    const auto side = [x, z](Vec3 from, Vec3 to) {
        return ((to.x - from.x) * (z - from.z)) - ((to.z - from.z) * (x - from.x));
    };
    const f32 first = side(a, b);
    const f32 second = side(b, c);
    const f32 third = side(c, a);
    const bool left = first >= 0.0F && second >= 0.0F && third >= 0.0F;
    const bool right = first <= 0.0F && second <= 0.0F && third <= 0.0F;
    if (!left && !right) {
        return std::nullopt;
    }
    return plane_of(a, b, c, x, z);
}

Glass glass_of(const Mat4& relative_view, f32 fov_y_radians, f32 aspect, f32 near_plane) noexcept {
    const f32 up = near_plane * std::tan(fov_y_radians * 0.5F);
    const f32 right = up * aspect;
    // The rows of a rotation are its inverse's columns.
    const auto row = [&relative_view](usize index) {
        return Vec3{relative_view.at(index, 0), relative_view.at(index, 1),
                    relative_view.at(index, 2)};
    };
    const Vec3 middle = row(2) * -near_plane;
    const Vec3 aside = row(0) * right;
    const Vec3 above = row(1) * up;
    return {middle - aside - above, middle + aside - above, middle - aside + above,
            middle + aside + above};
}

Sunk how_sunk(const SurfaceThere& surface, const Glass& glass) noexcept {
    const auto deeper = [&surface](f32 than) {
        return [&surface, than](Vec3 corner) { return surface.over(corner) > than; };
    };
    if (std::ranges::all_of(glass, deeper(kUneven))) {
        return Sunk::Wholly;
    }
    return std::ranges::any_of(glass, deeper(-kUneven)) ? Sunk::Partly : Sunk::Not;
}

Sunk how_sunk(const SurfaceNear& about, const Glass& glass) noexcept {
    if (!about.there) {
        return Sunk::Not;
    }
    const Sunk middle = how_sunk(*about.there, glass);
    if (middle != Sunk::Wholly) {
        return middle;
    }
    const bool over =
        std::ranges::all_of(glass, [&about](Vec3 at) { return at.y + kUneven < about.lowest; });
    return over ? Sunk::Wholly : Sunk::Partly;
}

std::optional<WaterAround> water_around(const std::vector<WaterBody>& bodies, Vec3 eye,
                                        const Glass& glass) {
    const f32 reach = reach_of(glass);
    std::optional<WaterAround> around;
    for (usize index = 0; index < bodies.size(); ++index) {
        const WaterBody& body = bodies[index];
        const bool beside = eye.x < body.bounds.min.x || eye.x > body.bounds.max.x ||
                            eye.z < body.bounds.min.z || eye.z > body.bounds.max.z;
        if (body.triangles.empty() || beside || eye.y > body.bounds.max.y + reach + kUneven) {
            continue;
        }
        const auto corner = [&body, eye](u32 of) { return body.corners[of].at - eye; };
        SurfaceNear about = surface_near(Span<const u32>(body.triangles), corner, reach);
        if (!about.there || about.there->height > body.depth_metres) {
            continue;
        }
        const Sunk sunk = how_sunk(about, glass);
        if (sunk == Sunk::Not || (around && around->surface.height >= about.there->height)) {
            continue;
        }
        around = WaterAround{index, *about.there, std::move(about.corners), sunk};
    }
    return around;
}

Vec3 loss_with_depth(const water::WaterOptics& optics) noexcept {
    return optics.absorption + (optics.scattering * kScatteredBack);
}

Vec3 seen_through_water(const water::WaterOptics& optics, const SurfaceThere& surface,
                        Vec3 offset) noexcept {
    const f32 eye = surface.over(Vec3{});
    const f32 there = surface.over(offset);
    if (eye <= 0.0F) {
        return {1.0F, 1.0F, 1.0F};
    }
    // Up to the surface, for what is over it.
    const f32 share = there >= 0.0F ? 1.0F : eye / (eye - there);
    const f32 metres = length(offset) * share;
    const Vec3 lost = (optics.absorption + optics.scattering) * metres;
    return {std::exp(-lost.x), std::exp(-lost.y), std::exp(-lost.z)};
}

}  // namespace cy::sample::editor_window
