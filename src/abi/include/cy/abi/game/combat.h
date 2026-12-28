// SPDX-License-Identifier: MIT
// cy/abi/game/combat.h — the backend behind the `combat_*` entries of ABI 1.25 and 1.26. Openspec
// change `fight-in-an-authored-game`.
//
// The thunks check what can be checked without knowing who fights: phases, null pointers, sizes,
// and that every number is a number. The adapter (cy/game_backend/combat_backend.h) knows the rest.

#pragma once

#include <cy/abi/cy_abi.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>

namespace cy::abi::game {

/// Who fights whom, as the `combat_*` entries see it.
class CombatBackend {
public:
    virtual ~CombatBackend() = default;

    /// `combat_arm`. `spec` is whole, has health and only finite numbers of zero or more, and a
    /// structure's has extents. NOT_FOUND for a unit that is not an agent.
    [[nodiscard]] virtual CyResult arm(CyEntity entity, const CyCombatSpec& spec) noexcept = 0;

    /// `combat_order`: at least one entity, a known kind, a finite point and a spacing of zero or
    /// more. Everybody or, when it answers anything but OK, nobody.
    [[nodiscard]] virtual CyResult order(Span<const CyEntity> entities,
                                         const CyCombatOrder& order) noexcept = 0;

    /// `combat_state`: `out_state` arrives zeroed with `struct_size == sizeof`.
    [[nodiscard]] virtual CyResult state(CyEntity entity,
                                         CyCombatState& out_state) const noexcept = 0;

    /// `combat_set_health`: `health` is not zero.
    [[nodiscard]] virtual CyResult set_health(CyEntity entity, u32 health) noexcept = 0;

    /// `combat_show_side`: `colour` is 0xRRGGBB.
    [[nodiscard]] virtual CyResult show_side(u32 side, u32 colour) noexcept = 0;
};

}  // namespace cy::abi::game
