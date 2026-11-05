// SPDX-License-Identifier: MIT
#pragma once
// The match's private records, shared by lockstep_match.cpp (every peer, the client) and
// lockstep_host.cpp (the host). Internal to src/networking.

#include <cy/core/memory/array.h>
#include <cy/networking/lockstep_match.h>

#include <utility>

namespace cy::net {

namespace match_detail {

template <class T, class... Args>
[[nodiscard]] T* make(Allocator& allocator, Args&&... args) noexcept {
    void* storage = allocator.allocate(sizeof(T), alignof(T));
    if (storage == nullptr) {
        return nullptr;
    }
    return construct_at<T>(storage, std::forward<Args>(args)...);
}

template <class T>
void unmake(Allocator& allocator, T* object) noexcept {
    if (object != nullptr) {
        object->~T();
        allocator.deallocate(object, sizeof(T), alignof(T));
    }
}

}  // namespace match_detail

/// A connection the host holds: a joining peer until it is welcomed into a slot.
struct LockstepMatch::Remote {
    PeerId peer;
    u8 slot = kNoSlot;
    /// What the link had moved at the last update: a closed link's counters are gone.
    u64 bytes_in = 0;
    u64 bytes_out = 0;
    /// What the peer acknowledged having — its frontier and its events — and what was last sent.
    u64 ack_end = 0;
    usize ack_events = 0;
    u64 sent_end = 0;
    usize sent_events = 0;
    u64 last_frames_us = 0;
};

/// One exchange's root hashes, as they arrive.
struct LockstepMatch::HashRound {
    u64 tick = 0;
    u32 reported = 0;
    u64 hashes[kMaxMatchSlots] = {};
    u64 opened_us = 0;
    bool judged = false;
};

/// A tree this side built for an exchange, kept for the descent.
struct LockstepMatch::Retained {
    explicit Retained(Allocator& allocator) noexcept : tree(allocator) {}

    u64 tick = 0;
    bool valid = false;
    RecordedStateTree tree;
};

/// The host's descent into one client's tree.
struct LockstepMatch::Probe {
    u32 id = 0;
    u64 tick = 0;
    /// The client asked; the slot whose state is the minority's, and the majority's.
    u8 remote = kNoSlot;
    u8 diverged = kNoSlot;
    u8 against = kNoSlot;
    /// The node being asked about, and the descent so far, `compare()`'s shape: root first.
    ProbePath path;
    determinism::FieldDivergence field;
    u32 probes = 0;
};

}  // namespace cy::net
