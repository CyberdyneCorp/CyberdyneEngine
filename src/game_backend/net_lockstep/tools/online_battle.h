// SPDX-License-Identifier: MIT
#pragma once
// An online battle of the RTS's fixed-point lockstep session: two teams of armed units and a
// structure each on an open arena, a scripted commander for every slot, and the peers of a match on
// the simulated network. Issue #82, online lockstep.
//
// Shared by `integration.game_backend_net_lockstep`, which asserts on it, and
// `cy_net_lockstep_bench`, which measures it — one battle, so the numbers are the tested ones.
//
// EVERY PEER RUNS THE RTS HOST'S PATH. A peer's tick is `OnlineLockstep::feed()`, the session's
// `advance()` and `OnlineLockstep::after_tick()` — what samples/13-rts-api does around its fixed
// step — and its commander's orders go through `OnlineLockstep::order()`, as `lockstep_order` does.

#include <cy/game_backend/lockstep_session.h>
#include <cy/game_backend/online_lockstep.h>
#include <cy/navigation/navmesh.h>

#include <memory>
#include <vector>

#include "lockstep_harness.h"

namespace cy::game_backend::online_battle {

/// The arena: 2 m quads, this many a side.
inline constexpr u32 kArenaCells = 40;

struct BattleSpec {
    /// Units a team: two thirds swords, the rest archers.
    u32 per_team = 20;
    /// Ticks between a commander's orders.
    u32 think_every = 40;
};

/// The open arena's navigation mesh, baked: one tile of quads with two blocks in the middle.
[[nodiscard]] bool bake_arena(navigation::NavMesh& mesh) noexcept;

/// One peer: the session, the online driver over the peer's match, and its slot's commander.
class BattlePeer final : public net_harness::MatchSimulation {
public:
    BattlePeer(const navigation::NavMesh& arena, const BattleSpec& spec) noexcept;

    /// Over `match`, once the harness made it.
    void bind(net::LockstepMatch& match) noexcept;

    void apply(const net::MatchCommand& command) override { (void)command; }
    void step(u64 tick) override { (void)tick; }
    Status build(net::RecordedStateTree& tree) override;
    [[nodiscard]] u64 digest() const override { return session_->digest(); }
    void play(u64 next, net::LockstepMatch& match) override;
    bool run_tick(net::LockstepMatch& match, u64 tick) override;

    [[nodiscard]] LockstepSession& session() noexcept { return *session_; }
    [[nodiscard]] OnlineLockstep& online() noexcept { return *online_; }
    /// Orders this peer's commanders gave, and steps that failed (zero in a healthy run).
    [[nodiscard]] u64 orders() const noexcept { return orders_; }
    [[nodiscard]] u32 failures() const noexcept { return failures_; }

private:
    void command(u8 slot, u64 next) noexcept;

    BattleSpec spec_;
    std::unique_ptr<LockstepSession> session_;
    std::unique_ptr<OnlineLockstep> online_;
    u64 orders_ = 0;
    u32 failures_ = 0;
    u64 last_thought_ = ~0ULL;
};

/// The battle's armies, enlisted, armed and fortified into `session`. The same on every peer.
[[nodiscard]] Status muster(LockstepSession& session, const BattleSpec& spec) noexcept;

/// A match's settings for `slots` people, teams alternating: 1v1, 2v2.
[[nodiscard]] net::MatchSettings match_settings(u32 slots) noexcept;

/// The network every peer is a battle peer on.
class Battle {
public:
    explicit Battle(u64 seed, const BattleSpec& spec = BattleSpec{}) noexcept;

    /// `slots` people: the host and `slots - 1` clients, joined, readied, started.
    [[nodiscard]] bool open(u32 slots, net::MatchSettings settings) noexcept;
    /// A client that rejoins with `token`.
    u32 rejoin(u64 token) noexcept;

    [[nodiscard]] net_harness::MatchNetwork& net() noexcept { return *net_; }
    [[nodiscard]] BattlePeer& peer(u32 index) noexcept;
    [[nodiscard]] const navigation::NavMesh& arena() const noexcept { return arena_; }

    /// The digest a fresh offline session ends in after `ticks`, fed `log` alone.
    [[nodiscard]] Expected<u64, Error> offline_digest(Span<const net::MatchCommand> log,
                                                      u64 ticks) const noexcept;

private:
    navigation::NavMesh arena_;
    BattleSpec spec_;
    /// Every peer's simulation, in the network's order: the harness owns them.
    std::vector<BattlePeer*> peers_;
    std::unique_ptr<net_harness::MatchNetwork> net_;
};

}  // namespace cy::game_backend::online_battle
