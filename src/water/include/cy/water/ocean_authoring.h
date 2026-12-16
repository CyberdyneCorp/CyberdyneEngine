#pragma once
// SPDX-License-Identifier: MIT

#include <cy/water/body.h>
#include <cy/water/ocean.h>

#include <optional>

namespace cy::scene::serialization {
class World;
}

namespace cy::water {

/// Visual-only controls. Clarity scales both extinction coefficients inversely.
struct OceanMaterial {
    f32 absorption_scale = 1.0F;
    f32 scattering_scale = 1.0F;
    f32 clarity = 1.0F;
    f32 roughness_bias = 0.0F;
    f32 caustic_strength = 1.0F;

    [[nodiscard]] WaterOptics optics() const noexcept;
};

/// One enabled Ocean actor from the world's authoring document. The visual amount never enters
/// OceanParams or the authoritative displacement model.
struct OceanAuthoring {
    OceanParams params;
    OceanMaterial material;
    bool weather_driven = false;
    f32 visual_ripples = 0.65F;
};

/// No actor or a disabled actor returns no override. Duplicate or malformed actors are rejected.
[[nodiscard]] Expected<std::optional<OceanAuthoring>, Error> read_ocean_authoring(
    const scene::serialization::World& world) noexcept;

}  // namespace cy::water
