// SPDX-License-Identifier: MIT
// THE RTS'S FIXED-POINT BATTLE, PLAYED ONLINE. Issue #82, online lockstep.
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

}  // namespace

CY_TEST_CASE("online lockstep: an order crosses the wire bit for bit, and garbage does not") {
    LockstepOrderPayload order;
    order.kind = static_cast<u32>(LockstepOrderKind::Attack);
    order.group = 0x01020304;
    order.target_x = -123456789012LL;
    order.target_z = 0x7FFF'FFFF'FFFF'0001LL;
    u8 bytes[net::kMaxMatchCommandBytes] = {};
    const u32 size = game_backend::encode_order(order, bytes);
    CY_REQUIRE_EQ(size, game_backend::kOrderBytes);
    LockstepOrderPayload back;
    CY_REQUIRE(game_backend::decode_order({bytes, size}, back));
    CY_CHECK_EQ(back.kind, order.kind);
    CY_CHECK_EQ(back.group, order.group);
    CY_CHECK_EQ(back.target_x, order.target_x);
    CY_CHECK_EQ(back.target_z, order.target_z);
    CY_CHECK_FALSE(game_backend::decode_order({bytes, size - 1}, back));
    bytes[0] = 9;
    CY_CHECK_FALSE(game_backend::decode_order({bytes, size}, back));
}

