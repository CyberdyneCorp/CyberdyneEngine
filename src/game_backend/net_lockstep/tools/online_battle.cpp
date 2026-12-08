// SPDX-License-Identifier: MIT
#include "online_battle.h"

#include <cy/core/determinism/hash.h>
#include <cy/core/values/name.h>

#include <cstdio>
#include <utility>

namespace cy::game_backend::online_battle {

using detmath::Fixed;
using detmath::FixedVec2;

namespace {

constexpr i32 kCellMetres = 2;
constexpr i64 kOne = Fixed::kOneRaw;

/// A quarter metre, exactly.
[[nodiscard]] Fixed quarters(i64 value) noexcept {
    return Fixed::from_raw((value * kOne) / 4);
}

[[nodiscard]] bool walkable(u32 row, u32 column) noexcept {
    // Two blocks in the middle, so the armies' paths bend round them.
    const bool north = row >= 12 && row < 17 && column >= 18 && column < 22;
    const bool south = row >= 23 && row < 28 && column >= 18 && column < 22;
    return !(north || south);
}

[[nodiscard]] LockstepCombatSpec sword(u32 team) noexcept {
    LockstepCombatSpec spec;
    spec.team = team;
    spec.health = 120;
    spec.armour = 2;
    spec.weapon = LockstepWeapon::Melee;
    spec.damage = 14;
    spec.cooldown = 40;
    spec.range = Fixed::from_raw((kOne * 5) / 4);
    spec.sight = Fixed::from_int(9);
    return spec;
}

[[nodiscard]] LockstepCombatSpec archer(u32 team) noexcept {
    LockstepCombatSpec spec;
    spec.team = team;
    spec.health = 70;
    spec.weapon = LockstepWeapon::Ranged;
    spec.damage = 9;
    spec.cooldown = 50;
    spec.range = Fixed::from_int(9);
    spec.sight = Fixed::from_int(12);
    spec.projectile_speed = Fixed::from_int(14);
    return spec;
}

/// Where the commander of `slot` sends its units: the enemy's centre, or the enemy's structure
/// once its army is broken, nudged by the tick so successive orders differ.
[[nodiscard]] FixedVec2 objective(const LockstepSession& session, u32 enemy_team,
                                  u64 tick) noexcept {
    i64 sum_x = 0;
    i64 sum_z = 0;
    i64 count = 0;
    for (u32 unit = 0; unit < session.units(); ++unit) {
        const auto fighter = session.combatant(unit);
        if (!fighter || !fighter->alive || fighter->team != enemy_team) {
            continue;
        }
        const FixedVec2 at = session.unit(unit)->position;
        sum_x += at.x.raw;
        sum_z += at.y.raw;
        ++count;
    }
    if (count == 0) {
        for (u32 index = 0; index < session.structures(); ++index) {
            const auto building = session.structure(index);
            if (building && building->team == enemy_team) {
                return building->position;
            }
        }
        return FixedVec2{Fixed::from_int(40), Fixed::from_int(40)};
    }
    const i64 nudge = static_cast<i64>(determinism::fold_hash(tick, enemy_team) % 9U) - 4;
    return FixedVec2{Fixed::from_raw((sum_x / count) + (nudge * kOne / 2)),
                     Fixed::from_raw((sum_z / count) - (nudge * kOne / 2))};
}

}  // namespace

namespace {

[[nodiscard]] bool bake_vertices(navigation::NavTileData& data) noexcept {
    const u32 n = kArenaCells;
    for (u32 row = 0; row <= n; ++row) {
        for (u32 column = 0; column <= n; ++column) {
            if (!data.vertices().push_back(Vec3{static_cast<f32>(column * kCellMetres), 0.0F,
                                                static_cast<f32>(row * kCellMetres)})) {
                return false;
            }
        }
    }
    return true;
}

[[nodiscard]] bool bake_quad(navigation::NavTileData& data, u32 row, u32 column) noexcept {
    const u32 n = kArenaCells;
    navigation::NavPoly poly;
    poly.first_corner = static_cast<u32>(data.corners().size());
    poly.corner_count = 4;
    if (!data.polys().push_back(poly)) {
        return false;
    }
    const u32 base = row * (n + 1);
    for (const u32 corner :
         {base + column, base + column + 1, base + n + 1 + column + 1, base + n + 1 + column}) {
        if (!data.corners().push_back(corner)) {
            return false;
        }
    }
    return true;
}

/// One team's army in its block, a unit a group, and its keep.
[[nodiscard]] Status muster_team(LockstepSession& session, const BattleSpec& spec,
                                 u32 team) noexcept {
    const i64 base_x = team == 1 ? 8LL * 4 : 72LL * 4;
    for (u32 index = 0; index < spec.per_team; ++index) {
        LockstepUnitSpec unit;
        unit.group = session.units();
        unit.entity = 1000U + session.units();
        unit.position = FixedVec2{quarters(base_x + (static_cast<i64>(index % 4) * 9)),
                                  quarters((24LL * 4) + (static_cast<i64>(index / 4) * 9))};
        auto enlisted = session.enlist(unit);
        if (!enlisted) {
            return make_unexpected(enlisted.error());
        }
        const bool ranged = index % 3 == 2;
        if (Status armed = session.arm(*enlisted, ranged ? archer(team) : sword(team)); !armed) {
            return armed;
        }
    }
    LockstepStructureSpec keep;
    keep.team = team;
    keep.position = FixedVec2{quarters(team == 1 ? 3LL * 4 : 77LL * 4), quarters(40LL * 4)};
    keep.radius = Fixed::from_int(2);
    keep.health = 600;
    if (auto fortified = session.fortify(keep); !fortified) {
        return make_unexpected(fortified.error());
    }
    return ok();
}

/// Record `log`'s commands for `tick`, from `cursor` on, into `session`.
[[nodiscard]] Status record_tick(LockstepSession& session, Span<const net::MatchCommand> log,
                                 usize& cursor, u64 tick) noexcept {
    for (; cursor < log.size() && log[cursor].tick == tick; ++cursor) {
        LockstepOrderPayload order;
        if (!decode_order(log[cursor].payload(), order) || !session.has_group(order.group)) {
            continue;
        }
        if (Status recorded = session.record(order); !recorded) {
            return recorded;
        }
    }
    return ok();
}

}  // namespace

bool bake_arena(navigation::NavMesh& mesh) noexcept {
    navigation::NavTileData data(mesh.allocator());
    data.coord = navigation::TileCoord{0, 0, 0};
    if (!bake_vertices(data)) {
        return false;
    }
    for (u32 row = 0; row < kArenaCells; ++row) {
        for (u32 column = 0; column < kArenaCells; ++column) {
            if (walkable(row, column) && !bake_quad(data, row, column)) {
                return false;
            }
        }
    }
    data.finalise();
    return mesh.add_tile(std::move(data)).has_value();
}

Status muster(LockstepSession& session, const BattleSpec& spec) noexcept {
    // Team 1 on the west, team 2 on the east; a unit a group, as the skirmish enlists them.
    for (u32 team = 1; team <= 2; ++team) {
        if (Status mustered = muster_team(session, spec, team); !mustered) {
            return mustered;
        }
    }
    return ok();
}

net::MatchSettings match_settings(u32 slots) noexcept {
    net::MatchSettings settings;
    settings.seed = 0xBA77'1E00ULL;
    settings.content_hash = 0xA2E4A;
    std::snprintf(settings.map, sizeof(settings.map), "%s", "arena");
    settings.slot_count = slots;
    for (u32 index = 0; index < slots; ++index) {
        settings.slots[index] = {index == 0 ? net::SlotKind::Human : net::SlotKind::Open,
                                 static_cast<u8>(1U + (index % 2U))};
    }
    return settings;
}

// --- A peer
// ---------------------------------------------------------------------------------------

BattlePeer::BattlePeer(const navigation::NavMesh& arena, const BattleSpec& spec) noexcept
    : spec_(spec) {
    LockstepConfig config;
    config.seed = 0xBA77'1E00ULL;
    session_ = std::make_unique<LockstepSession>(net_harness::allocator(), config);
    failures_ += session_->load(arena).has_value() ? 0U : 1U;
    failures_ += muster(*session_, spec_).has_value() ? 0U : 1U;
    failures_ += session_->start().has_value() ? 0U : 1U;
}

void BattlePeer::bind(net::LockstepMatch& match) noexcept {
    online_ = std::make_unique<OnlineLockstep>(net_harness::allocator(), *session_, match);
    match.set_filter(&OnlineLockstep::host_filter, online_.get());
}

Status BattlePeer::build(net::RecordedStateTree& tree) {
    StateTreeWriter writer(tree);
    return session_->describe_state(writer);
}

bool BattlePeer::run_tick(net::LockstepMatch& match, u64 tick) {
    (void)match;
    if (tick != session_->tick()) {
        ++failures_;
        return true;
    }
    const bool fed = online_->feed().has_value();
    const bool advanced = fed && session_->advance().has_value();
    const bool after = advanced && online_->after_tick().has_value();
    failures_ += after ? 0U : 1U;
    return true;
}

void BattlePeer::play(u64 next, net::LockstepMatch& match) {
    if (!online_->dealt()) {
        failures_ += online_->deal().has_value() ? 0U : 1U;
    }
    if (next == last_thought_ || match.local_slot() == net::kNoSlot) {
        return;
    }
    last_thought_ = next;
    command(match.local_slot(), next);
    // The host's game plays the slots it holds: an AI seat, or a dropped player's under the AI
    // rule.
    if (match.role() != net::MatchRole::Host) {
        return;
    }
    for (u32 slot = 0; slot < match.settings().slot_count; ++slot) {
        if (slot != match.local_slot() && match.slot(slot).ai) {
            command(static_cast<u8>(slot), next);
        }
    }
}

void BattlePeer::command(u8 slot, u64 next) noexcept {
    if ((next + (static_cast<u64>(slot) * 7U)) % spec_.think_every != 0) {
        return;
    }
    const u8 team = online_->team_of(slot);
    const FixedVec2 target = objective(*session_, team == 1 ? 2U : 1U, next + slot);
    for (u32 unit = 0; unit < session_->units(); ++unit) {
        const auto fighter = session_->combatant(unit);
        if (online_->owner_of_unit(unit) != slot || !fighter || !fighter->alive ||
            fighter->engaged) {
            continue;
        }
        LockstepOrderPayload order;
        // Mostly attack-moves on the enemy; every fifth thought a plain move, to vary the orders.
        order.kind =
            static_cast<u32>((next / spec_.think_every) % 5U == 4U ? LockstepOrderKind::Move
                                                                   : LockstepOrderKind::AttackMove);
        order.group = session_->unit(unit)->group;
        order.target_x = target.x.raw;
        order.target_z = target.y.raw;
        if (online_->order(order) == CY_RESULT_OK) {
            ++orders_;
        }
    }
}

// --- The battle
// -----------------------------------------------------------------------------------

Battle::Battle(u64 seed, const BattleSpec& spec) noexcept
    : arena_(net_harness::allocator(), Name::intern("net.arena"),
             static_cast<f32>(kArenaCells * kCellMetres)),
      spec_(spec) {
    (void)bake_arena(arena_);
    net_ = std::make_unique<net_harness::MatchNetwork>(
        seed, [this](u32) -> std::unique_ptr<net_harness::MatchSimulation> {
            auto made = std::make_unique<BattlePeer>(arena_, spec_);
            peers_.push_back(made.get());
            return made;
        });
}

BattlePeer& Battle::peer(u32 index) noexcept {
    return *peers_[index];
}

bool Battle::open(u32 slots, net::MatchSettings settings) noexcept {
    settings.slot_count = slots;
    net_->add_host(settings);
    peer(0).bind(*net_->peer(0).match);
    for (u32 index = 1; index < slots; ++index) {
        const u32 added = net_->add_client();
        peer(added).bind(*net_->peer(added).match);
    }
    return net_->start() && net_->healthy();
}

u32 Battle::rejoin(u64 token) noexcept {
    const u32 added = net_->add_client(token);
    peer(added).bind(*net_->peer(added).match);
    return added;
}

Expected<u64, Error> Battle::offline_digest(Span<const net::MatchCommand> log,
                                            u64 ticks) const noexcept {
    LockstepConfig config;
    config.seed = 0xBA77'1E00ULL;
    LockstepSession alone(net_harness::allocator(), config);
    if (Status loaded = alone.load(arena_); !loaded) {
        return make_unexpected(loaded.error());
    }
    if (Status mustered = muster(alone, spec_); !mustered) {
        return make_unexpected(mustered.error());
    }
    usize cursor = 0;
    for (u64 tick = 0; tick < ticks; ++tick) {
        if (Status recorded = record_tick(alone, log, cursor, tick); !recorded) {
            return make_unexpected(recorded.error());
        }
        if (Status advanced = alone.advance(); !advanced) {
            return make_unexpected(advanced.error());
        }
    }
    return alone.digest();
}

}  // namespace cy::game_backend::online_battle
