// SPDX-License-Identifier: MIT
#pragma once
// The one place an entity becomes a body's `user_data`, and back. Private to the bridge's sources.
//
// `physics`' `UserData` is "64 bits the caller owns the meaning of" and the caller is the bridge.
// A second spelling of the conversion elsewhere is how a contact event ends up naming the wrong
// entity, so both directions live here and nothing else performs the cast.

#include <cy/ecs/entity.h>
#include <cy/servers/physics/handles.h>

namespace cy::physics::detail {

[[nodiscard]] constexpr UserData user_data_of(ecs::Entity entity) noexcept {
    return static_cast<UserData>(entity.bits());
}

[[nodiscard]] constexpr ecs::Entity entity_of(UserData user_data) noexcept {
    return ecs::Entity::from_bits(static_cast<u64>(user_data));
}

}  // namespace cy::physics::detail
