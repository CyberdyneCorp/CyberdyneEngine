// SPDX-License-Identifier: MIT
#pragma once
// One water of an authored world that is not its ocean, as it is drawn: what it is made of, how far
// it reaches, and the waves that the wind raises on it. Without a device; water_bodies.h draws
// them.

#include "../../10-world/water_surface.h"
#include "authored_lakes.h"
#include "authored_rivers.h"

#include <cy/core/base/expected.h>
#include <cy/core/math/shapes.h>
#include <cy/rendering/fog/volume.h>
#include <cy/water/body.h>
#include <cy/water/ocean.h>

#include <array>
#include <vector>

namespace cy::sample::editor_window {

/// A corner of a water's surface. `BodyVertex` in shaders/water_body.slang.
struct WaterCorner {
    /// In the world; from the eye where it is drawn.
    Vec3 at;
    /// Of a river: metres down its pattern, which runs at `WaterBody::pattern_speed` on the whole
    /// of it, metres to the right of its middle, its speed and how white it is.
    f32 flow[4] = {};
    /// Of a river: its direction, how much it falls in a metre. How much of the water there is.
    f32 shape[4] = {1.0F, 0.0F, 0.0F, 1.0F};
};
static_assert(sizeof(WaterCorner) == 11 * sizeof(f32));

/// One water, as it is drawn.
struct WaterBody {
    u64 identity = 0;
    Aabb bounds;
    /// The level that its waves are about.
    f32 level = 0.0F;
    f32 reach_metres = 0.0F;
    /// How far down from its surface it is water.
    f32 depth_metres = 0.0F;
    water::WaterOptics optics;
    f32 ripples = 1.0F;
    f32 foam = 0.0F;
    f32 caustic_strength = 1.0F;
    /// A river's: metres a second. A lake has none.
    f32 pattern_speed = 0.0F;
    /// And which three make a triangle.
    std::vector<WaterCorner> corners;
    std::vector<u32> triangles;
};

/// The water of a lake.
[[nodiscard]] WaterBody lake_body(const AuthoredLake& lake);

/// The water of a river that runs along `course`.
[[nodiscard]] WaterBody river_body(const AuthoredRiver& river,
                                   const std::vector<RiverStation>& course);

/// How the frame's sun's shadow maps are laid out, for shaders/water_sun.slang.
using SunWords = std::array<Vec4, 7 + (2 * rendering::fog::kMaxFogShadowCascades)>;
[[nodiscard]] SunWords sun_words(const rendering::fog::FogShadow& shadow) noexcept;

/// The waves of `body` in `sea`, for the frame `view` is of.
[[nodiscard]] Expected<world::WaterParams, Error> body_parameters(
    const WaterBody& body, const water::OceanParams& sea, const world::WaterView& view) noexcept;

}  // namespace cy::sample::editor_window
