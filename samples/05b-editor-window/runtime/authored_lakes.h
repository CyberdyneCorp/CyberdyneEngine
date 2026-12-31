// SPDX-License-Identifier: MIT
#pragma once
// The lakes and pools of an authored world: any number of them, each still but for the wind's
// ripples, at its own height.
//
// One component, `Lake`, read from the world every frame. Its node's Transform is where it is: the
// translation is the middle of the surface, whose height is the water's level, the scale's x and z
// are its full size in metres, and only the turn about the vertical counts, for water lies level.
// The ground that stands above the level hides it, so the shore is wherever the ground makes it.
//
//   enabled          (bool)
//   shape            (text) box or ellipse
//   depth_metres     (float) how far down from the level it is water, for what asks: a diver
//   clarity_metres   (float) how far one sees through it, 0.2 to 100
//   silt             (float) 0 clear and blue to 1 milky and green
//   ripples          (float) 0 a mirror, 1 what the wind raises over so much water, up to 2
//   foam             (float) 0 to 1, along the shore
//   caustic_strength (float) 0 to 2

#include "authored_wind.h"

#include <cy/core/base/types.h>
#include <cy/core/math/transform.h>
#include <cy/core/math/vec.h>
#include <cy/scene/serialization/component_reader.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/water/body.h>
#include <cy/water/ocean.h>

#include <string_view>
#include <vector>

namespace cy::sample::editor_window {

/// What water that is not the sea looks like: the fields that lakes and rivers have alike.
struct InlandWater {
    f32 clarity_metres = 8.0F;
    f32 silt = 0.25F;
    f32 ripples = 1.0F;
    f32 foam = 0.4F;
    f32 caustic_strength = 1.0F;

    friend bool operator==(const InlandWater&, const InlandWater&) = default;
};

/// Those fields of a component, each kept to what water can be.
void read_inland_water(const scene::serialization::ComponentReader& from,
                       InlandWater& water) noexcept;

struct AuthoredLake : InlandWater {
    u64 identity = 0;
    /// The middle of the surface.
    Vec3 centre;
    /// Level, a metre long, and at right angles.
    Vec3 along{1.0F, 0.0F, 0.0F};
    Vec3 across{0.0F, 0.0F, 1.0F};
    /// Half its size along each.
    f32 half_along = 20.0F;
    f32 half_across = 20.0F;
    bool ellipse = false;
    f32 depth_metres = 30.0F;

    friend bool operator==(const AuthoredLake&, const AuthoredLake&) = default;
};

/// Whether the world's file knows a component called `name`.
[[nodiscard]] bool names_component(const scene::serialization::World& world,
                                   std::string_view name) noexcept;

/// The world's shown and enabled lakes, in the world's order.
[[nodiscard]] std::vector<AuthoredLake> read_lakes(const scene::serialization::World& world);

/// Put `lake` where `stands` says.
void lake_at(const Transform& stands, AuthoredLake& lake) noexcept;

/// Its shore, were there no ground: corners in order, on the surface.
void lake_outline(const AuthoredLake& lake, std::vector<Vec3>& out);

/// Whether `point` is over or under the surface, however far.
[[nodiscard]] bool lake_spans(const AuthoredLake& lake, Vec3 point) noexcept;

/// The colour and the clearness of water one sees `clarity_metres` through.
[[nodiscard]] water::WaterOptics inland_optics(f32 clarity_metres, f32 silt) noexcept;

/// The waves `wind` raises on water `reach_metres` across. The usual wind blows where the world
/// has none of its own.
[[nodiscard]] water::OceanParams inland_sea(const AuthoredWindSettings& wind,
                                            f32 reach_metres) noexcept;

}  // namespace cy::sample::editor_window
