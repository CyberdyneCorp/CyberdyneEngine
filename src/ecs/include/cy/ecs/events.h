// SPDX-License-Identifier: MIT
#pragma once
// Event channels: typed, per-tick records one system writes and later systems of the same tick
// read.
//
// `core-jobs-and-concurrency` gave the scheduler a third access domain beside components and
// resources — `AccessDomain::EventChannel`, declared with `SystemAccess::event_read` /
// `event_write` — and nothing held the events themselves. This is the storage, and it is
// deliberately small:
//
//   * A CHANNEL IS A WORLD RESOURCE. Its bytes live in `ResourceRegistry`, so a snapshot carries
//     them like any other resource, and its identity in the scheduler's EventChannel domain is the
//     resource's id. A system declares `event_write(id)` to send and `event_read(id)` to read, and
//     the scheduler orders a writer before a reader exactly as it orders a component's.
//   * EVENTS BELONG TO ONE TICK. The first send of a tick empties what the previous tick left;
//     `read(tick)` answers only the tick it was written in. A system in the Simulation stage reads
//     what the Physics stage sent this tick, and a system that runs on the next tick reads nothing
//     stale — which is what makes the channel deterministic under replay.
//   * FIXED CAPACITY, NOTHING ALLOCATED. A full channel counts what it dropped rather than growing:
//     the frame budget is not the place to discover a pathological pile-up, and a counter is where
//     a diagnostic can see it.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/ecs/resource.h>
#include <cy/ecs/world.h>

#include <type_traits>

namespace cy::ecs {

/// A channel's identity: its resource id in the world, and its id in the scheduler's EventChannel
/// access domain.
using EventChannelId = jobs::EventChannelId;

/// One channel's storage. Trivially copyable, because it lives in resource storage.
template <class T, u32 Capacity>
struct EventChannel {
    static_assert(std::is_trivially_copyable_v<T>, "an event is a value");
    static_assert(Capacity > 0, "a channel holds at least one event");

    /// The tick the events below were sent in.
    u64 tick = 0;
    u32 count = 0;
    /// Events refused this tick because the channel was full.
    u32 dropped = 0;
    T events[Capacity];

    /// Open the channel for `now`, discarding an earlier tick's events. Idempotent within a tick.
    void begin(u64 now) noexcept {
        if (tick != now) {
            tick = now;
            count = 0;
            dropped = 0;
        }
    }

    /// Send one event for `now`; the first send of a tick begins it. False, and counted, when the
    /// channel is full.
    bool send(u64 now, const T& event) noexcept {
        begin(now);
        if (count == Capacity) {
            ++dropped;
            return false;
        }
        events[count++] = event;
        return true;
    }

    /// The events sent during `now`, in the order they were sent. Empty for any other tick.
    [[nodiscard]] Span<const T> read(u64 now) const noexcept {
        return tick == now ? Span<const T>(events, count) : Span<const T>();
    }

    /// Events refused during `now`.
    [[nodiscard]] u32 dropped_in(u64 now) const noexcept { return tick == now ? dropped : 0U; }
};

/// Declare a channel in `world` under `name`. Idempotent, as resources are: two systems that both
/// name the channel bind to one. The returned id is the channel's in the EventChannel access domain
/// and the resource's in the registry.
template <class T, u32 Capacity>
[[nodiscard]] Expected<EventChannelId, Error> declare_event_channel(World& world,
                                                                    const char* name) noexcept {
    return world.resources().declare(name, static_cast<u32>(sizeof(EventChannel<T, Capacity>)),
                                     static_cast<u32>(alignof(EventChannel<T, Capacity>)));
}

/// The channel `id` names, or null when `id` is not a channel of that shape in `world`.
template <class T, u32 Capacity>
[[nodiscard]] EventChannel<T, Capacity>* event_channel(World& world, EventChannelId id) noexcept {
    if (world.resources().value_size(id) != sizeof(EventChannel<T, Capacity>)) {
        return nullptr;
    }
    return world.resources().template get<EventChannel<T, Capacity>>(id);
}

template <class T, u32 Capacity>
[[nodiscard]] const EventChannel<T, Capacity>* event_channel(const World& world,
                                                             EventChannelId id) noexcept {
    if (world.resources().value_size(id) != sizeof(EventChannel<T, Capacity>)) {
        return nullptr;
    }
    return world.resources().template get<EventChannel<T, Capacity>>(id);
}

}  // namespace cy::ecs