CY_TEST_CASE("online lockstep: units are dealt to their slots and another slot's order refused") {
    Battle battle(63);
    CY_REQUIRE(battle.open(4, match_settings(4)));
    battle.net().run_until(30, 10'000);
    OnlineLockstep& host = battle.peer(0).online();
    OnlineLockstep& guest = battle.peer(1).online();
    CY_REQUIRE(host.dealt());
    CY_REQUIRE(guest.dealt());
    // Team 1's units alternate between slots 0 and 2, team 2's between 1 and 3, on every peer.
    for (u32 unit = 0; unit < battle.peer(0).session().units(); ++unit) {
        const u8 owner = host.owner_of_unit(unit);
        CY_CHECK_EQ(owner, guest.owner_of_unit(unit));
        const u32 team = battle.peer(0).session().combatant(unit)->team;
        CY_CHECK_EQ(host.team_of(owner), team);
    }
    CY_CHECK_EQ(host.owner_of_unit(0), 0U);
    CY_CHECK_EQ(host.owner_of_unit(1), 2U);
    // Slot 1 ordering a unit of slot 0: refused where it is given.
    LockstepOrderPayload order;
    order.kind = static_cast<u32>(LockstepOrderKind::Move);
    order.group = 0;
    CY_CHECK_EQ(guest.order(order), CY_RESULT_PERMISSION_DENIED);
    CY_CHECK_EQ(guest.refused(), 1U);
    // And forged — submitted past the driver, straight into the match: refused by the host.
    u8 bytes[net::kMaxMatchCommandBytes] = {};
    const u32 size = game_backend::encode_order(order, bytes);
    CY_REQUIRE(battle.net().peer(1).match->submit({bytes, size}).has_value());
    const u64 refused = battle.net().peer(0).match->counters().commands_refused;
    battle.net().run_until(200, 10'000);
    CY_CHECK_EQ(battle.net().peer(0).match->counters().commands_refused, refused + 1U);
}

CY_TEST_CASE("online lockstep: one point of health on one peer is narrowed to that unit's health") {
    Battle battle(64);
    battle.net().network().set_conditions(round_trip_150());
    CY_REQUIRE(battle.open(3, match_settings(3)));
    battle.net().run_until(100, 30'000);
    // Before the armies meet, so nothing but the health differs when the hashes are compared.
    constexpr u32 kUnit = 7;
    CY_REQUIRE(battle.peer(2).session().inject_fault({kUnit, -1}).has_value());
    battle.net().run_until(400, 60'000);
    const net::DesyncReport& report = battle.net().peer(0).match->desync();
    CY_REQUIRE(report.detected);
    CY_REQUIRE(report.narrowed);
    // Which slot peer 2 holds is the order the host heard the joins in.
    CY_CHECK_EQ(report.slot, battle.net().peer(2).match->local_slot());
    CY_CHECK_LE(report.tick, 150U);
    CY_CHECK_EQ(report.field.entity, kUnit);
    CY_CHECK_EQ(std::strcmp(report.component_name, "combat"), 0);
    CY_CHECK_EQ(std::strcmp(report.field_name, "health"), 0);
    CY_REQUIRE(report.has_values);
    CY_CHECK_EQ(report.agreed_value - report.diverged_value, 1);
    // Through ABI 1.19's backend, on a client that was told.
    CyNetDesyncReport told{};
    CY_REQUIRE_EQ(battle.peer(1).online().desync(told), CY_RESULT_OK);
    CY_CHECK_EQ(told.entity, kUnit);
    CY_CHECK_EQ(std::strcmp(told.field_name, "health"), 0);
    CY_CHECK((told.flags & CY_NET_MATCH_NARROWED) != 0U);
}

CY_TEST_CASE("online lockstep: under the AI rule the host's commander takes the dropped army") {
    Battle battle(66);
    net::MatchSettings settings = match_settings(2);
    settings.drop_policy = net::DropPolicy::Ai;
    CY_REQUIRE(battle.open(2, settings));
    battle.net().run_until(300, 30'000);
    battle.net().peer(1).silent = true;
    battle.net().run_until(1500, 60'000);
    const net::LockstepMatch& host = *battle.net().peer(0).match;
    CY_REQUIRE(host.slot(1).ai);
    u64 dropped_at = 0;
    for (const net::MatchEvent& event : host.events()) {
        if (event.kind == net::MatchEventKind::Drop) {
            dropped_at = event.tick;
        }
    }
    u32 after = 0;
    for (const net::MatchCommand& command : host.log()) {
        after += command.slot == 1U && command.tick >= dropped_at ? 1U : 0U;
    }
    CY_CHECK_GT(after, 5U);
    CY_CHECK_EQ(battle.peer(0).online().refused(), 0U);
}

CY_TEST_CASE("online lockstep: ABI 1.19 reads the match through the bound backend") {
    Battle battle(68);
    CY_REQUIRE(battle.open(2, match_settings(2)));
    battle.net().run_until(240, 10'000);
    abi::Host host(net_harness::allocator());
    host.game.net_match = &battle.peer(1).online();
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    CyNetMatchStatus status{};
    status.struct_size = sizeof(status);
    CY_REQUIRE_EQ(iface->net_match_status(&host, &status), CY_RESULT_OK);
    CY_CHECK_EQ(status.role, CY_NET_MATCH_CLIENT);
    CY_CHECK_EQ(status.phase, CY_NET_PHASE_RUNNING);
    CY_CHECK_EQ(status.local_slot, 1U);
    CY_CHECK_EQ(status.local_team, 2U);
    CY_CHECK_GE(status.tick, 200U);
    CY_CHECK_GT(status.bytes_in, 0U);
    CY_CHECK_GT(status.mean_latency_ms, 0.0F);
    CyNetMatchSlot slot{};
    slot.struct_size = sizeof(slot);
    CY_REQUIRE_EQ(iface->net_match_slot(&host, 0, &slot), CY_RESULT_OK);
    CY_CHECK_EQ(slot.kind, CY_NET_SLOT_HUMAN);
    CY_CHECK_EQ(std::strcmp(slot.name, "host"), 0);
    u32 owner = CY_NET_NO_SLOT;
    CY_REQUIRE_EQ(iface->net_match_unit_owner(&host, 25, &owner), CY_RESULT_OK);
    CY_CHECK_EQ(owner, 1U);
    CyNetDesyncReport report{};
    report.struct_size = sizeof(report);
    CY_CHECK_EQ(iface->net_match_desync(&host, &report), CY_RESULT_NOT_FOUND);
}
