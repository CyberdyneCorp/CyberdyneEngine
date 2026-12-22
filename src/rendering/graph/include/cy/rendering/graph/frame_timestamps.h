// SPDX-License-Identifier: MIT
#ifndef CY_RENDERING_GRAPH_FRAME_TIMESTAMPS_H
#define CY_RENDERING_GRAPH_FRAME_TIMESTAMPS_H

// A feature's timestamps, when the frame that wrote the last ones may still be running.
//
// One query pool serves a host that waits for each frame before it reads. A host running ahead
// would reset the pool the device is writing, and read a frame's stamps half replaced by the next
// one's. So: a pool a frame the host may be ahead by, and the read is of the newest frame that HAS
// completed — `frames_ahead` before the last one declared.
//
//   timestamps.advance();                    // once a frame, where the feature declares its passes
//   timestamps.reset(commands);              // recording: before the first stamp
//   timestamps.stamp(commands, 0); ...
//   timestamps.complete();                   // recording: after the last
//   timestamps.read(stamps);                 // false when that frame stamped nothing

#include <cy/backends/rhi/command_buffer.h>
#include <cy/backends/rhi/device.h>

namespace cy::rendering {

class FrameTimestamps {
public:
    /// Nothing is created, and nothing is ever read, on a device without timestamp queries.
    void create(rhi::Device& device, const char* name, u32 count, u32 frames_ahead) noexcept {
        destroy();
        if (!device.capabilities().has(rhi::Capability::TimestampQueries) ||
            frames_ahead >= rhi::kMaxFramesInFlight) {
            return;
        }
        device_ = &device;
        count_ = count;
        slots_ = frames_ahead + 1U;
        rhi::QueryPoolDescription description;
        description.name = name;
        description.kind = rhi::QueryKind::Timestamp;
        description.count = count;
        for (u32 slot = 0; slot < slots_; ++slot) {
            Expected<rhi::QueryPoolHandle, Error> pool = device.create_query_pool(description);
            if (!pool) {
                destroy();
                return;
            }
            pools_[slot] = *pool;
        }
    }

    void destroy() noexcept {
        for (u32 slot = 0; slot < rhi::kMaxFramesInFlight; ++slot) {
            if (pools_[slot]) {
                device_->destroy_query_pool(pools_[slot]);
            }
            pools_[slot] = {};
            complete_[slot] = false;
        }
        device_ = nullptr;
        slots_ = 1;
        current_ = 0;
    }

    [[nodiscard]] bool created() const noexcept { return device_ != nullptr; }

    void advance() noexcept {
        current_ = (current_ + 1U) % slots_;
        complete_[current_] = false;
    }
    void reset(rhi::CommandBuffer& commands) const noexcept {
        commands.reset_queries(pools_[current_], 0, count_);
    }
    void stamp(rhi::CommandBuffer& commands, u32 index) const noexcept {
        commands.write_timestamp(pools_[current_], index);
    }
    void complete() noexcept { complete_[current_] = true; }

    /// The slot being written, and the one `read` reads: what a feature keeps beside the stamps.
    [[nodiscard]] u32 slot() const noexcept { return current_; }
    [[nodiscard]] u32 readable_slot() const noexcept { return (current_ + 1U) % slots_; }

    [[nodiscard]] bool read(Span<u64> out) const noexcept {
        const u32 slot = readable_slot();
        if (device_ == nullptr || !complete_[slot] || out.size() < count_) {
            return false;
        }
        const Expected<u32, Error> read = device_->read_query_results(pools_[slot], 0, count_, out);
        return read.has_value() && *read == count_;
    }

private:
    rhi::Device* device_ = nullptr;
    rhi::QueryPoolHandle pools_[rhi::kMaxFramesInFlight];
    bool complete_[rhi::kMaxFramesInFlight] = {};
    u32 count_ = 0;
    u32 slots_ = 1;
    u32 current_ = 0;
};

}  // namespace cy::rendering

#endif  // CY_RENDERING_GRAPH_FRAME_TIMESTAMPS_H
