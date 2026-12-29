// SPDX-License-Identifier: MIT
// The `combat_*` thunks of ABI 1.25 and 1.26 against a fake backend: the phases, UNAVAILABLE with
// nobody bound, the null, size and number checks, and what reaches the backend. Who fights whom is
// the adapter's, and integration.game_backend_combat tests that.

#include <cy/abi/cy_abi.h>
#include <cy/abi/errors.h>
#include <cy/abi/game/combat.h>
#include <cy/abi/game/services.h>
#include <cy/abi/host.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <cstddef>
#include <limits>

namespace {

using cy::u32;
using cy::abi::game::PhaseScope;

const CyInterface& table() noexcept {
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    return *iface;
}

constexpr CyEntity kArcher = 7;

/// One armed entity, and what was asked of it.
class FakeCombat final : public cy::abi::game::CombatBackend {
public:
    u32 calls = 0;
    u32 ordered = 0;
    CyCombatSpec last_spec{};
    CyCombatOrder last_order{};
    u32 last_health = 0;
    u32 shown_side = 0;
    u32 shown_colour = 0;

    CyResult arm(CyEntity entity, const CyCombatSpec& spec) noexcept override {
        ++calls;
        last_spec = spec;
        return known(entity);
    }
    CyResult order(cy::Span<const CyEntity> entities,
                   const CyCombatOrder& order) noexcept override {
        ++calls;
        ordered = static_cast<u32>(entities.size());
        last_order = order;
        return known(entities[0]);
    }
    CyResult state(CyEntity entity, CyCombatState& out_state) const noexcept override {
        out_state.flags = CY_COMBAT_ALIVE | CY_COMBAT_STRUCK;
        out_state.health = 35;
        out_state.target = 9;
        return known(entity);
    }
    CyResult set_health(CyEntity entity, u32 health) noexcept override {
        ++calls;
        last_health = health;
        return known(entity);
    }
    CyResult show_side(u32 side, u32 colour) noexcept override {
        ++calls;
        shown_side = side;
        shown_colour = colour;
        return CY_RESULT_OK;
    }

private:
    static CyResult known(CyEntity entity) noexcept {
        return entity == kArcher ? CY_RESULT_OK : cy::abi::report(CY_RESULT_NOT_FOUND, "not armed");
    }
};

struct CombatHost {
    cy::abi::Host host{cy::system_allocator(cy::MemoryDomain::Scripting)};
    FakeCombat combat;
    CombatHost() { host.game.combat = &combat; }
};

CyCombatSpec archer() noexcept {
    CyCombatSpec spec{};
    spec.struct_size = sizeof(spec);
    spec.side = 1;
    spec.health = 40;
    spec.damage = 6;
    spec.cooldown = 1.5F;
    spec.range = 9.0F;
    spec.sight = 11.0F;
    return spec;
}

CyCombatOrder order_of(CyCombatOrderKind kind) noexcept {
    CyCombatOrder order{};
    order.struct_size = sizeof(order);
    order.kind = static_cast<u32>(kind);
    return order;
}

}  // namespace

