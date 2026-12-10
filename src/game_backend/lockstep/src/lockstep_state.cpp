// SPDX-License-Identifier: MIT
// A lockstep session's state as a tree of integer leaves, for the online match's hierarchical
// hash, and the one fault a test injects into a single peer. Issue #82, online lockstep.
//
// THE TREE IS THE STATE HASH, SPELLED OUT. Every quantity `compute_state_hash()` folds is a leaf
// here, under the unit, structure or projectile it belongs to, so two peers whose hashes disagree
// disagree in a leaf of this tree — and the descent names it: `unit 7 / combat / health`.
//
//   lockstep
//     session        tick, events, projectiles
//     units          one entity a unit
//       motion       entity, active, x, z, height, vx, vz, heading, polygon
//       path         cursor, length, moving
//       combat       armed .. diverted                      (when the session fights)
//     structures     one entity a structure: health         (when the session fights)
//     projectiles    one entity a projectile in flight      (when the session fights)
#include <cy/game_backend/lockstep_session.h>

#include <initializer_list>

namespace cy::game_backend {
namespace {

using Level = LockstepStateLevel;

struct Leaf {
    u64 id;
    const char* name;
    i64 value;
};

[[nodiscard]] Status leaves(LockstepStateVisitor& visitor,
                            std::initializer_list<Leaf> values) noexcept {
    for (const Leaf& leaf : values) {
        if (Status written = visitor.field(leaf.id, leaf.name, leaf.value); !written) {
            return written;
        }
    }
    return ok();
}

/// A component node and its leaves.
[[nodiscard]] Status component(LockstepStateVisitor& visitor, u64 id, const char* name,
                               std::initializer_list<Leaf> values) noexcept {
    if (Status begun = visitor.begin(Level::Component, id, name); !begun) {
        return begun;
    }
    if (Status written = leaves(visitor, values); !written) {
        return written;
    }
    return visitor.end();
}

[[nodiscard]] i64 flag(bool value) noexcept {
    return value ? 1 : 0;
}

}  // namespace

Status LockstepSession::describe_state(LockstepStateVisitor& visitor) const noexcept {
    if (Status begun = visitor.begin(Level::World, 0, "lockstep"); !begun) {
        return begun;
    }
    if (Status begun = visitor.begin(Level::Subsystem, 1, "session"); !begun) {
        return begun;
    }
    if (Status written = leaves(visitor, {{1, "tick", static_cast<i64>(tick_)},
                                          {2, "events", static_cast<i64>(next_event_)},
                                          {3, "projectiles", static_cast<i64>(next_projectile_)}});
        !written) {
        return written;
    }
    if (Status closed = visitor.end(); !closed) {
        return closed;
    }
    if (Status begun = visitor.begin(Level::Subsystem, 2, "units"); !begun) {
        return begun;
    }
    for (u32 unit = 0; unit < mover_.size(); ++unit) {
        if (Status described = describe_unit(visitor, unit); !described) {
            return described;
        }
    }
    if (Status closed = visitor.end(); !closed) {
        return closed;
    }
    if (combat_) {
        if (Status described = describe_structures(visitor); !described) {
            return described;
        }
        if (Status described = describe_projectiles(visitor); !described) {
            return described;
        }
    }
    return visitor.end();
}

Status LockstepSession::describe_unit(LockstepStateVisitor& visitor, u32 unit) const noexcept {
    if (Status begun = visitor.begin(Level::Entity, unit, "unit"); !begun) {
        return begun;
    }
    const FixedVec2 position = mover_.position(unit);
    const FixedVec2 velocity = mover_.velocity(unit);
    if (Status written = component(visitor, 1, "motion",
                                   {{1, "entity", static_cast<i64>(mover_.entity(unit))},
                                    {2, "active", flag(mover_.active(unit))},
                                    {3, "x", position.x.raw},
                                    {4, "z", position.y.raw},
                                    {5, "height", mover_.height(unit).raw},
                                    {6, "vx", velocity.x.raw},
                                    {7, "vz", velocity.y.raw},
                                    {8, "heading", static_cast<i64>(mover_.heading(unit).raw)},
                                    {9, "polygon", static_cast<i64>(mover_.poly(unit))}});
        !written) {
        return written;
    }
    if (Status written = component(visitor, 2, "path",
                                   {{1, "cursor", static_cast<i64>(cursors_[unit])},
                                    {2, "length", static_cast<i64>(paths_[unit].size())},
                                    {3, "moving", static_cast<i64>(moving_[unit])}});
        !written) {
        return written;
    }
    if (combat_) {
        if (Status written = describe_combatant(visitor, combatants_[unit]); !written) {
            return written;
        }
    }
    return visitor.end();
}

Status LockstepSession::describe_combatant(LockstepStateVisitor& visitor,
                                           const Combatant& fighter) noexcept {
    const LockstepCombatantState& state = fighter.state;
    return component(visitor, 3, "combat",
                     {{1, "armed", flag(state.armed)},
                      {2, "alive", flag(state.alive)},
                      {3, "engaged", flag(state.engaged)},
                      {4, "chasing", flag(state.chasing)},
                      {5, "health", static_cast<i64>(state.health)},
                      {6, "cooldown", static_cast<i64>(state.cooldown)},
                      {7, "kills", static_cast<i64>(state.kills)},
                      {8, "stance", static_cast<i64>(state.stance)},
                      {9, "target_kind", static_cast<i64>(state.target.kind)},
                      {10, "target", static_cast<i64>(state.target.index)},
                      {11, "destination_x", fighter.destination.x.raw},
                      {12, "destination_z", fighter.destination.y.raw},
                      {13, "repath_at", static_cast<i64>(fighter.repath_at)},
                      {14, "diverted", flag(fighter.diverted)}});
}

Status LockstepSession::describe_structures(LockstepStateVisitor& visitor) const noexcept {
    if (Status begun = visitor.begin(Level::Subsystem, 3, "structures"); !begun) {
        return begun;
    }
    for (u32 index = 0; index < structures_.size(); ++index) {
        if (Status begun = visitor.begin(Level::Entity, index, "structure"); !begun) {
            return begun;
        }
        if (Status written =
                component(visitor, 1, "structure",
                          {{1, "health", static_cast<i64>(structures_[index].health)}});
            !written) {
            return written;
        }
        if (Status closed = visitor.end(); !closed) {
            return closed;
        }
    }
    return visitor.end();
}

Status LockstepSession::describe_projectiles(LockstepStateVisitor& visitor) const noexcept {
    if (Status begun = visitor.begin(Level::Subsystem, 4, "projectiles"); !begun) {
        return begun;
    }
    for (const LockstepProjectile& shot : projectiles_.span()) {
        if (Status begun = visitor.begin(Level::Entity, shot.id, "projectile"); !begun) {
            return begun;
        }
        if (Status written = component(visitor, 1, "flight",
                                       {{1, "shooter", static_cast<i64>(shot.shooter)},
                                        {2, "target_kind", static_cast<i64>(shot.target.kind)},
                                        {3, "target", static_cast<i64>(shot.target.index)},
                                        {4, "x", shot.position.x.raw},
                                        {5, "z", shot.position.y.raw},
                                        {6, "aim_x", shot.aim.x.raw},
                                        {7, "aim_z", shot.aim.y.raw}});
            !written) {
            return written;
        }
        if (Status closed = visitor.end(); !closed) {
            return closed;
        }
    }
    return visitor.end();
}

Status LockstepSession::inject_fault(const LockstepFault& fault) noexcept {
    if (fault.unit >= combatants_.size()) {
        return fail(ErrorCode::NotFound, "lockstep: no unit was enlisted at that index");
    }
    LockstepCombatantState& state = combatants_[fault.unit].state;
    if (!state.armed) {
        return fail(ErrorCode::InvalidArgument, "lockstep: a fault is injected into an armed unit");
    }
    const i64 health = static_cast<i64>(state.health) + fault.health;
    state.health = static_cast<u32>(health < 1 ? 1 : health);
    state_hash_ = compute_state_hash();
    return ok();
}

}  // namespace cy::game_backend
