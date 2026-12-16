#pragma once
// SPDX-License-Identifier: MIT

#include <cy/water/ocean.h>

#include <optional>

namespace cy::scene::serialization {
class World;
}

namespace cy::water {

/// One enabled Ocean actor from the world's authoring document. The visual amount never enters
/// OceanParams or the authoritative displacement model.
struct OceanAuthoring {
    OceanParams params;
    bool weather_driven = false;
    f32 visual_ripples = 0.65F;
};

/// No actor or a disabled actor returns no override. Duplicate or malformed actors are rejected.
[[nodiscard]] Expected<std::optional<OceanAuthoring>, Error> read_ocean_authoring(
    const scene::serialization::World& world) noexcept;

}  // namespace cy::water
