// SPDX-License-Identifier: MIT
#ifndef CY_RENDERING_GI_GPU_HOST_WRITES_H
#define CY_RENDERING_GI_GPU_HOST_WRITES_H

// What the host writes into the GI's device buffers, while an earlier frame may still read them.
//
// The scene representation, the cards, the probes and the constants are ONE copy each: the device
// writes the card state and the probes in place, so a copy a frame slot would leave each slot with
// half the light. A host that finished its last frame before it updates writes them in place, which
// is what `create` with `staged` false keeps. A host that runs AHEAD of the device cannot: the
// frame it would write under is being drawn.
//
// Staged, a write lands in a host shadow of the buffer and is noted as a range; `declare` copies
// the noted ranges into this frame slot's staging buffer and adds the transfer that applies them,
// before the passes that read them. The device then sees every write exactly between two frames.
//
//   auto* cards = static_cast<f32*>(writes.data(kCards));   // the buffer, or its shadow
//   cards[at] = value;
//   writes.wrote(kCards, at * 4, 4);                        // nothing, in place
//   ...
//   writes.declare(graph);                                  // inside the device's frame
//
// ONLY WHAT WAS NOTED IS COPIED. The rest of a shadow is stale wherever the device wrote, so a
// range wider than the write would undo a gather.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/graph/graph.h>

namespace cy::rendering::gi_gpu {

class HostWrites {
public:
    /// Buffers one instance serves: the radiance cache's nineteen is the most.
    static constexpr u32 kMaxTargets = 24;
    /// Times one device frame may declare writes: each stage that reads the caches does.
    static constexpr u32 kMaxFlushes = 8;

    HostWrites() noexcept = default;
    ~HostWrites() { destroy(); }

    HostWrites(const HostWrites&) = delete;
    HostWrites& operator=(const HostWrites&) = delete;
    HostWrites(HostWrites&&) = delete;
    HostWrites& operator=(HostWrites&&) = delete;

    void create(rhi::Device& device, bool staged) noexcept;
    void destroy() noexcept;
    [[nodiscard]] bool staged() const noexcept { return staged_; }

    /// Serve `buffer`, `bytes` long and holding `fill` in every byte, as `index`. `name` outlives
    /// this. Staged, the buffer must have been created with `TransferDestination`.
    [[nodiscard]] Status add(u32 index, const char* name, rhi::BufferHandle buffer, u64 bytes,
                             u8 fill) noexcept;

    /// Where the host writes `index`: the mapped buffer, or its shadow. Null when not served.
    [[nodiscard]] void* data(u32 index) const noexcept;
    /// `bytes` at `offset` were written. Nothing to do in place.
    void wrote(u32 index, u64 offset, u64 bytes) noexcept;

    /// Apply the noted writes in `graph`, inside the device's open frame. Declares nothing when
    /// nothing was written.
    [[nodiscard]] Status declare(RenderGraph& graph) noexcept;

    /// Bytes the last `declare` that copied anything moved, for a test and a report.
    [[nodiscard]] u64 last_bytes() const noexcept { return last_bytes_; }

private:
    struct Target {
        const char* name = "";
        rhi::BufferHandle buffer;
        u64 bytes = 0;
        Array<u8> shadow;
    };
    struct Range {
        u32 target = 0;
        u64 offset = 0;
        u64 bytes = 0;
        /// Where the staging buffer holds it.
        u64 source = 0;
    };
    /// One `declare`: its staging buffer, reused when the frame slot comes round, and its ranges,
    /// which the recording reads after `declare` returned.
    struct Flush {
        HostWrites* self = nullptr;
        rhi::BufferHandle staging;
        u64 capacity = 0;
        Array<Range> ranges;
    };

    void merge_ranges() noexcept;
    [[nodiscard]] Expected<Flush*, Error> next_flush(u64 bytes) noexcept;
    static void record(const PassContext& context, void* user) noexcept;

    rhi::Device* device_ = nullptr;
    bool staged_ = false;
    /// A range could not be noted: the next `declare` refuses rather than lose a write.
    bool lost_ = false;
    Target targets_[kMaxTargets];
    Array<Range> ranges_;
    Flush flushes_[rhi::kMaxFramesInFlight][kMaxFlushes];
    u64 flushed_frame_ = ~u64{0};
    u32 flushes_used_ = 0;
    u64 last_bytes_ = 0;
};

}  // namespace cy::rendering::gi_gpu

#endif  // CY_RENDERING_GI_GPU_HOST_WRITES_H
