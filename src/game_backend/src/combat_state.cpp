// SPDX-License-Identifier: MIT
// What `CombatAdapter` knows, to bytes and back (state_archive.h). Openspec change
// `menu-and-saves`. Who is where, and this tick's blows, are found anew in every update.

#include <cy/game_backend/combat_backend.h>
#include <cy/game_backend/state_archive.h>

namespace cy::game_backend {

void CombatAdapter::keep(StateArchive& archive) noexcept {
    archive.list(
        fighters_, [] { return Fighter{}; },
        [&archive](Fighter& one) {
            Spec& spec = one.spec;
            archive(one.entity, one.number, spec.side, spec.health, spec.armour, spec.damage,
                    spec.cooldown, spec.cooldown_seconds, spec.range, spec.sight, spec.half_x,
                    spec.half_z, spec.height, spec.structure, spec.shot_speed, spec.shot_arc,
                    spec.shot_rise, spec.shot_look);
            State& state = one.state;
            archive(state.health, state.cooldown, state.kills, state.stance, state.target.entity,
                    state.engaged, state.chasing, state.struck);
            archive(one.position, one.radius, one.repath_at, one.beyond.entity, one.beyond_until,
                    one.diverted, one.under_way, one.ordered, one.spacing);
        });
    archive.list(
        shots_, [] { return Shot{}; },
        [&archive](Shot& shot) {
            archive(shot.number, shot.from, shot.at, shot.damage, shot.speed, shot.arc, shot.look,
                    shot.from_place, shot.place, shot.aim, shot.flown);
        });
    archive(shot_, armed_, widest_);
}

}  // namespace cy::game_backend
