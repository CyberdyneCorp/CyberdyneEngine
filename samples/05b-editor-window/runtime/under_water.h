// SPDX-License-Identifier: MIT
#pragma once
// Whether an eye is in a water, and what of its picture begins there. Without a device;
// under_water_pass.h draws it.

#include <cy/core/math/matrix.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/water/body.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace cy::sample::editor_window {

struct WaterBody;

/// The surface over or under a place, near it.
struct SurfaceThere {
    /// Its height at the place, and how much it rises in a metre along x and along z.
    f32 height = 0.0F;
    f32 along_x = 0.0F;
    f32 along_z = 0.0F;

    /// How far `offset` from the place is below it.
    [[nodiscard]] f32 over(Vec3 offset) const noexcept {
        return height + (along_x * offset.x) + (along_z * offset.z) - offset.y;
    }
};

/// The plane of the triangle `a`, `b`, `c`, if it is over or under `x`, `z`.
[[nodiscard]] std::optional<SurfaceThere> triangle_there(Vec3 a, Vec3 b, Vec3 c, f32 x,
                                                         f32 z) noexcept;

/// The surface about an eye, for the glass before it reaches over more than one triangle.
struct SurfaceNear {
    /// Three corners of each, from the eye.
    std::vector<Vec3> corners;
    /// Over or under the eye itself.
    std::optional<SurfaceThere> there;
    /// No higher than any of it is within reach, kept or not.
    f32 lowest = std::numeric_limits<f32>::max();
};
/// The most triangles there are of it.
inline constexpr usize kMostNear = 12;
/// Keep the triangle `a`, `b`, `c`, from the eye, if any of it may be within `reach`.
void keep_near(Vec3 a, Vec3 b, Vec3 c, f32 reach, SurfaceNear& about);

/// The surface of a mesh whose corners `at(index)` has, from the eye.
template <class At>
[[nodiscard]] SurfaceNear surface_near(Span<const u32> triangles, const At& at, f32 reach) {
    SurfaceNear about;
    for (usize corner = 0; corner + 2 < triangles.size(); corner += 3) {
        keep_near(at(triangles[corner]), at(triangles[corner + 1]), at(triangles[corner + 2]),
                  reach, about);
    }
    return about;
}

/// The corners of the near plane, from the eye.
using Glass = std::array<Vec3, 4>;
[[nodiscard]] Glass glass_of(const Mat4& relative_view, f32 fov_y_radians, f32 aspect,
                             f32 near_plane) noexcept;

/// How much of the picture begins under water.
enum class Sunk { Not, Partly, Wholly };
/// `surface` from the eye. A little more or less of the surface than its plane is taken for a part.
[[nodiscard]] Sunk how_sunk(const SurfaceThere& surface, const Glass& glass) noexcept;

/// The same by all of the surface that is about the eye.
[[nodiscard]] Sunk how_sunk(const SurfaceNear& about, const Glass& glass) noexcept;

/// How much of what is seen in one water is as in another that it is mixed with: `share` of `one`.
[[nodiscard]] water::WaterOptics mix_waters(const water::WaterOptics& other,
                                            const water::WaterOptics& one, f32 share) noexcept;

/// How much of a water there is over or under `eye`, 0 to 1: a river becomes little by little the
/// water that it runs into.
[[nodiscard]] f32 share_at(const WaterBody& body, Vec3 eye) noexcept;
/// Of so much of a water one is in it, and of less in the water below it.
inline constexpr f32 kMostlyThere = 0.5F;

/// The water among `bodies` that an eye with `glass` before it is in.
struct WaterAround {
    usize body = 0;
    /// From the eye.
    SurfaceThere surface;
    std::vector<Vec3> about;
    Sunk sunk = Sunk::Not;
    /// Those of the body, with those of the waters that it is becoming, or that become it.
    water::WaterOptics optics;
    bool mixed = false;
    /// How much of what is seen is not what is below all of these.
    f32 share = 1.0F;
};
/// As far from the eye as the glass is.
[[nodiscard]] f32 reach_of(const Glass& glass) noexcept;
[[nodiscard]] std::optional<WaterAround> water_around(const std::vector<WaterBody>& bodies,
                                                      Vec3 eye, const Glass& glass);

/// The water a frame's camera is in.
struct InWater {
    /// The ocean, or the inland water `body`.
    bool ocean = false;
    usize body = 0;
    /// From the eye. The ocean's is its level until its waves are known.
    SurfaceThere surface;
    /// The same away from the eye: of an ocean its level, for its waves lean only where they are.
    SurfaceThere beyond;
    /// Its triangles about the eye: `SurfaceNear::corners`.
    std::vector<Vec3> about;
    /// Whether nothing of the picture can begin above it.
    bool wholly = false;
    water::WaterOptics optics;
    /// Whether those are not only `body`'s, or the ocean's.
    bool mixed = false;
    Glass glass{};
};

/// The share of the light from above that is lost in a metre of depth: what is taken up, and the
/// little of what is scattered that goes back up.
[[nodiscard]] Vec3 loss_with_depth(const water::WaterOptics& optics) noexcept;

/// How much of what is `offset` from an eye in the water comes to it, `surface` from the eye, and
/// `beyond` where it is.
[[nodiscard]] Vec3 seen_through_water(const water::WaterOptics& optics, const SurfaceThere& surface,
                                      const SurfaceThere& beyond, Vec3 offset) noexcept;

/// Particles are lit as in air. To be asked once the frame's waves are known. Those that the camera
/// sees through water lose the light and the colour that the water takes, and more of the water
/// shows through them.
template <class Particle>
void sink_particles(const InWater& in_water, Span<Particle> particles) noexcept {
    for (Particle& particle : particles) {
        const Vec3 at{particle.position[0], particle.position[1], particle.position[2]};
        const Vec3 left =
            seen_through_water(in_water.optics, in_water.surface, in_water.beyond, at);
        const f32 shown = std::max({left.x, left.y, left.z, 1.0e-6F});
        for (usize channel = 0; channel < 3; ++channel) {
            particle.color[channel] *= left[channel] / shown;
        }
        particle.color[3] *= shown;
    }
}

}  // namespace cy::sample::editor_window
