// SPDX-License-Identifier: MIT
// Behaviours that make and destroy others from inside their own callbacks, which is what a game
// that trains soldiers does: `BehaviourRuntime`'s dispatch over a set that changes under it.

#include <cy/abi/cy_abi.h>
#include <cy/abi/host.h>
#include <cy/abi/module.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <array>

namespace {

using cy::u32;
using cy::u64;

cy::Allocator& dispatch_allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Scripting);
}

constexpr u32 kMost = 512;

/// A behaviour that counts its steps. The first to step makes `g_litter` others and destroys
/// `g_eaten`.
struct Counter {
    CyEntity entity = CY_ENTITY_NULL;
    u32 steps = 0;
};

std::array<Counter, kMost> g_counters{};
u32 g_made = 0;
u32 g_litter = 0;
/// The slot that goes with it.
u32 g_eaten = 0;
cy::abi::BehaviourRuntime* g_runtime = nullptr;

extern "C" CyInstance counter_create(CyEngine, CyEntity entity, void*) {
    if (g_made == kMost) {
        return nullptr;
    }
    g_counters[g_made] = Counter{entity, 0};
    return &g_counters[g_made++];
}
extern "C" void counter_destroy(CyInstance, void*) {}
extern "C" void counter_step(CyInstance instance, float, void*) {
    auto* self = static_cast<Counter*>(instance);
    ++self->steps;
    const u32 litter = g_litter;
    g_litter = 0;
    for (u32 index = 0; index < litter; ++index) {
        CY_REQUIRE(g_runtime->create("Counter", 100U + index).has_value());
    }
    if (litter > 0U && g_eaten > 0U) {
        CY_REQUIRE(g_runtime->destroy(g_eaten).has_value());
    }
}

struct Pen {
    cy::abi::Host host{dispatch_allocator()};
    cy::abi::BehaviourRuntime runtime{dispatch_allocator(), host};

    Pen() {
        CyBehaviourVTable vtable{};
        vtable.struct_size = sizeof(vtable);
        vtable.create = &counter_create;
        vtable.destroy = &counter_destroy;
        vtable.fixed_update = &counter_step;
        CY_REQUIRE(host.register_behaviour("Counter", vtable).has_value());
        g_counters = {};
        g_made = 0;
        g_litter = 0;
        g_eaten = 0;
        g_runtime = &runtime;
    }
};

}  // namespace

CY_TEST_CASE("a behaviour makes others from its own step, and they take part from the next") {
    // REGRESSION. The dispatch walked the instances by pointer while the callback grew the array:
    // everybody after the one that made them was read from memory that had been given back.
    Pen pen;
    for (CyEntity entity = 1; entity <= 3; ++entity) {
        CY_REQUIRE(pen.runtime.create("Counter", entity).has_value());
    }
    // The third goes after the array has moved: in the old one it was still there to be stepped.
    g_litter = 300;
    g_eaten = 2;
    pen.runtime.fixed_update(0.1F);
    CY_REQUIRE_EQ(g_made, 303U);
    for (u32 index = 0; index < 303U; ++index) {
        CY_REQUIRE_EQ(g_counters[index].steps, index < 2U ? 1U : 0U);
    }
    pen.runtime.fixed_update(0.1F);
    for (u32 index = 0; index < 303U; ++index) {
        CY_REQUIRE_EQ(g_counters[index].steps, index < 2U ? 2U : (index == 2U ? 0U : 1U));
    }
}

CY_TEST_CASE("the slot of a behaviour that is gone goes to the next, which waits its turn") {
    // REGRESSION. Every behaviour there had ever been kept a slot, and every step walked them all.
    Pen pen;
    CY_REQUIRE(pen.runtime.create("Counter", 1).has_value());
    const auto second = pen.runtime.create("Counter", 2);
    const auto third = pen.runtime.create("Counter", 3);
    CY_REQUIRE(second.has_value());
    CY_REQUIRE(third.has_value());
    CY_REQUIRE(pen.runtime.destroy(*third).has_value());
    CY_CHECK_FALSE(pen.runtime.destroy(*third).has_value());
    g_litter = 1;
    pen.runtime.fixed_update(0.1F);
    // Made in the third slot by the first, before the dispatch came to it: not its turn yet.
    CY_REQUIRE_EQ(g_made, 4U);
    CY_CHECK_EQ(g_counters[3].steps, 0U);
    CY_REQUIRE(pen.runtime.instance(*third) != nullptr);
    CY_CHECK_EQ(pen.runtime.instance(*third)->entity, CyEntity{100});
    pen.runtime.fixed_update(0.1F);
    CY_CHECK_EQ(g_counters[3].steps, 1U);
    CY_CHECK_EQ(pen.runtime.live_instances(), 3U);
    for (u32 round = 0; round < 100U; ++round) {
        const auto slot = pen.runtime.create("Counter", 9);
        CY_REQUIRE(slot.has_value());
        CY_REQUIRE(*slot <= 3U);
        CY_REQUIRE(pen.runtime.destroy(*slot).has_value());
    }
}
