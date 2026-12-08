// SPDX-License-Identifier: MIT
#pragma once
// The RTS's fixed-point lockstep session, played online: a `game_backend::LockstepSession` driven
// by a `net::LockstepMatch`. Issue #82, online lockstep — what ABI 1.20's `net_match_*` entries
// reach.
//
// ================================================================================================
// ONE TICK, ONLINE
// ================================================================================================
//
//   the game's orders     `LockstepAdapter::order` hands them to this sink instead of the session:
//                         each is encoded and SUBMITTED to the match, for a tick the turn delay
//                         puts in the future — the game never records into the session itself
//   before a tick         `feed()`: the closed tick's commands, every slot's in the match's order,
//                         recorded into the session — what `feed_replay` does for a replay
//   the tick              the session advances, as offline
//   after it              `after_tick()`: the match learns the tick ran; on an exchange tick the
//                         session's state goes into the match's tree (`describe_state`) and its
//                         root is published
//
// So every peer's session runs exactly the closed ticks' commands, in one order, and a peer that
// only received a log ends in the digest the playing peers did.
//
// ================================================================================================
// WHO MAY ORDER WHICH UNIT
// ================================================================================================
//
// A slot plays a team (`MatchSettings::slots`), and a team's units are dealt to the team's slots in
// enlistment order, one each in turn: in a 1v1 a slot holds its whole army, in a 2v2 every other
// unit. `owner_of_unit` answers it; the host's filter refuses a command whose group another slot
// owns, so a modified client cannot order the enemy's army. An order for a unit the host's game
// plays — an AI slot, or a dropped one under `DropPolicy::Ai` — is the host's to submit for it.

#include <cy/abi/cy_abi.h>
#include <cy/abi/game/net_match.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/game_backend/lockstep_backend.h>
#include <cy/game_backend/lockstep_session.h>
#include <cy/networking/lockstep_match.h>

namespace cy::game_backend {

/// An order on the wire: 21 bytes, little-endian — kind, group, the target's raw `Fixed` x and z.
inline constexpr u32 kOrderBytes = 21;

[[nodiscard]] u32 encode_order(const LockstepOrderPayload& order,
                               u8 (&out)[net::kMaxMatchCommandBytes]) noexcept;
[[nodiscard]] bool decode_order(Span<const u8> bytes, LockstepOrderPayload& out) noexcept;

/// A tree of the session's state built into the match's hierarchical hash.
class StateTreeWriter final : public LockstepStateVisitor {
public:
    explicit StateTreeWriter(net::RecordedStateTree& tree) noexcept : tree_(&tree) {}
    [[nodiscard]] Status begin(LockstepStateLevel level, u64 id,
                               const char* name) noexcept override;
    [[nodiscard]] Status field(u64 id, const char* name, i64 value) noexcept override;
    [[nodiscard]] Status end() noexcept override;

private:
    net::RecordedStateTree* tree_;
};

class OnlineLockstep final : public LockstepOrderSink, public abi::game::NetMatchBackend {
public:
    /// Over `session` and `match`, both borrowed. Install `filter()` on the HOST's match config
    /// before it is constructed, with this object's address — `host_filter` below.
    OnlineLockstep(Allocator& allocator, LockstepSession& session,
                   net::LockstepMatch& match) noexcept;

    /// Deal the units to the slots. When the session's units are enlisted and armed and the match
    /// is running: before the first `feed()`.
    [[nodiscard]] Status deal() noexcept;
    [[nodiscard]] bool dealt() const noexcept { return dealt_; }

    /// The host's command filter: does the order address only `slot`'s units.
    [[nodiscard]] static bool host_filter(void* self, u8 slot, Span<const u8> command) noexcept;

    // --- The order sink (LockstepAdapter) --------------------------------------------------------
    [[nodiscard]] CyResult order(const LockstepOrderPayload& order) noexcept override;

    // --- One tick --------------------------------------------------------------------------------
    /// Ticks to run this frame: the match's pacing at the session's next tick.
    [[nodiscard]] u32 ticks_due() const noexcept;
    /// Record the next tick's commands into the session. Unavailable when it is not closed.
    [[nodiscard]] Status feed() noexcept;
    /// The tick the session just ran: tell the match, publish the hash when due.
    [[nodiscard]] Status after_tick() noexcept;

    /// Slot owning unit `unit`; `net::kNoSlot` before `deal()` or for an unarmed unit.
    [[nodiscard]] u8 owner_of_unit(u32 unit) const noexcept;
    [[nodiscard]] u8 owner_of_group(u32 group) const noexcept;
    /// The team slot `slot` plays.
    [[nodiscard]] u8 team_of(u8 slot) const noexcept;

    /// The orders this peer submitted, refused, and recorded from closed ticks; and, of those
    /// submitted, the ones the host gave for a slot its game plays.
    [[nodiscard]] u64 submitted() const noexcept { return submitted_; }
    [[nodiscard]] u64 played_for() const noexcept { return played_for_; }
    [[nodiscard]] u64 refused() const noexcept { return refused_; }
    [[nodiscard]] u64 recorded() const noexcept { return recorded_; }

    // --- ABI 1.20 (abi::game::NetMatchBackend) -------------------------------------------------
    [[nodiscard]] CyResult status(CyNetMatchStatus& out) const noexcept override;
    [[nodiscard]] CyResult slot(u32 index, CyNetMatchSlot& out) const noexcept override;
    [[nodiscard]] CyResult set_ready(bool ready) noexcept override;
    [[nodiscard]] CyResult start() noexcept override;
    [[nodiscard]] CyResult pause(bool paused) noexcept override;
    [[nodiscard]] CyResult desync(CyNetDesyncReport& out) const noexcept override;
    [[nodiscard]] CyResult unit_owner(u32 unit, u32& out_slot) const noexcept override;
    [[nodiscard]] CyResult leave() noexcept override;

    [[nodiscard]] net::LockstepMatch& match() noexcept { return *match_; }
    [[nodiscard]] const net::LockstepMatch& match() const noexcept { return *match_; }

private:
    [[nodiscard]] bool may_order(u8 slot, const LockstepOrderPayload& order) const noexcept;
    /// The slot unit `unit` is dealt to, counting each team's units dealt so far in `dealt`.
    [[nodiscard]] u8 deal_unit(u32 unit, u32 (&dealt)[256]) const noexcept;

    LockstepSession* session_;
    net::LockstepMatch* match_;
    /// The owning slot of each unit and each group, by index.
    Array<u8> unit_owner_;
    Array<u8> group_owner_;
    u64 submitted_ = 0;
    u64 played_for_ = 0;
    u64 refused_ = 0;
    u64 recorded_ = 0;
    bool dealt_ = false;
};

}  // namespace cy::game_backend
