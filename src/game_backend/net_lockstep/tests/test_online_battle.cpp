// SPDX-License-Identifier: MIT
// THE RTS'S FIXED-POINT BATTLE, PLAYED ONLINE, FOR AS LONG AS A BATTLE LASTS. Issue #82, online
// lockstep. `determinism.game_backend_net_lockstep`: the cost of these cases is the length of the
// battle — a minute of it on two and four peers, a drop, a replay — not what they look at, which
// is the determinism tier's definition; test_online_lockstep.cpp has the rest.
//
// Every peer is the RTS host's path: `OnlineLockstep::order` for its commander's orders,
// `feed()`, the session's `advance()` and `after_tick()` around every tick (online_battle.h), over
// `LockstepMatch` over `SecureTransport` over the seeded simulated network at a 150 ms round trip
// with loss. What the cases hold the battle to:
//
//   in step      every peer's digest equals every other's AND the digest of a session that played
//                no network at all, fed the match's command log — 1v1 and 2v2
//   divergence   one point of health taken from one unit on one peer is found at the next exchange
//                and named: that unit, `combat`, `health`, both values
//   a drop       a silent peer stalls the others for at most the drop deadline and a crossing; its
//                units get no order after the drop tick — or, under the AI rule, the host's
//   a replay     the session's own command log, replayed offline, ends in the match's digest
//   ownership    a unit is ordered by its slot alone: another slot's order is refused at the
//                sender, and a forged one at the host

#include <cy/abi/cy_abi.h>
#include <cy/abi/host.h>
#include <cy/game_backend/online_lockstep.h>
#include <cy/test/test.h>

#include <cstring>

#include "online_battle.h"

using namespace cy;
using cy::game_backend::LockstepOrderKind;
using cy::game_backend::LockstepOrderPayload;
using cy::game_backend::OnlineLockstep;
using cy::game_backend::online_battle::Battle;
using cy::game_backend::online_battle::match_settings;
using cy::net::MatchPhase;

namespace {

[[nodiscard]] net::NetworkConditions round_trip_150() noexcept {
    net::NetworkConditions conditions;
    conditions.latency_ms = 75;
    conditions.jitter_ms = 10;
    conditions.loss_percent = 5;
    conditions.reorder_percent = 3;
    return conditions;
}

void in_step(u32 slots, u64 seed, u64 ticks) {
    Battle battle(seed);
    battle.net().network().set_conditions(round_trip_150());
    CY_REQUIRE(battle.open(slots, match_settings(slots)));
    battle.net().stop_at = ticks;
    battle.net().run_until(ticks, 400'000);
    CY_REQUIRE(battle.net().all_reached(ticks));
    CY_REQUIRE(battle.net().healthy());
    const u64 digest = battle.peer(0).digest();
    for (u32 index = 0; index < slots; ++index) {
        CY_CHECK_EQ(battle.peer(index).digest(), digest);
        CY_CHECK_EQ(battle.peer(index).failures(), 0U);
        CY_CHECK_GT(battle.peer(index).orders(), 50U);
        CY_CHECK_EQ(battle.peer(index).online().refused(), 0U);
    }
    const net::LockstepMatch& host = *battle.net().peer(0).match;
    auto offline = battle.offline_digest(host.log(), ticks);
    CY_REQUIRE(offline.has_value());
    CY_CHECK_EQ(*offline, digest);
    CY_CHECK_FALSE(host.desync().detected);
    CY_CHECK_GT(host.counters().hashes_compared, 100U);
    // The battle was fought: units died on both sides.
    u32 fallen = 0;
    for (u32 unit = 0; unit < battle.peer(0).session().units(); ++unit) {
        fallen += battle.peer(0).session().combatant(unit)->alive ? 0U : 1U;
    }
    CY_CHECK_GT(fallen, 4U);
}

}  // namespace

CY_TEST_CASE("online lockstep: two peers at 150 ms with loss fight a battle in step") {
    in_step(2, 61, 3600);
}

CY_TEST_CASE("online lockstep: a 2v2 at 150 ms with loss fights the same battle on four peers") {
    in_step(4, 62, 3600);
}

CY_TEST_CASE("online lockstep: a dropped peer stalls the battle no longer than the bound") {
    Battle battle(65);
    battle.net().network().set_conditions(round_trip_150());
    net::MatchSettings settings = match_settings(4);
    settings.drop_after_ms = 1500;
    CY_REQUIRE(battle.open(4, settings));
    battle.net().run_until(900, 60'000);
    const u8 lost = battle.net().peer(3).match->local_slot();
    battle.net().peer(3).silent = true;
    battle.net().watch_gaps();
    battle.net().stop_at = 2400;
    battle.net().run_until(2400, 120'000);
    const net::LockstepMatch& host = *battle.net().peer(0).match;
    for (u32 index = 0; index < 3; ++index) {
        CY_CHECK_GE(battle.net().peer(index).next, 2400U);
        CY_CHECK_LE(battle.net().peer(index).longest_gap_us, (1500U + 400U) * 1000U);
    }
    CY_REQUIRE(host.slot(lost).dropped);
    // Its units stand: nothing for its slot after the drop.
    u64 dropped_at = 0;
    for (const net::MatchEvent& event : host.events()) {
        if (event.kind == net::MatchEventKind::Drop && event.slot == lost) {
            dropped_at = event.tick;
        }
    }
    CY_REQUIRE(dropped_at > 900U);
    for (const net::MatchCommand& command : host.log()) {
        const bool before = command.slot != lost || command.tick < dropped_at;
        CY_CHECK(before);
    }
    CY_CHECK_EQ(battle.peer(1).digest(), battle.peer(0).digest());
    CY_CHECK_EQ(battle.peer(2).digest(), battle.peer(0).digest());
}

CY_TEST_CASE("online lockstep: a match's replay from the session's own log ends in its digest") {
    Battle battle(67);
    battle.net().network().set_conditions(round_trip_150());
    CY_REQUIRE(battle.open(2, match_settings(2)));
    constexpr u64 kTicks = 1800;
    battle.net().stop_at = kTicks;
    battle.net().run_until(kTicks, 120'000);
    CY_REQUIRE(battle.net().all_reached(kTicks));
    // The client's session's command log — what `--record` writes — as a match log.
    const gameplay::CommandLog& log = battle.peer(1).session().log();
    Array<net::MatchCommand> replayed(net_harness::allocator());
    for (u32 index = 0; index < log.size(); ++index) {
        const gameplay::Command& recorded = log.at(index);
        LockstepOrderPayload order;
        CY_REQUIRE(recorded.read_payload(order));
        net::MatchCommand command;
        command.tick = recorded.tick;
        command.size = static_cast<u8>(game_backend::encode_order(order, command.bytes));
        CY_REQUIRE(replayed.push_back(command).has_value());
    }
    CY_REQUIRE(replayed.size() > 50U);
    auto digest = battle.offline_digest(replayed.span(), kTicks);
    CY_REQUIRE(digest.has_value());
    CY_CHECK_EQ(*digest, battle.peer(0).digest());
    CY_CHECK_EQ(*digest, battle.peer(1).digest());
}
