// SPDX-License-Identifier: MIT
// See authored_lakes.h.

#include "authored_lakes.h"

#include "sea_change.h"

#include <cy/core/math/scalar.h>
#include <cy/scene/serialization/component_reader.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string_view>

namespace cy::sample::editor_window {
namespace {

namespace ser = cy::scene::serialization;
using ser::ComponentReader;

constexpr std::string_view kLakeType = "Lake";
/// The most that one lake is across, metres, and the least.
constexpr f32 kWidest = 20000.0F;
constexpr f32 kNarrowest = 0.1F;
constexpr u32 kEllipseCorners = 64;
/// As far through water as `clarity_metres`, this much of the green light is left.
constexpr f32 kStillSeen = 0.05F;

[[nodiscard]] f32 number(const ComponentReader& from, std::string_view name, f32 fallback, f32 low,
                         f32 high) noexcept {
    const f32 value = from.real(name, fallback);
    return std::isfinite(value) ? math::clamp(value, low, high) : fallback;
}

[[nodiscard]] f32 half_of(f32 scale) noexcept {
    const f32 size = std::fabs(scale);
    return 0.5F * (std::isfinite(size) ? math::clamp(size, kNarrowest, kWidest) : kNarrowest);
}

[[nodiscard]] AuthoredLake read_lake(const ComponentReader& from) {
    AuthoredLake lake;
    lake.ellipse = from.text("shape") == "ellipse";
    lake.depth_metres = number(from, "depth_metres", lake.depth_metres, 0.0F, 1.0e4F);
    read_inland_water(from, lake);
    return lake;
}

}  // namespace

void read_inland_water(const ComponentReader& from, InlandWater& water) noexcept {
    water.clarity_metres = number(from, "clarity_metres", water.clarity_metres, 0.2F, 100.0F);
    water.silt = number(from, "silt", water.silt, 0.0F, 1.0F);
    water.ripples = number(from, "ripples", water.ripples, 0.0F, 2.0F);
    water.foam = number(from, "foam", water.foam, 0.0F, 1.0F);
    water.caustic_strength = number(from, "caustic_strength", water.caustic_strength, 0.0F, 2.0F);
}

bool names_component(const ser::World& world, std::string_view name) noexcept {
    return std::ranges::any_of(world.types(), [&world, name](const ser::WorldTypeDecl& type) {
        return world.text(type.name) == name;
    });
}

void lake_at(const Transform& stands, AuthoredLake& lake) noexcept {
    lake.centre = stands.translation;
    lake.half_along = half_of(stands.scale.x);
    lake.half_across = half_of(stands.scale.z);
    Vec3 along = normalize(stands.rotation) * Vec3{1.0F, 0.0F, 0.0F};
    along.y = 0.0F;
    const f32 level = length(along);
    // Stood on its end it has no direction left, and keeps the world's.
    lake.along = level > 1.0e-3F ? along * (1.0F / level) : Vec3{1.0F, 0.0F, 0.0F};
    lake.across = Vec3{-lake.along.z, 0.0F, lake.along.x};
}

std::vector<AuthoredLake> read_lakes(const ser::World& world) {
    std::vector<AuthoredLake> lakes;
    if (!names_component(world, kLakeType)) {
        return lakes;
    }
    for (const ser::WorldNode& node : world.nodes()) {
        if (!node.shown()) {
            continue;
        }
        const ComponentReader from(world, node, kLakeType);
        if (!from.present() || !from.flag("enabled", true)) {
            continue;
        }
        AuthoredLake lake = read_lake(from);
        lake.identity = node.identity;
        Transform stands;
        (void)ser::world_transform_of(world, node, stands);
        lake_at(stands, lake);
        lakes.push_back(lake);
    }
    return lakes;
}

void lake_outline(const AuthoredLake& lake, std::vector<Vec3>& out) {
    const Vec3 along = lake.along * lake.half_along;
    const Vec3 across = lake.across * lake.half_across;
    if (!lake.ellipse) {
        for (const Vec3 corner :
             {-along - across, along - across, along + across, across - along}) {
            out.push_back(lake.centre + corner);
        }
        return;
    }
    for (u32 corner = 0; corner < kEllipseCorners; ++corner) {
        const f32 angle =
            2.0F * std::numbers::pi_v<f32> * static_cast<f32>(corner) / kEllipseCorners;
        out.push_back(lake.centre + (along * std::cos(angle)) + (across * std::sin(angle)));
    }
}

bool lake_spans(const AuthoredLake& lake, Vec3 point) noexcept {
    const Vec3 from = point - lake.centre;
    const f32 along = std::fabs(dot(from, lake.along)) / lake.half_along;
    const f32 across = std::fabs(dot(from, lake.across)) / lake.half_across;
    return lake.ellipse ? (along * along) + (across * across) <= 1.0F
                        : along <= 1.0F && across <= 1.0F;
}

water::WaterOptics inland_optics(f32 clarity_metres, f32 silt) noexcept {
    const water::WaterOptics clear = water::clear_sea_optics();
    water::WaterOptics optics = water::silty_lake_optics();
    optics.absorption = lerp(clear.absorption, optics.absorption, silt);
    optics.scattering = lerp(clear.scattering, optics.scattering, silt);
    optics.scatter_colour = lerp(clear.scatter_colour, optics.scatter_colour, silt);
    // The mixture's hues, at the strength that lets one see so far.
    const f32 green = optics.absorption.y + optics.scattering.y;
    const f32 strength = -std::log(kStillSeen) / (clarity_metres * green);
    optics.absorption = optics.absorption * strength;
    optics.scattering = optics.scattering * strength;
    return optics;
}

water::OceanParams inland_sea(const AuthoredWindSettings& wind, f32 reach_metres) noexcept {
    AuthoredWindSettings blowing = wind;
    if (!wind.authored) {
        blowing.speed_mps = length(kWorldWind);
        blowing.direction_degrees =
            std::atan2(kWorldWind.z, kWorldWind.x) * (180.0F / std::numbers::pi_v<f32>);
    }
    water::OceanParams sea;
    blow_over(blowing, sea);
    sea.fetch_km = math::clamp(reach_metres, 10.0F, kWidest) / 1000.0F;
    return sea;
}

}  // namespace cy::sample::editor_window
