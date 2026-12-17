// SPDX-License-Identifier: MIT
// Gameplay lifecycle: death, despawn reasons, and the defined point removal happens at.

#include <cy/ecs/world.h>
#include <cy/gameplay/lifecycle.h>
#include <cy/world/activation.h>

#include <algorithm>

namespace cy::gameplay {

const char* despawn_cause_name(DespawnCause cause) noexcept {
    switch (cause) {
        case DespawnCause::Destroyed:
            return "Destroyed";
        case DespawnCause::StreamedOut:
            return "StreamedOut";
        case DespawnCause::SessionEnded:
            return "SessionEnded";
        case DespawnCause::Replaced:
            return "Replaced";
        case DespawnCause::Scripted:
            return "Scripted";
        case DespawnCause::Editor:
            return "Editor";
        case DespawnCause::Count:
            break;
    }
    return "Destroyed";
}

Lifecycle::Lifecycle(Allocator& allocator) noexcept
    : pending_defeats_(allocator), pending_departures_(allocator), defeated_(allocator) {}

Status Lifecycle::observe_death(DeathObserver observer, void* user) noexcept {
    if (observer == nullptr) {
        return fail(ErrorCode::InvalidArgument, "a death observer needs a function");
    }
    if (death_count_ >= kMaxObservers) {
        return fail(ErrorCode::OutOfRange, "too many death observers on one lifecycle");
    }
    death_observers_[death_count_] = observer;
    death_users_[death_count_] = user;
    ++death_count_;
    return ok();
}

Status Lifecycle::observe_despawn(DespawnObserver observer, void* user) noexcept {
    if (observer == nullptr) {
        return fail(ErrorCode::InvalidArgument, "a despawn observer needs a function");
    }
    if (despawn_count_ >= kMaxObservers) {
        return fail(ErrorCode::OutOfRange, "too many despawn observers on one lifecycle");
    }
    despawn_observers_[despawn_count_] = observer;
    despawn_users_[despawn_count_] = user;
    ++despawn_count_;
    return ok();
}

bool Lifecycle::defeated(ecs::Entity entity) const noexcept {
    return std::ranges::any_of(defeated_.span(),
                               [entity](ecs::Entity candidate) { return candidate == entity; });
}

bool Lifecycle::queued_defeat(ecs::Entity entity) const noexcept {
    return std::ranges::any_of(pending_defeats_.span(),
                               [entity](const Defeat& queued) { return queued.entity == entity; });
}

Status Lifecycle::defeat(ecs::Entity entity, u64 tick) noexcept {
    if (!entity.valid()) {
        return fail(ErrorCode::InvalidArgument, "defeat names the null entity");
    }
    if (defeated(entity) || queued_defeat(entity)) {
        return fail(ErrorCode::AlreadyExists,
                    "that entity is already defeated; its death logic runs once");
    }
    return pending_defeats_.push_back(Defeat{entity, tick});
}

Status Lifecycle::despawn(ecs::Entity entity, DespawnReason reason, u64 tick) noexcept {
    if (!entity.valid()) {
        return fail(ErrorCode::InvalidArgument, "despawn names the null entity");
    }
    if (reason.cause >= DespawnCause::Count) {
        return fail(ErrorCode::InvalidArgument, "a despawn reason needs one of the six causes");
    }
    return pending_departures_.push_back(Queued{Departure{entity, reason, tick}, true});
}

Status Lifecycle::record_departures(Span<const ecs::Entity> entities, DespawnReason reason,
                                    u64 tick) noexcept {
    if (reason.cause >= DespawnCause::Count) {
        return fail(ErrorCode::InvalidArgument, "a despawn reason needs one of the six causes");
    }
    for (const ecs::Entity entity : entities) {
        if (Status queued =
                pending_departures_.push_back(Queued{Departure{entity, reason, tick}, false});
            !queued) {
            return queued;
        }
    }
    return ok();
}

void Lifecycle::notify_death(ecs::Entity entity, u64 tick) noexcept {
    ++deaths_;
    for (u32 index = 0; index < death_count_; ++index) {
        death_observers_[index](death_users_[index], entity, tick);
    }
}

void Lifecycle::forget_defeat(ecs::Entity entity) noexcept {
    for (usize index = 0; index < defeated_.size(); ++index) {
        if (defeated_[index] == entity) {
            defeated_.remove_unordered(index);
            return;
        }
    }
}

Status Lifecycle::apply_defeats(ecs::World& world) noexcept {
    for (const Defeat& queued : pending_defeats_.span()) {
        if (!world.is_alive(queued.entity)) {
            continue;
        }
        if (Status recorded = defeated_.push_back(queued.entity); !recorded) {
            return recorded;
        }
        if (marker_ != ecs::kInvalidComponent && !world.has(queued.entity, marker_)) {
            if (Status marked = world.add(queued.entity, marker_); !marked) {
                return marked;
            }
        }
        notify_death(queued.entity, queued.tick);
    }
    pending_defeats_.clear();
    return ok();
}

Status Lifecycle::apply_departures(ecs::World& world) noexcept {
    for (const Queued& queued : pending_departures_.span()) {
        const Departure& departure = queued.departure;
        // Removal by gameplay of an entity it had not defeated is the death; every other cause is
        // a removal and nothing more. An entity already defeated has had its death.
        if (despawn_is_death(departure.reason.cause) && !defeated(departure.entity) &&
            world.is_alive(departure.entity)) {
            notify_death(departure.entity, departure.tick);
        }
        forget_defeat(departure.entity);
        if (queued.destroy && world.is_alive(departure.entity)) {
            if (Status destroyed = world.destroy(departure.entity); !destroyed) {
                return destroyed;
            }
        }
        ++departures_;
        for (u32 index = 0; index < despawn_count_; ++index) {
            despawn_observers_[index](despawn_users_[index], departure);
        }
    }
    pending_departures_.clear();
    return ok();
}

Status Lifecycle::flush(ecs::World& world) noexcept {
    if (Status defeats = apply_defeats(world); !defeats) {
        return defeats;
    }
    return apply_departures(world);
}

Status unload_cell(Lifecycle& lifecycle, world::CellActivation& cell, ecs::World& world,
                   u64 tick) noexcept {
    const DespawnReason streamed{DespawnCause::StreamedOut, kInvalidTag};
    if (Status recorded = lifecycle.record_departures(cell.entities(), streamed, tick); !recorded) {
        return recorded;
    }
    return cell.withdraw(world);
}

}  // namespace cy::gameplay