CY_TEST_CASE("combat: arming is configuration or the simulation's, orders the simulation's alone") {
    CombatHost fixture;
    CyEngine engine = &fixture.host;
    const CyCombatSpec spec = archer();
    const CyCombatOrder hold = order_of(CY_COMBAT_ORDER_HOLD);
    CyCombatState state{};
    state.struct_size = sizeof(state);
    CY_CHECK_EQ(table().combat_arm(engine, kArcher, &spec), CY_RESULT_OK);
    CY_CHECK_EQ(table().combat_order(engine, &kArcher, 1U, &hold), CY_RESULT_PERMISSION_DENIED);
    CY_CHECK_EQ(table().combat_state(engine, kArcher, &state), CY_RESULT_OK);
    {
        const PhaseScope fixed(fixture.host.game.clock, CY_PHASE_FIXED_UPDATE);
        CY_CHECK_EQ(table().combat_arm(engine, kArcher, &spec), CY_RESULT_OK);
        CY_CHECK_EQ(table().combat_order(engine, &kArcher, 1U, &hold), CY_RESULT_OK);
        CY_CHECK_EQ(table().combat_state(engine, kArcher, &state), CY_RESULT_OK);
    }
    {
        const PhaseScope frame(fixture.host.game.clock, CY_PHASE_FRAME_UPDATE);
        CY_CHECK_EQ(table().combat_arm(engine, kArcher, &spec), CY_RESULT_PERMISSION_DENIED);
        CY_CHECK_EQ(table().combat_order(engine, &kArcher, 1U, &hold), CY_RESULT_PERMISSION_DENIED);
        CY_CHECK_EQ(table().combat_state(engine, kArcher, &state), CY_RESULT_OK);
    }
    CY_CHECK_EQ(fixture.combat.last_spec.health, 40U);
    CY_CHECK_EQ(fixture.combat.last_order.kind, static_cast<u32>(CY_COMBAT_ORDER_HOLD));
    CY_CHECK_EQ(state.health, 35U);
    CY_CHECK_EQ(state.target, 9U);
    CY_CHECK_EQ(table().combat_state(engine, 8U, &state), CY_RESULT_NOT_FOUND);

    fixture.host.game.combat = nullptr;
    CY_CHECK_EQ(table().combat_arm(engine, kArcher, &spec), CY_RESULT_UNAVAILABLE);
    CY_CHECK_EQ(table().combat_state(engine, kArcher, &state), CY_RESULT_UNAVAILABLE);
    CY_CHECK_EQ(table().combat_arm(nullptr, kArcher, &spec), CY_RESULT_INVALID_ARGUMENT);
    cy::abi::clear_last_error();
}

CY_TEST_CASE("combat: a spec without sense reaches nobody") {
    CombatHost fixture;
    CyEngine engine = &fixture.host;
    const auto refused = [&](const auto& spoil) {
        CyCombatSpec spec = archer();
        spoil(spec);
        CY_CHECK_EQ(table().combat_arm(engine, kArcher, &spec), CY_RESULT_INVALID_ARGUMENT);
    };
    CY_CHECK_EQ(table().combat_arm(engine, kArcher, nullptr), CY_RESULT_INVALID_ARGUMENT);
    refused([](CyCombatSpec& spec) { spec.struct_size = 2; });
    refused([](CyCombatSpec& spec) { spec.health = 0; });
    refused([](CyCombatSpec& spec) { spec.side = 0xFFFFFFFFU; });
    refused([](CyCombatSpec& spec) { spec.range = -1.0F; });
    refused([](CyCombatSpec& spec) { spec.sight = std::numeric_limits<float>::infinity(); });
    refused([](CyCombatSpec& spec) { spec.cooldown = std::numeric_limits<float>::quiet_NaN(); });
    refused([](CyCombatSpec& spec) { spec.flags = CY_COMBAT_STRUCTURE; });
    refused([](CyCombatSpec& spec) { spec.height = -1.0F; });
    refused([](CyCombatSpec& spec) { spec.projectile_speed = -1.0F; });
    refused([](CyCombatSpec& spec) { spec.projectile_arc = -0.1F; });
    refused(
        [](CyCombatSpec& spec) { spec.projectile_rise = std::numeric_limits<float>::infinity(); });
    CY_CHECK_EQ(fixture.combat.calls, 0U);

    CyCombatSpec tower = archer();
    tower.flags = CY_COMBAT_STRUCTURE;
    tower.half_extents[0] = 2.0F;
    tower.half_extents[1] = 1.5F;
    CY_CHECK_EQ(table().combat_arm(engine, kArcher, &tower), CY_RESULT_OK);
    cy::abi::clear_last_error();
}

