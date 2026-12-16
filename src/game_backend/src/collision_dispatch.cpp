// SPDX-License-Identifier: MIT
// Behaviours' collision callbacks from the collision channel. See
// cy/game_backend/collision_dispatch.h.

#include <cy/game_backend/collision_dispatch.h>

namespace cy::game_backend {
namespace {

using Channel = ecs::EventChannel<physics::ContactEvent, physics::kCollisionChannelCapacity>;

[[nodiscard]] CyCollisionPhase phase_of(physics::ContactPhase phase) noexcept {
    switch (phase) {
        case physics::ContactPhase::Enter:
            return CY_COLLISION_ENTER;
        case physics::ContactPhase::Stay:
            return CY_COLLISION_STAY;
        case physics::ContactPhase::Exit:
            return CY_COLLISION_EXIT;
    }
    return CY_COLLISION_STAY;
}

}  // namespace

CyCollisionEvent collision_event_for(const physics::ContactEvent& contact, bool as_a) noexcept {
    CyCollisionEvent event{};
    event.struct_size = static_cast<uint32_t>(sizeof(event));
    event.phase = static_cast<uint32_t>(phase_of(contact.phase));
    event.entity = static_cast<CyEntity>(as_a ? contact.user_data_a : contact.user_data_b);
    event.other = static_cast<CyEntity>(as_a ? contact.user_data_b : contact.user_data_a);
    event.trigger = contact.trigger ? 1U : 0U;
    event.point_count = contact.point_count;
    if (contact.point_count > 0U && contact.phase != physics::ContactPhase::Exit) {
        const physics::ContactPoint& first = contact.points[0];
        // The record's normal points from `a` towards `b`; the receiver's points from `other`
        // towards `entity`, which is the record's for `b` and its negation for `a`.
        const f32 sign = as_a ? -1.0f : 1.0f;
        event.point[0] = first.position.x;
        event.point[1] = first.position.y;
        event.point[2] = first.position.z;
        event.normal[0] = sign * first.normal.x;
        event.normal[1] = sign * first.normal.y;
        event.normal[2] = sign * first.normal.z;
        event.impulse = contact.total_impulse;
    }
    return event;
}

u32 dispatch_collisions(const ecs::World& world, ecs::EventChannelId channel, u64 tick,
                        abi::BehaviourRuntime& runtime) noexcept {
    const Channel* records =
        ecs::event_channel<physics::ContactEvent, physics::kCollisionChannelCapacity>(world,
                                                                                      channel);
    if (records == nullptr) {
        return 0;
    }
    u32 delivered = 0;
    for (const physics::ContactEvent& contact : records->read(tick)) {
        for (const bool as_a : {true, false}) {
            const CyCollisionEvent event = collision_event_for(contact, as_a);
            if (event.entity != CY_ENTITY_NULL) {
                delivered += runtime.collision(event);
            }
        }
    }
    return delivered;
}

Expected<ecs::SystemId, Error> CollisionDispatch::install(ecs::Schedule& schedule) noexcept {
    ecs::SystemDesc desc;
    desc.name = "cy::game_backend::CollisionDispatch";
    desc.user = this;
    desc.body = [](const ecs::SystemContext& context) noexcept {
        auto* dispatch = static_cast<CollisionDispatch*>(context.user);
        dispatch->delivered_ += dispatch_collisions(*context.world, dispatch->channel_,
                                                    dispatch->clock_->tick(), *dispatch->runtime_);
    };
    if (Status declared = desc.access.event_read(channel_); !declared) {
        return make_unexpected(declared.error());
    }
    return schedule.add(ecs::Stage::Simulation, desc);
}

}  // namespace cy::game_backend
