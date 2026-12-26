// SPDX-License-Identifier: MIT
#include <cy/backends/rhi/mapped_memory.h>
#include <cy/rendering/gi_gpu/host_writes.h>

#include <algorithm>
#include <cstring>

namespace cy::rendering::gi_gpu {

using rhi::Access;
using rhi::QueueKind;

void HostWrites::create(rhi::Device& device, bool staged) noexcept {
    destroy();
    device_ = &device;
    staged_ = staged;
}

void HostWrites::destroy() noexcept {
    for (auto& slot : flushes_) {
        for (Flush& flush : slot) {
            if (flush.staging) {
                device_->destroy_buffer(flush.staging);
            }
            flush.staging = {};
            flush.capacity = 0;
            flush.ranges.clear();
        }
    }
    for (Target& target : targets_) {
        target.name = "";
        target.buffer = {};
        target.bytes = 0;
        target.shadow.clear();
    }
    ranges_.clear();
    flushed_frame_ = ~u64{0};
    flushes_used_ = 0;
    last_bytes_ = 0;
    lost_ = false;
    staged_ = false;
    device_ = nullptr;
}

Status HostWrites::add(u32 index, const char* name, rhi::BufferHandle buffer, u64 bytes,
                       u8 fill) noexcept {
    if (device_ == nullptr || index >= kMaxTargets) {
        return fail(ErrorCode::InvalidArgument, "host writes: not created, or past its targets");
    }
    Target& target = targets_[index];
    target.name = name;
    target.buffer = buffer;
    target.bytes = bytes;
    if (void* mapped = device_->buffer_mapped_pointer(buffer); mapped != nullptr) {
        rhi::fill_mapped(mapped, fill, static_cast<usize>(bytes));
    }
    if (!staged_) {
        return ok();
    }
    if (Status sized = target.shadow.resize(static_cast<usize>(bytes)); !sized) {
        return sized;
    }
    std::memset(target.shadow.data(), fill, static_cast<usize>(bytes));
    return ok();
}

void* HostWrites::data(u32 index) const noexcept {
    if (device_ == nullptr || index >= kMaxTargets || !targets_[index].buffer) {
        return nullptr;
    }
    const Target& target = targets_[index];
    return staged_ ? const_cast<u8*>(target.shadow.data())
                   : device_->buffer_mapped_pointer(target.buffer);
}

void HostWrites::wrote(u32 index, u64 offset, u64 bytes) noexcept {
    if (!staged_ || bytes == 0) {
        return;
    }
    // The usual write follows the one before it: a run of cards, probes or bricks.
    if (!ranges_.empty()) {
        Range& last = ranges_[ranges_.size() - 1U];
        if (last.target == index && last.offset + last.bytes == offset) {
            last.bytes += bytes;
            return;
        }
    }
    lost_ = !ranges_.push_back(Range{index, offset, bytes, 0}).has_value() || lost_;
}

/// One range a run of written bytes: a transfer's regions may not overlap, and a buffer written
/// twice since the last frame is copied once, as it stands.
void HostWrites::merge_ranges() noexcept {
    std::ranges::sort(ranges_.span(), [](const Range& a, const Range& b) {
        return a.target != b.target ? a.target < b.target : a.offset < b.offset;
    });
    usize kept = 0;
    for (usize index = 1; index < ranges_.size(); ++index) {
        Range& last = ranges_[kept];
        const Range& next = ranges_[index];
        if (next.target == last.target && next.offset <= last.offset + last.bytes) {
            last.bytes = std::max(last.offset + last.bytes, next.offset + next.bytes) - last.offset;
            continue;
        }
        ranges_[++kept] = next;
    }
    while (ranges_.size() > kept + 1U) {
        ranges_.pop_back();
    }
}

Expected<HostWrites::Flush*, Error> HostWrites::next_flush(u64 bytes) noexcept {
    if (device_->frame_index() != flushed_frame_) {
        flushed_frame_ = device_->frame_index();
        flushes_used_ = 0;
    }
    if (flushes_used_ >= kMaxFlushes) {
        return make_unexpected(
            Error{ErrorCode::OutOfRange, "host writes: declared too many times in one frame"});
    }
    // THIS SLOT'S BUFFER: `begin_frame` waited for the frame that last read it.
    Flush& flush = flushes_[device_->frame_slot() % rhi::kMaxFramesInFlight][flushes_used_];
    if (flush.capacity < bytes) {
        if (flush.staging) {
            device_->destroy_buffer(flush.staging);
            flush.staging = {};
            flush.capacity = 0;
        }
        rhi::BufferDescription description;
        description.name = "gi host writes";
        description.size = bytes + (bytes / 2U);
        description.usage = rhi::BufferUsage::TransferSource;
        description.memory = rhi::MemoryUse::Upload;
        Expected<rhi::BufferHandle, Error> made = device_->create_buffer(description);
        if (!made) {
            return make_unexpected(made.error());
        }
        flush.staging = *made;
        flush.capacity = description.size;
    }
    flush.self = this;
    ++flushes_used_;
    return &flush;
}

Status HostWrites::declare(RenderGraph& graph) noexcept {
    if (lost_) {
        return fail(ErrorCode::OutOfMemory, "host writes: a write could not be noted");
    }
    if (ranges_.empty()) {
        return ok();
    }
    merge_ranges();
    u64 bytes = 0;
    for (Range& range : ranges_) {
        range.source = bytes;
        bytes += range.bytes;
    }
    Expected<Flush*, Error> flush = next_flush(bytes);
    if (!flush) {
        return make_unexpected(flush.error());
    }
    auto* staging = static_cast<u8*>(device_->buffer_mapped_pointer((*flush)->staging));
    if (staging == nullptr) {
        return fail(ErrorCode::Internal, "host writes: the staging buffer is not mapped");
    }
    PassBuilder pass = graph.add_pass("gi host writes", QueueKind::Graphics);
    for (usize index = 0; index < ranges_.size(); ++index) {
        const Range& range = ranges_[index];
        const Target& target = targets_[range.target];
        std::memcpy(staging + range.source, target.shadow.data() + range.offset,
                    static_cast<usize>(range.bytes));
        if (index == 0 || ranges_[index - 1U].target != range.target) {
            BufferRequest request;
            request.name = target.name;
            request.size = target.bytes;
            pass.write(graph.import_buffer_once(request, target.buffer), Access::TransferWrite);
        }
    }
    (*flush)->ranges.clear();
    std::swap((*flush)->ranges, ranges_);
    pass.record(&record, *flush);
    last_bytes_ = bytes;
    return graph.status();
}

void HostWrites::record(const PassContext& context, void* user) noexcept {
    const auto* flush = static_cast<const Flush*>(user);
    for (const Range& range : flush->ranges) {
        const rhi::BufferCopy region{range.source, range.offset, range.bytes};
        context.commands->copy_buffer(flush->staging, flush->self->targets_[range.target].buffer,
                                      Span<const rhi::BufferCopy>(&region, 1));
    }
}

}  // namespace cy::rendering::gi_gpu