CY_TEST_CASE("combat: an order without sense reaches nobody, and one for nobody is fine") {
    CombatHost fixture;
    CyEngine engine = &fixture.host;
    const PhaseScope fixed(fixture.host.game.clock, CY_PHASE_FIXED_UPDATE);
    const auto refused = [&](const auto& spoil) {
        CyCombatOrder order = order_of(CY_COMBAT_ORDER_ATTACK_MOVE);
        spoil(order);
        CY_CHECK_EQ(table().combat_order(engine, &kArcher, 1U, &order), CY_RESULT_INVALID_ARGUMENT);
    };
    refused([](CyCombatOrder& order) { order.struct_size = 1; });
    refused([](CyCombatOrder& order) { order.kind = 5; });
    refused([](CyCombatOrder& order) { order.point[2] = std::numeric_limits<float>::infinity(); });
    refused([](CyCombatOrder& order) { order.spacing = -0.5F; });
    const CyCombatOrder order = order_of(CY_COMBAT_ORDER_MOVE);
    CY_CHECK_EQ(table().combat_order(engine, nullptr, 1U, &order), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().combat_order(engine, &kArcher, 1U, nullptr), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().combat_order(engine, nullptr, 0U, &order), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.combat.calls, 0U);
    CY_CHECK_EQ(table().combat_order(engine, &kArcher, 1U, &order), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.combat.ordered, 1U);

    CyCombatState state{};
    state.struct_size = 1;
    CY_CHECK_EQ(table().combat_state(engine, kArcher, nullptr), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().combat_state(engine, kArcher, &state), CY_RESULT_INVALID_ARGUMENT);
    // A caller compiled against a shorter struct gets what it has room for.
    state.struct_size = offsetof(CyCombatState, target);
    CY_CHECK_EQ(table().combat_state(engine, kArcher, &state), CY_RESULT_OK);
    CY_CHECK_EQ(state.health, 35U);
    CY_CHECK_EQ(state.target, CY_ENTITY_NULL);
    cy::abi::clear_last_error();
}

CY_TEST_CASE("combat: a module of 1.25 arms with the shorter spec, and shoots nothing that flies") {
    CombatHost fixture;
    CyCombatSpec spec = archer();
    spec.struct_size = offsetof(CyCombatSpec, height);
    spec.height = 3.0F;
    spec.projectile_speed = 20.0F;
    spec.projectile = 11U;
    CY_CHECK_EQ(table().combat_arm(&fixture.host, kArcher, &spec), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.combat.last_spec.health, 40U);
    CY_CHECK_EQ(fixture.combat.last_spec.height, 0.0F);
    CY_CHECK_EQ(fixture.combat.last_spec.projectile_speed, 0.0F);
    CY_CHECK_EQ(fixture.combat.last_spec.projectile, CY_ENTITY_NULL);
}

CY_TEST_CASE("combat: health is the simulation's to give, and never none; a bar is any phase's") {
    CombatHost fixture;
    CyEngine engine = &fixture.host;
    CY_CHECK_EQ(table().combat_set_health(engine, kArcher, 12U), CY_RESULT_OK);
    CY_CHECK_EQ(fixture.combat.last_health, 12U);
    CY_CHECK_EQ(table().combat_set_health(engine, 8U, 12U), CY_RESULT_NOT_FOUND);
    CY_CHECK_EQ(table().combat_set_health(engine, kArcher, 0U), CY_RESULT_INVALID_ARGUMENT);
    {
        const PhaseScope frame(fixture.host.game.clock, CY_PHASE_FRAME_UPDATE);
        CY_CHECK_EQ(table().combat_set_health(engine, kArcher, 12U), CY_RESULT_PERMISSION_DENIED);
        CY_CHECK_EQ(table().combat_show_side(engine, 1U, 0xD0402CU), CY_RESULT_OK);
    }
    CY_CHECK_EQ(fixture.combat.shown_side, 1U);
    CY_CHECK_EQ(fixture.combat.shown_colour, 0xD0402CU);
    CY_CHECK_EQ(table().combat_show_side(engine, 0xFFFFFFFFU, 0U), CY_RESULT_INVALID_ARGUMENT);
    CY_CHECK_EQ(table().combat_show_side(engine, 1U, 0x1000000U), CY_RESULT_INVALID_ARGUMENT);
    fixture.host.game.combat = nullptr;
    CY_CHECK_EQ(table().combat_set_health(engine, kArcher, 1U), CY_RESULT_UNAVAILABLE);
    CY_CHECK_EQ(table().combat_show_side(engine, 1U, 0U), CY_RESULT_UNAVAILABLE);
    cy::abi::clear_last_error();
}
