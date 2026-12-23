// SPDX-License-Identifier: MIT
#ifndef CY_RENDERING_GRAPH_PASS_CLOCK_H
#define CY_RENDERING_GRAPH_PASS_CLOCK_H

// What each pass of a frame cost the device.
//
// Handed to `GraphExecutor::execute` as `ExecuteOptions::pass_clock`, it is stamped before the
// first pass and after every one, in the order they were recorded. A pass's time is from the end of
// the one before it to its own end, its barriers' waits included. Two passes the device runs over
// each other are told apart only by which finished later, so read the frame's sum, not one pass's
// exactness, where a graph uses more than one queue.
//
//   PassClock clock;  clock.create(device, frames_ahead);
//   options.pass_clock = &clock;                       // each frame
//   clock.read(times);                                 // the newest frame that has completed

#include <cy/core/base/types.h>
#include <cy/rendering/graph/frame_timestamps.h>

namespace cy::rendering {

struct PassCost {
    const char* name = "";
    f64 milliseconds = 0.0;
};

class PassClock {
public:
    /// Passes past this many are timed as part of the last.
    static constexpr u32 kMostPasses = 127;

    /// Nothing is timed on a device without timestamp queries.
    void create(rhi::Device& device, u32 frames_ahead) noexcept {
        stamps_.create(device, "render graph pass clock", kMostPasses + 1U, frames_ahead);
    }
    void destroy() noexcept { stamps_.destroy(); }
    [[nodiscard]] bool created() const noexcept { return stamps_.created(); }

    /// The executor's three calls.
    void begin(rhi::CommandBuffer& commands) noexcept {
        stamps_.advance();
        passes_[stamps_.slot()] = 0;
        stamps_.reset(commands);
        stamps_.stamp(commands, 0);
    }
    /// `name` must outlive the read: a pass's name is a literal.
    void passed(rhi::CommandBuffer& commands, const char* name) noexcept {
        u32& count = passes_[stamps_.slot()];
        if (count < kMostPasses) {
            names_[stamps_.slot()][count] = name;
            ++count;
            stamps_.stamp(commands, count);
        }
    }
    void end(rhi::CommandBuffer& commands) noexcept {
        // Every query is written, or none of them can be read.
        for (u32 left = passes_[stamps_.slot()] + 1U; left <= kMostPasses; ++left) {
            stamps_.stamp(commands, left);
        }
        stamps_.complete();
    }

    /// The passes of the newest completed frame, in order; the count written, zero when there is
    /// none.
    [[nodiscard]] u32 read(Span<PassCost> out) const noexcept {
        u64 at[kMostPasses + 1U] = {};
        if (!stamps_.read(at)) {
            return 0;
        }
        const u32 slot = stamps_.readable_slot();
        const u32 count = passes_[slot] < out.size() ? passes_[slot] : static_cast<u32>(out.size());
        for (u32 pass = 0; pass < count; ++pass) {
            const u64 spent = at[pass + 1U] > at[pass] ? at[pass + 1U] - at[pass] : 0U;
            out[pass] = {names_[slot][pass], static_cast<f64>(spent) * 1e-6};
        }
        return count;
    }

private:
    FrameTimestamps stamps_;
    const char* names_[rhi::kMaxFramesInFlight][kMostPasses] = {};
    u32 passes_[rhi::kMaxFramesInFlight] = {};
};

}  // namespace cy::rendering

#endif  // CY_RENDERING_GRAPH_PASS_CLOCK_H
