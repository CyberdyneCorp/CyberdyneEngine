// SPDX-License-Identifier: MIT
// cy/abi/game/network.h — the backend behind ABI 1.19's `net_*` entries. Issue #82.
//
// Over a listen server or a client of `cy::netplay::NetplaySession`:
// `cy::game_backend::NetplayAdapter` (src/game_backend/netplay/). The thunk has checked the engine,
// the phase, the pointers, `struct_size` and every number for finiteness and sign, and drops the
// writes (`submit`, `send`, `control`) while a tick is a resimulation; the backend answers the
// session's facts — a player who is not there, a field the component lacks, a client asking to
// move someone.

#pragma once

#include <cy/abi/cy_abi.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>

struct CyWorld_T;

namespace cy::abi::game {

/// What `net_*` reaches on the engine side. Without one bound, the entries answer
/// `CY_RESULT_UNAVAILABLE`.
class NetworkBackend {
public:
    virtual ~NetworkBackend() = default;

    /// `net_launch`: `out` is whole.
    [[nodiscard]] virtual CyResult launch(CyNetLaunch& out) const noexcept = 0;
    /// `net_replicate`: `fields` are whole, each with a name and a CY_NET_TO_* audience.
    [[nodiscard]] virtual CyResult replicate(::CyWorld_T& world, CyComponentTypeId component,
                                             Span<const CyNetField> fields) noexcept = 0;
    /// `net_host` and `net_join`: `desc` is whole, its numbers finite and not negative.
    [[nodiscard]] virtual CyResult host(const CyNetSessionDesc& desc) noexcept = 0;
    [[nodiscard]] virtual CyResult join(const CyNetSessionDesc& desc) noexcept = 0;
    [[nodiscard]] virtual CyResult leave() noexcept = 0;
    /// `net_status` and `net_players`: `out` is whole; `players` may be empty to count.
    [[nodiscard]] virtual CyResult status(CyNetStatus& out) const noexcept = 0;
    [[nodiscard]] virtual CyResult players(Span<CyNetPlayerInfo> out,
                                           u32& out_count) const noexcept = 0;
    /// `net_submit`: `input` is whole and finite.
    [[nodiscard]] virtual CyResult submit(const CyNetInput& input) noexcept = 0;
    /// `net_input`: NOT_FOUND when nothing was applied for `player` last tick.
    [[nodiscard]] virtual CyResult input(CyNetPlayer player, CyNetInput& out) const noexcept = 0;
    /// `net_hitscan`: `shot` is whole, its range finite and positive.
    [[nodiscard]] virtual CyResult hitscan(const CyNetShot& shot, CyNetHit& out) noexcept = 0;
    /// `net_send`: `event` is whole and its values finite.
    [[nodiscard]] virtual CyResult send(const CyNetEvent& event) noexcept = 0;
    /// `net_events`: as `players`, numbered `first` and after.
    [[nodiscard]] virtual CyResult events(u64 first, Span<CyNetEvent> out,
                                          u32& out_count) const noexcept = 0;
    /// `net_control`: `control` is whole, its feet finite.
    [[nodiscard]] virtual CyResult control(CyNetPlayer player,
                                           const CyNetControl& control) noexcept = 0;
};

}  // namespace cy::abi::game
