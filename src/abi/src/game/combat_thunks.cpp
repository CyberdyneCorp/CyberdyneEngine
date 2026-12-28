// SPDX-License-Identifier: MIT
// The `combat_*` thunks of ABI 1.25 and 1.26: phases, null pointers, sizes and numbers. Openspec
// change `fight-in-an-authored-game`. Who fights is the backend's: cy/abi/game/combat.h.

#include <cy/abi/errors.h>
#include <cy/abi/game/combat.h>
#include <cy/abi/game/services.h>
#include <cy/abi/host.h>

#include <algorithm>
#include <cmath>

#include "thunks.h"

namespace cy::abi::game {
namespace {

/// The engine, the phase and the backend. Null `out` means the call was refused.
CyResult enter(CyEngine engine, u32 phases, const char* entry, CombatBackend*& out) noexcept {
    out = nullptr;
    if (engine == nullptr) {
        return report(CY_RESULT_INVALID_ARGUMENT, "engine is null");
    }
    if (const CyResult phase = require_phase(engine->game, phases, entry); phase != CY_RESULT_OK) {
        return phase;
    }
    if (engine->game.combat == nullptr) {
        return report(CY_RESULT_UNAVAILABLE, "nobody fights in what this engine plays");
    }
    out = engine->game.combat;
    return CY_RESULT_OK;
}

CyResult done(CyResult answered) noexcept {
    if (answered == CY_RESULT_OK) {
        clear_last_error();
    }
    return answered;
}

CyResult check_spec(const CyCombatSpec& spec) noexcept {
    const auto measure = [](float value) { return std::isfinite(value) && value >= 0.0F; };
    if (spec.health == 0U || !measure(spec.cooldown) || !measure(spec.range) ||
        !measure(spec.sight) || !measure(spec.height) || !measure(spec.projectile_speed) ||
        !measure(spec.projectile_arc) || !measure(spec.projectile_rise)) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "combat_arm: a spec has health, and numbers of zero or more");
    }
    if (spec.side == 0xFFFFFFFFU) {
        return report(CY_RESULT_INVALID_ARGUMENT, "combat_arm: 0xFFFFFFFF is nobody's side");
    }
    const bool stands = (spec.flags & CY_COMBAT_STRUCTURE) != 0U;
    if (stands && !std::ranges::all_of(spec.half_extents, [&measure](float value) {
            return measure(value) && value > 0.0F;
        })) {
        return report(CY_RESULT_INVALID_ARGUMENT, "combat_arm: a structure has extents");
    }
    return CY_RESULT_OK;
}

CyResult check_order(const CyCombatOrder& order) noexcept {
    if (order.kind > static_cast<u32>(CY_COMBAT_ORDER_HOLD)) {
        return report(CY_RESULT_INVALID_ARGUMENT, "combat_order: there is no such order");
    }
    if (!std::ranges::all_of(order.point, [](float value) { return std::isfinite(value); }) ||
        !std::isfinite(order.spacing) || order.spacing < 0.0F) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "combat_order: the point must be finite and the spacing not negative");
    }
    return CY_RESULT_OK;
}

}  // namespace

CyResult combat_arm(CyEngine engine, CyEntity entity, const CyCombatSpec* spec) {
    CombatBackend* backend = nullptr;
    if (const CyResult entered = enter(engine, kPhaseNone | kPhaseFixed, "combat_arm", backend);
        backend == nullptr) {
        return entered;
    }
    CyCombatSpec whole{};
    if (spec == nullptr || !read_sized(*spec, whole)) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "combat_arm: the spec is null or has a malformed struct_size");
    }
    if (const CyResult checked = check_spec(whole); checked != CY_RESULT_OK) {
        return checked;
    }
    return done(backend->arm(entity, whole));
}

CyResult combat_order(CyEngine engine, const CyEntity* entities, uint32_t count,
                      const CyCombatOrder* order) {
    CombatBackend* backend = nullptr;
    if (const CyResult entered = enter(engine, kPhaseFixed, "combat_order", backend);
        backend == nullptr) {
        return entered;
    }
    CyCombatOrder whole{};
    if (order == nullptr || !read_sized(*order, whole)) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "combat_order: the order is null or has a malformed struct_size");
    }
    if (entities == nullptr && count > 0U) {
        return report(CY_RESULT_INVALID_ARGUMENT, "combat_order: entities is null");
    }
    if (const CyResult checked = check_order(whole); checked != CY_RESULT_OK) {
        return checked;
    }
    return done(count == 0U ? CY_RESULT_OK : backend->order({entities, count}, whole));
}

CyResult combat_state(CyEngine engine, CyEntity entity, CyCombatState* out_state) {
    CombatBackend* backend = nullptr;
    if (const CyResult entered = enter(engine, kPhaseAny, "combat_state", backend);
        backend == nullptr) {
        return entered;
    }
    if (out_state == nullptr || agreed_size<CyCombatState>(out_state->struct_size) == 0U) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "combat_state: out_state is null or has a malformed struct_size");
    }
    CyCombatState state{};
    state.struct_size = static_cast<u32>(sizeof(CyCombatState));
    if (const CyResult answered = backend->state(entity, state); answered != CY_RESULT_OK) {
        return answered;
    }
    (void)write_sized(*out_state, state);
    return done(CY_RESULT_OK);
}

CyResult combat_set_health(CyEngine engine, CyEntity entity, uint32_t health) {
    CombatBackend* backend = nullptr;
    if (const CyResult entered =
            enter(engine, kPhaseNone | kPhaseFixed, "combat_set_health", backend);
        backend == nullptr) {
        return entered;
    }
    if (health == 0U) {
        return report(CY_RESULT_INVALID_ARGUMENT, "combat_set_health: only a blow brings one down");
    }
    return done(backend->set_health(entity, health));
}

CyResult combat_show_side(CyEngine engine, uint32_t side, uint32_t colour) {
    CombatBackend* backend = nullptr;
    if (const CyResult entered = enter(engine, kPhaseAny, "combat_show_side", backend);
        backend == nullptr) {
        return entered;
    }
    if (side == 0xFFFFFFFFU || colour > 0xFFFFFFU) {
        return report(CY_RESULT_INVALID_ARGUMENT,
                      "combat_show_side: 0xFFFFFFFF is nobody's side, and a colour is 0xRRGGBB");
    }
    return done(backend->show_side(side, colour));
}

}  // namespace cy::abi::game
