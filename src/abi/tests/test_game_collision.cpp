// SPDX-License-Identifier: MIT
// ABI 1.21's collision callback through `BehaviourRuntime::collision`. Where the records come from
// — the physics bridge's channel, one record per contact, two callbacks per record — is
// integration.game_backend_collisions.

#include <cy/abi/cy_abi.h>
#include <cy/abi/host.h>
#include <cy/abi/module.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <cstddef>

namespace {

using cy::u32;

cy::Allocator& collision_allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Scripting);
}

CyCollisionEvent g_hits[4] = {};
u32 g_hit_count = 0;
CyPhase g_hit_phase = CY_PHASE_NONE;
cy::abi::Host* g_collision_host = nullptr;

extern "C" CyInstance collision_probe_create(CyEngine, CyEntity, void*) {
    static int instance = 0;
    return &instance;
}
extern "C" void collision_probe_destroy(CyInstance, void*) {}
extern "C" void collision_probe_hit(CyInstance, const CyCollisionEvent* event, void*) {
    if (g_hit_count < 4U) {
        g_hits[g_hit_count++] = *event;
    }
    g_hit_phase = g_collision_host != nullptr ? g_collision_host->game.clock.phase : CY_PHASE_NONE;
}

CyBehaviourVTable collision_vtable() noexcept {
    CyBehaviourVTable vtable{};
    vtable.struct_size = sizeof(vtable);
    vtable.create = &collision_probe_create;
    vtable.destroy = &collision_probe_destroy;
    vtable.collision = &collision_probe_hit;
    return vtable;
}

CyCollisionEvent hit(CyEntity self, CyEntity other) noexcept {
    CyCollisionEvent event{};
    event.struct_size = sizeof(event);
    event.phase = CY_COLLISION_ENTER;
    event.entity = self;
    event.other = other;
    event.point_count = 1;
    event.normal[1] = 1.0F;
    event.impulse = 3.5F;
    return event;
}

}  // namespace

CY_TEST_CASE(
    "the 1.21 vtable appends collision after every 1.6 entry, and 1.22's exports after it") {
    CY_CHECK_EQ(offsetof(CyBehaviourVTable, ui_event) + sizeof(void*),
                offsetof(CyBehaviourVTable, collision));
    CY_CHECK_EQ(offsetof(CyBehaviourVTable, collision) + sizeof(void*),
                offsetof(CyBehaviourVTable, export_count));
    CY_CHECK_EQ(offsetof(CyBehaviourVTable, set_export) + sizeof(void*), sizeof(CyBehaviourVTable));
}

CY_TEST_CASE("a collision reaches the behaviours on its own entity, in the fixed-update phase") {
    cy::abi::Host host(collision_allocator());
    g_collision_host = &host;
    cy::abi::BehaviourRuntime runtime(collision_allocator(), host);
    g_hit_count = 0;
    CY_REQUIRE(host.register_behaviour("Crate", collision_vtable()).has_value());
    CY_REQUIRE(runtime.create("Crate", 7).has_value());
    CY_REQUIRE(runtime.create("Crate", 8).has_value());

    CY_CHECK_EQ(runtime.collision(hit(7, 8)), 1U);
    CY_REQUIRE_EQ(g_hit_count, 1U);
    CY_CHECK_EQ(g_hits[0].entity, 7U);
    CY_CHECK_EQ(g_hits[0].other, 8U);
    CY_CHECK_EQ(g_hits[0].impulse, 3.5F);
    CY_CHECK_EQ(g_hit_phase, CY_PHASE_FIXED_UPDATE);
    CY_CHECK_EQ(host.game.clock.phase, CY_PHASE_NONE);

    // Nobody is on entity 9: dropped, not handed to whoever is first.
    CY_CHECK_EQ(runtime.collision(hit(9, 7)), 0U);
    CY_CHECK_EQ(g_hit_count, 1U);
    g_collision_host = nullptr;
}

CY_TEST_CASE("a module compiled before 1.21 takes no collision, and is not read past its vtable") {
    cy::abi::Host host(collision_allocator());
    cy::abi::BehaviourRuntime runtime(collision_allocator(), host);
    g_hit_count = 0;
    // A 1.20 vtable ends at `ui_event`. The bytes after it are garbage the engine must not read.
    CyBehaviourVTable old = collision_vtable();
    old.struct_size = static_cast<uint32_t>(offsetof(CyBehaviourVTable, collision));
    CY_REQUIRE(host.register_behaviour("Old", old).has_value());
    CY_REQUIRE(runtime.create("Old", 7).has_value());
    CY_CHECK_EQ(runtime.collision(hit(7, 8)), 0U);
    CY_CHECK_EQ(g_hit_count, 0U);
}
