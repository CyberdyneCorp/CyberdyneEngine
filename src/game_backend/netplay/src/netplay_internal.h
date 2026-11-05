// SPDX-License-Identifier: MIT
#pragma once
// What the session's translation units share and nothing outside them needs.

#include <cy/game_backend/netplay.h>
#include <cy/networking/prediction.h>

#include <cmath>

namespace cy::netplay::detail {

/// The local character's state as the predictor keeps it: what the server's avatar component
/// carries to its owner, and nothing else.
struct AvatarState {
    f32 position[3] = {0.0F, 0.0F, 0.0F};
    f32 velocity[3] = {0.0F, 0.0F, 0.0F};
    u32 ground = 0;
    f32 height = 0.0F;
};

/// Lag compensation's unit: micrometres, so a capsule's every coordinate is an integer both ends
/// compute from the same float the same way.
inline constexpr f64 kProxyUnits = 1e6;

[[nodiscard]] inline i64 proxy_units(f32 metres) noexcept {
    return static_cast<i64>(std::llround(static_cast<f64>(metres) * kProxyUnits));
}

/// An avatar's capsule as a proxy.
[[nodiscard]] inline net::CollisionProxy proxy_of(net::NetworkId id, const Avatar& avatar,
                                                  const AvatarShape& shape) noexcept {
    net::CollisionProxy proxy;
    proxy.id = id;
    proxy.x = proxy_units(avatar.position[0]);
    proxy.y = proxy_units(avatar.position[1]);
    proxy.z = proxy_units(avatar.position[2]);
    proxy.radius = proxy_units(shape.radius);
    const f32 half = (avatar.height * 0.5F) - shape.radius;
    proxy.half_height = proxy_units(half > 0.0F ? half : 0.0F);
    return proxy;
}

[[nodiscard]] physics::CharacterController* controller_of(const NetplayWorld& world,
                                                          ecs::Entity entity) noexcept;

/// Whether a standing capsule of `height` centred at `centre` would overlap anything solid.
[[nodiscard]] bool blocked(const NetplayWorld& world, const AvatarShape& shape,
                           const physics::CharacterController& controller, Vec3 centre,
                           f32 height) noexcept;

}  // namespace cy::netplay::detail
