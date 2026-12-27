// SPDX-License-Identifier: MIT
#pragma once
// What the two halves of the `navigation` adapter share: agents on paths of their own
// (navigation_backend.cpp) and agents in groups (navigation_groups.cpp).

#include <cy/core/math/vec.h>
#include <cy/navigation/components.h>

#include <iterator>

namespace cy::game_backend {

/// How long an agent gets no nearer before it has stalled: others stand between it and its place.
inline constexpr f32 kStalledSeconds = 1.0F;
/// The share of its pace at which it still gets nearer. One that creeps at those who stand is not
/// on its way.
inline constexpr f32 kLeastPace = 0.15F;

[[nodiscard]] inline f32 horizontal_distance(Vec3 a, Vec3 b) noexcept {
    return length(Vec3{b.x - a.x, 0.0F, b.z - a.z});
}

/// What the world makes an area cost, times what the agent does.
[[nodiscard]] inline navigation::NavAreaCosts product(
    navigation::NavAreaCosts costs, const navigation::NavAreaCosts& agents) noexcept {
    for (usize area = 0; area < std::size(costs.multiplier); ++area) {
        costs.multiplier[area] *= agents.multiplier[area];
    }
    return costs;
}

/// Arrive rather than overshoot: no faster than reaches what is `distance` away this tick.
[[nodiscard]] inline Vec3 no_further_than(Vec3 velocity, f32 distance, f32 dt) noexcept {
    const f32 speed = length(velocity);
    return dt > 0.0F && speed * dt > distance ? velocity * (distance / (speed * dt)) : velocity;
}

inline void raise_event(navigation::NavAgent& agent, navigation::NavPathStatus status) noexcept {
    agent.status = status;
    agent.event_pending = true;
}

}  // namespace cy::game_backend
