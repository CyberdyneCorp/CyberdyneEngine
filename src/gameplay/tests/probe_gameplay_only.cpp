// SPDX-License-Identifier: MIT
// A game that uses the gameplay framework, and — compiled with CY_PROBE_WITH_ABILITIES — the same
// game with the ability module added. `gameplay-framework`, "Scope and extension": "A game without
// abilities pays nothing: when a project does not use the ability module, no ability code or data
// SHALL be present in its build."
//
// unit.gameplay_without_abilities reads both executables' symbols: the first must carry none in
// `cy::gameplay::abilities`, the second must carry some — the control that proves the reader can
// see an ability symbol when one is there, so the first answer is not an empty read.

#include <cy/core/memory/system_allocator.h>
#include <cy/gameplay/command.h>
#include <cy/gameplay/context.h>
#include <cy/gameplay/control.h>
#include <cy/gameplay/lifecycle.h>

#ifdef CY_PROBE_WITH_ABILITIES
#    include <cy/gameplay/abilities/abilities.h>
#endif

#include <cstdio>

int main() {
    using namespace cy;
    using namespace cy::gameplay;
    Allocator& memory = system_allocator(MemoryDomain::World);

    GameSession session(memory, 7);
    ControlRegistry control(memory);
    CommandStream commands(memory, control);
    Lifecycle lifecycle(memory);
    const auto player =
        session.add_participant(ParticipantKind::LocalHuman, Name::intern("probe"), 1, 0);
    if (!player) {
        return 1;
    }
    CommandDeclaration move;
    move.name = Name::intern("Move");
    move.stable_id = 1;
    move.channel = channels::movement();
    if (!commands.declare(move)) {
        return 1;
    }
    GameplayContext context;
    context.session = &session;
    context.services = &session.services();
    context.commands = &commands;
    commands.commit(context, 1);
    u32 used = commands.type_count() + session.participant_count() + lifecycle.pending();

#ifdef CY_PROBE_WITH_ABILITIES
    // Called through a volatile pointer, so a Shipping link's LTO can neither inline the lookup
    // nor fold it away on an empty registry: the control must carry ability code in every
    // configuration, or the check has nothing to tell its absence from.
    abilities::AbilityRegistry registry(memory);
    using Find = abilities::AbilityId (abilities::AbilityRegistry::*)(u32) const noexcept;
    volatile Find find = &abilities::AbilityRegistry::find;
    used += (registry.*find)(42) == abilities::kInvalidAbility ? 1U : 0U;
#endif

    std::printf("gameplay probe: %u\n", used);
    return 0;
}
