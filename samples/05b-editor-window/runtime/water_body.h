// SPDX-License-Identifier: MIT
#pragma once
// One water of an authored world that is not its ocean, as it is drawn: what it is made of, how far
// it reaches, and the waves that the wind raises on it. Without a device; water_bodies.h draws
// them.

#include "../../10-world/water_surface.h"
#include "authored_lakes.h"

#include <cy/core/base/expected.h>
#include <cy/core/math/shapes.h>
#include <cy/water/body.h>
#include <cy/water/ocean.h>

#include <vector>

namespace cy::sample::editor_window {

/// One water, as it is drawn.
struct WaterBody {
    u64 identity = 0;
    Aabb bounds;
    /// The level that its waves are about.
    f32 level = 0.0F;
    f32 reach_metres = 0.0F;
    water::WaterOptics optics;
    f32 ripples = 1.0F;
    f32 foam = 0.0F;
    f32 caustic_strength = 1.0F;
    /// In the world, and which three make a triangle.
    std::vector<Vec3> corners;
    std::vector<u32> triangles;
};

/// The water of a lake.
[[nodiscard]] WaterBody lake_body(const AuthoredLake& lake);

/// The waves of `body` in `sea`, for the frame `view` is of.
[[nodiscard]] Expected<world::WaterParams, Error> body_parameters(
    const WaterBody& body, const water::OceanParams& sea, const world::WaterView& view) noexcept;

}  // namespace cy::sample::editor_window
