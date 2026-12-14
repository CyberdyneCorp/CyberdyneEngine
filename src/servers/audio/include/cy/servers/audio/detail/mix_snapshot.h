// SPDX-License-Identifier: MIT

#pragma once

#include <cy/core/base/types.h>

#include <atomic>

namespace cy::audio::detail {

/// Single game-thread writer and single audio-thread reader. Each owns an index;
/// the middle slot is the only one they exchange. Store the payload separately.
class MixSnapshot {
public:
    static constexpr u32 slot_count = 3;
    static_assert(std::atomic<u32>::is_always_lock_free);

    [[nodiscard]] u32 write_index() const noexcept { return write_; }

    void publish() noexcept {
        // Publish this payload and reclaim an unread update or a released read slot.
        write_ = middle_.exchange(write_ | kReady, std::memory_order_acq_rel) & kIndex;
    }

    [[nodiscard]] u32 acquire() noexcept {
        if ((middle_.load(std::memory_order_relaxed) & kReady) != 0U) {
            // Only the reader clears kReady. If the writer replaced the ready snapshot
            // after our load, the exchange acquires the newer one.
            read_ = middle_.exchange(read_, std::memory_order_acq_rel) & kIndex;
        }
        return read_;
    }

    /// Call after stopping the backend, when neither thread is using the exchange.
    void reset() noexcept {
        read_ = 0;
        middle_.store(1, std::memory_order_relaxed);
        write_ = 2;
    }

private:
    static constexpr u32 kReady = 1U << 2U;
    static constexpr u32 kIndex = kReady - 1U;

    u32 read_ = 0;
    std::atomic<u32> middle_{1};
    u32 write_ = 2;
};

}  // namespace cy::audio::detail
