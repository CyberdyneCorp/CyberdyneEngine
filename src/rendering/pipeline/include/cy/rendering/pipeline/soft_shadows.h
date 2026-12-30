// SPDX-License-Identifier: MIT
#pragma once
// Shadows from a light that has a size: sharp where a thing stands on the ground, and the softer
// the farther it is from what it falls on. `rendering-lighting-and-shadows` — "Shadow filtering".
//
// HOW WIDE A LIGHT IS. `render::LightDescription::source_width`: a sun's in degrees across the sky,
// a spot's and a point lamp's in metres. A sun or a spot without one has the narrow edge it always
// had; a point lamp without one casts no shadow at all (`lamp_shadows.h`).
//
// THE FILTER is `softMapVisibility` in cy/frame.slang: a search for what is in the way, whose
// distance says how wide the edge is, and then that much of the map. The search asks the map's
// blocks (`shadow_blocks.h`), and where they have nothing the light is all there. It is
// `cy/shadow.slang`'s percentage-closer soft shadow but for two things. Its texels stand on a
// lattice of the map and are not turned from pixel to pixel, so there is no noise and nothing for a
// temporal filter to settle: a still picture is the same picture in every frame. And a texel aside
// of the place only counts when what it holds is far enough up to be before the light, so a wide
// filter needs no other bias.
//
// ONE WIDTH IN EVERY MAP. The sun's edge is as wide in metres in each of its maps, up to
// `kWidestSunEdge` and to what the finest of them can filter, so the line where one map takes over
// from another does not show.

#include <cy/core/base/types.h>
#include <cy/core/math/scalar.h>
#include <cy/servers/render/model.h>

#include <cmath>

namespace cy::rendering::pipeline {

/// Half of the widest edge a sun's shadow has, metres.
inline constexpr f32 kWidestSunEdge = 0.35F;
/// Half of the widest edge that is filtered, texels of the map: `kCySoftShadowWidest`.
inline constexpr f32 kWidestSoftShadow = 22.4F;
/// The most the sun may be wide, degrees across.
inline constexpr f32 kWidestSun = 20.0F;
/// A cascade moves by whole ones of these, texels: `kShadowBlock`, and a multiple of every step the
/// filter takes. Otherwise it would read others after each move, and an edge would swim.
inline constexpr u32 kSoftShadowStep = 16;

/// The tangent of half the angle `light`, a sun, is wide; 0 for one with no size.
[[nodiscard]] inline f32 sun_softness(const render::LightDescription& light) noexcept {
    constexpr f32 kHalfDegree = 0.00872664626F;  // half of one degree, in radians
    const bool sized = light.kind == render::LightKind::Directional && light.source_width > 0.0F;
    return sized ? std::tan(math::min(light.source_width, kWidestSun) * kHalfDegree) : 0.0F;
}

}  // namespace cy::rendering::pipeline
