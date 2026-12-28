// SPDX-License-Identifier: MIT
#pragma once
// The rules of combat between units, written once: what a unit does about its enemies in a tick, whom
// it picks, and what a hit deals. Openspec change `fight-in-an-authored-game`.
//
// Two games fight by them. The lockstep session does over fixed point (cy/game_backend/
// lockstep_combat.h), and an authored game over the crowd's agents (cy/game_backend/
// combat_backend.h). What differs between them, where everybody is and how one gets there, is a
// `Field` that each brings. What a unit decides is here.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>

#include <algorithm>
#include <concepts>

namespace cy::gameplay::combat {

/// What a unit is doing, as far as fighting goes.
enum class Stance : u32 {
    /// Standing: it fights what comes within its sight.
    Idle = 0,
    /// Going where it was sent, ignoring enemies until it arrives.
    Move = 1,
    /// Going where it was sent, fighting what it meets on the way.
    AttackMove = 2,
    /// Attacking the one target it was given, wherever it goes, until it falls.
    Attack = 3,
    /// Standing where it is whatever happens: it fights what comes within its range.
    Hold = 4,
};

/// Ticks between two ways a chasing unit takes to its moving target.
inline constexpr u32 kChaseRepathTicks = 15;

/// What a hit of `damage` takes from `health` through `armour`: at least one point, and at most what
/// is left.
[[nodiscard]] constexpr u32 taken(u32 damage, u32 armour, u32 health) noexcept {
    return std::min(damage > armour ? damage - armour : 1U, health);
}

/// The nearest of the candidates considered, within a reach. Of two as near the one considered first
/// is kept, so whoever asks considers them in an order that is the same in every run.
template <class Target, class Distance>
class Nearest {
public:
    explicit constexpr Nearest(Distance within) noexcept : distance_(within) {}

    constexpr void consider(const Target& candidate, Distance distance) noexcept {
        if (distance < distance_ || (!best_.some() && distance == distance_)) {
            best_ = candidate;
            distance_ = distance;
        }
    }
    [[nodiscard]] constexpr const Target& best() const noexcept { return best_; }

private:
    Target best_{};
    Distance distance_;
};

/// The world as one unit sees it. `within_range` and `acquire` measure between footprints.
template <class Field, class Target>
concept CombatField = requires(Field& field, const Target& target) {
    /// The target is there to be fought.
    { field.standing(target) } -> std::same_as<bool>;
    { field.within_range(target) } -> std::same_as<bool>;
    /// Whom the unit picks for itself: within its sight, or only within its range.
    { field.acquire(bool{}) } -> std::same_as<Target>;
    /// Stand here.
    { field.halt() } -> std::same_as<void>;
    /// Take a way to the target, or a new one.
    { field.chase(target) } -> std::same_as<Status>;
    /// Take up the way it was on before it met somebody.
    { field.go_on() } -> std::same_as<Status>;
    /// Strike or shoot. The unit's cooldown has begun.
    { field.fire(target) } -> std::same_as<Status>;
};

/// One tick of one unit that is armed and alive.
///
/// `Fighter` has a `state` with `cooldown`, `stance`, `target`, `engaged` and `chasing`, a
/// `spec.cooldown` in ticks, `repath_at`, and `diverted`: it left its way to fight, and once it has
/// nothing to fight it takes that up again.
template <class Fighter, class Field>
    requires CombatField<Field, decltype(Fighter::state.target)>
[[nodiscard]] Status think(Fighter& fighter, Field& field, u64 tick) noexcept {
    using Target = decltype(Fighter::state.target);
    auto& state = fighter.state;
    state.cooldown = state.cooldown > 0 ? state.cooldown - 1U : 0U;
    state.engaged = false;
    if (!field.standing(state.target)) {
        const bool lost_named = state.stance == Stance::Attack && state.target.some();
        state.target = Target{};
        if (lost_named) {
            state.stance = Stance::Idle;
        }
    }
    const bool holds = state.stance == Stance::Hold;
    if (holds && state.target.some() && !field.within_range(state.target)) {
        state.target = Target{};
    }
    // A unit on a plain move ignores enemies; every other stance looks for one.
    if (!state.target.some() && state.stance != Stance::Move) {
        state.target = field.acquire(holds);
    }
    if (!state.target.some()) {
        if (!fighter.diverted) {
            return ok();
        }
        // Whatever it stopped for or chased fell or got away: an attack-move takes up its way again,
        // anything else stands where it is.
        fighter.diverted = false;
        state.chasing = false;
        if (state.stance == Stance::AttackMove) {
            return field.go_on();
        }
        field.halt();
        return ok();
    }
    fighter.diverted = true;
    if (field.within_range(state.target)) {
        field.halt();
        state.chasing = false;
        state.engaged = true;
        if (state.cooldown > 0) {
            return ok();
        }
        state.cooldown = fighter.spec.cooldown;
        return field.fire(state.target);
    }
    if (!state.chasing || tick >= fighter.repath_at) {
        state.chasing = true;
        fighter.repath_at = tick + kChaseRepathTicks;
        return field.chase(state.target);
    }
    return ok();
}

}  // namespace cy::gameplay::combat
