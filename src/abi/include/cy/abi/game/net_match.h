// SPDX-License-Identifier: MIT
// cy/abi/game/net_match.h — the backend behind ABI 1.19's `net_match_*` entries. Issue #82, online
// lockstep.
//
// Over an online match: `cy::game_backend::OnlineLockstep` (src/game_backend/net_lockstep/), a
// `cy::net::LockstepMatch` driving the host's fixed-point lockstep session. The thunk has checked
// the phase, the pointers and `struct_size`; the backend answers the domain facts — a slot past the
// match's, a start with an empty seat, a pause outside a running match.

#pragma once

#include <cy/abi/cy_abi.h>
#include <cy/core/base/types.h>

namespace cy::abi::game {

/// What `net_match_*` reaches on the engine side. Without one bound, the entries answer
/// `CY_RESULT_UNAVAILABLE`: the game is offline.
class NetMatchBackend {
public:
    virtual ~NetMatchBackend() = default;

    /// `net_match_status`: `out` is whole.
    [[nodiscard]] virtual CyResult status(CyNetMatchStatus& out) const noexcept = 0;
    /// `net_match_slot`: OUT_OF_RANGE past the match's slots. `out` is whole.
    [[nodiscard]] virtual CyResult slot(u32 index, CyNetMatchSlot& out) const noexcept = 0;
    /// `net_match_set_ready`.
    [[nodiscard]] virtual CyResult set_ready(bool ready) noexcept = 0;
    /// `net_match_start`.
    [[nodiscard]] virtual CyResult start() noexcept = 0;
    /// `net_match_pause`.
    [[nodiscard]] virtual CyResult pause(bool paused) noexcept = 0;
    /// `net_match_desync`: NOT_FOUND while there is no divergence. `out` is whole.
    [[nodiscard]] virtual CyResult desync(CyNetDesyncReport& out) const noexcept = 0;
    /// `net_match_unit_owner`.
    [[nodiscard]] virtual CyResult unit_owner(u32 unit, u32& out_slot) const noexcept = 0;
    /// `net_match_leave`.
    [[nodiscard]] virtual CyResult leave() noexcept = 0;
};

}  // namespace cy::abi::game
