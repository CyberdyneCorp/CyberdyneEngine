// SPDX-License-Identifier: MIT
#pragma once
// cy/game_backend/collision_dispatch.h — behaviours' collision callbacks (ABI 1.21), from the ECS
// collision channel.
//
// `physics` — "Collision events": "both a system reading the channel and a behaviour receiving the
// callback SHALL observe identical data in the same tick". The physics bridge sends each step's
// `ContactEvent`s into the world's collision channel (cy/physics/bridge.h); this reads THAT
// channel, for the same tick, and hands each record to the behaviours of both entities through
// `BehaviourRuntime::collision`. There is no second source: a behaviour's `onCollisionEnter` and a
// system's loop over the channel are two readers of one record.
//
// Each record becomes two `CyCollisionEvent`s, one per entity, each from its receiver's point of
// view: `entity` is the receiver, `other` the entity it touched, and `normal` points from `other`
// towards `entity` — the direction that pushes the receiver away. A side whose body carries no
// entity (user data zero) receives nothing.
//
// The usual wiring is `CollisionDispatch::install`, a Simulation-stage system that declares a read
// of the channel, so the scheduler orders it after the Physics stage's writer by construction.

#include <cy/abi/cy_abi.h>
#include <cy/abi/module.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/determinism/clock.h>
#include <cy/ecs/events.h>
#include <cy/ecs/system.h>
#include <cy/ecs/world.h>
#include <cy/servers/physics/events.h>

namespace cy::game_backend {

/// `contact` as seen by its `a` side (`as_a`) or its `b` side.
[[nodiscard]] CyCollisionEvent collision_event_for(const physics::ContactEvent& contact,
                                                   bool as_a) noexcept;

/// Deliver every record `channel` holds for `tick` to both entities' behaviours, in the channel's
/// order, `a`'s side first. Returns the callbacks made.
u32 dispatch_collisions(const ecs::World& world, ecs::EventChannelId channel, u64 tick,
                        abi::BehaviourRuntime& runtime) noexcept;

/// The Simulation-stage system that calls `dispatch_collisions` for the clock's tick.
class CollisionDispatch {
public:
    /// `runtime` and `clock` are borrowed and must outlive the schedule.
    CollisionDispatch(abi::BehaviourRuntime& runtime, const determinism::SimulationClock& clock,
                      ecs::EventChannelId channel) noexcept
        : runtime_(&runtime), clock_(&clock), channel_(channel) {}

    /// Register in `Stage::Simulation`, reading the channel.
    [[nodiscard]] Expected<ecs::SystemId, Error> install(ecs::Schedule& schedule) noexcept;

    /// Callbacks made, over the dispatcher's life.
    [[nodiscard]] u64 delivered() const noexcept { return delivered_; }

private:
    abi::BehaviourRuntime* runtime_;
    const determinism::SimulationClock* clock_;
    ecs::EventChannelId channel_;
    u64 delivered_ = 0;
};

}  // namespace cy::game_backend
