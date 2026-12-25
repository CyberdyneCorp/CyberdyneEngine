// SPDX-License-Identifier: MIT
// The physics bridge's characters and its collision channel. See cy/physics/bridge.h,
// "CHARACTERS AND COLLISION EVENTS".

#include <cy/ecs/query.h>
#include <cy/physics/bridge.h>

#include "user_data.h"

namespace cy::physics {

using detail::user_data_of;

Status PhysicsBridge::sync_characters() noexcept {
    sweep_characters();

    pending_characters_.clear();
    ecs::QueryDesc desc(world_->allocator());
    if (Status declared = desc.with(components_.character_body); !declared) {
        return declared;
    }
    ecs::Query query(*world_, std::move(desc));
    Status collecting = ok();
    Status walked = query.for_each_chunk([&](ecs::QueryChunk& chunk) noexcept {
        for (const ecs::Entity entity : chunk.entities()) {
            if (collecting && !character_index_.contains(entity.bits())) {
                collecting = pending_characters_.push_back(entity);
            }
        }
    });
    if (!walked) {
        return walked;
    }
    if (!collecting) {
        return collecting;
    }

    // Outside the walk, for the reason `sync()` gives: creation writes the handles back into the
    // component the query is iterating.
    for (const ecs::Entity entity : pending_characters_) {
        if (Status made = create_character(entity); !made) {
            return made;
        }
    }
    return ok();
}

void PhysicsBridge::sweep_characters() noexcept {
    // Compacting rather than swap-and-pop, so the survivors keep their creation order — the order
    // they are moved in, and therefore part of what makes two runs of one world agree.
    usize kept = 0;
    for (usize index = 0; index < characters_.size(); ++index) {
        const ecs::Entity entity = characters_[index].entity;
        if (world_->is_alive(entity) && world_->has(entity, components_.character_body)) {
            if (kept != index) {
                characters_[kept] = std::move(characters_[index]);
            }
            ++kept;
            continue;
        }
        characters_[index].controller.reset();
        (void)character_index_.remove(entity.bits());
        ++statistics_.characters_destroyed;
    }
    while (characters_.size() > kept) {
        characters_.pop_back();
    }
    for (usize index = 0; index < characters_.size(); ++index) {
        if (u32* slot = character_index_.find(characters_[index].entity.bits()); slot != nullptr) {
            *slot = static_cast<u32>(index);
        }
    }
}

Status PhysicsBridge::create_character(ecs::Entity entity) noexcept {
    auto* body = world_->get_mut<CharacterBody>(entity, components_.character_body);
    if (body == nullptr) {
        return ok();
    }
    Expected<UniquePtr<CharacterController>, Error> made =
        make_unique<CharacterController>(*allocator_, *server_, physics_world_);
    if (!made) {
        return make_unexpected(made.error());
    }
    CharacterDescription description = body->description;
    description.start = placement_of(entity);
    description.start.scale = Vec3{1.0f, 1.0f, 1.0f};
    description.user_data = user_data_of(entity);
    if (Status created = (*made)->create(description); !created) {
        // One refused description does not stop the world, as with a refused body.
        ++statistics_.characters_refused;
        last_error_ = created;
        return ok();
    }
    body->body = (*made)->body();
    body->shape = (*made)->shape();

    Character character;
    character.entity = entity;
    character.controller = std::move(*made);
    const auto slot = static_cast<u32>(characters_.size());
    if (Status kept = characters_.push_back(std::move(character)); !kept) {
        return kept;
    }
    if (Expected<u32*, Error> indexed = character_index_.insert(entity.bits(), slot); !indexed) {
        return make_unexpected(indexed.error());
    }
    ++statistics_.characters_created;
    return ok();
}

void PhysicsBridge::move_characters(f32 delta) noexcept {
    for (const Character& character : characters_) {
        auto* motion =
            world_->get_mut<CharacterMotion>(character.entity, components_.character_motion);
        CharacterInput input;
        if (motion != nullptr) {
            input.desired_velocity = motion->desired_velocity;
            input.jump = motion->jump;
            input.jump_speed = motion->jump_speed;
        }
        if (Status moved = character.controller->move(delta, input); !moved) {
            last_error_ = moved;
            continue;
        }
        ++statistics_.characters_moved;
        const CharacterState& state = character.controller->state();
        if (motion != nullptr) {
            motion->velocity = state.velocity;
            motion->ground = state.ground;
            motion->stepped_up = state.stepped_up;
        }
        write_placement(character.entity, state.transform);
    }
}

CharacterController* PhysicsBridge::character_of(ecs::Entity entity) noexcept {
    const u32* slot = character_index_.find(entity.bits());
    return slot == nullptr ? nullptr : characters_[*slot].controller.get();
}

void PhysicsBridge::send_collisions(u64 tick) noexcept {
    CollisionChannel* channel =
        ecs::event_channel<ContactEvent, kCollisionChannelCapacity>(*world_, channel_);
    if (channel == nullptr) {
        return;
    }
    const Expected<Span<const ContactEvent>, Error> events = server_->events(physics_world_);
    if (!events) {
        last_error_ = make_unexpected(events.error());
        return;
    }
    // Sent even when there are none: the first send of a tick is what empties the previous tick's
    // records, and a tick with no contacts must read as empty rather than as last tick's.
    channel->begin(tick);
    // Beginnings and endings first: the channel is finite, and a reader that misses a Stay gets
    // another next tick, while a missed Enter or Exit never comes again.
    for (const bool staying : {false, true}) {
        for (const ContactEvent& event : *events) {
            if ((event.phase == ContactPhase::Stay) != staying) {
                continue;
            }
            if (channel->send(tick, event)) {
                ++statistics_.collisions_sent;
            } else {
                ++statistics_.collisions_dropped;
            }
        }
    }
}

}  // namespace cy::physics
