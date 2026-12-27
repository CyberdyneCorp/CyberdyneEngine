// SPDX-License-Identifier: MIT
// The host's record of every pass, and how a device's markers are read against it.

#include <cy/backends/rhi/device_journal.h>

#include <algorithm>
#include <cstring>
#include <new>
#include <type_traits>

namespace cy::rhi {
namespace {

/// Serials run from 1 to this, a multiple of the ring's capacity, so that one that has wrapped
/// still falls in the slot after its predecessor's.
constexpr u64 kSerials = 0xFFFFFFFFULL - (0xFFFFFFFFULL % kJournalPassCapacity);

constexpr usize kRecordBytes = sizeof(PassRecord) * kJournalPassCapacity;
constexpr usize kPipelineBytes = sizeof(PipelineIdentity) * kJournalPipelineCapacity;
// Neither is ever destroyed one by one.
static_assert(std::is_trivially_destructible_v<PassRecord>);
static_assert(std::is_trivially_destructible_v<PipelineIdentity>);

/// A word an earlier occupant of the slot left, or none did.
[[nodiscard]] bool is_earlier(u32 word, PassSerial serial) noexcept {
    return word == 0 ||
           (word != serial && word % kJournalPassCapacity == serial % kJournalPassCapacity);
}

}  // namespace

const char* pass_progress_name(PassProgress progress) noexcept {
    switch (progress) {
        case PassProgress::NotSubmitted:
            return "not-submitted";
        case PassProgress::NotBegun:
            return "not-begun";
        case PassProgress::Running:
            return "running";
        case PassProgress::Completed:
            return "completed";
        case PassProgress::Unreadable:
            break;
    }
    return "unreadable";
}

const char* marker_level_name(MarkerLevel level) noexcept {
    switch (level) {
        case MarkerLevel::Off:
            return "off";
        case MarkerLevel::Passes:
            return "passes";
        case MarkerLevel::DrawGroups:
            break;
    }
    return "passes and draw groups";
}

PassProgress read_progress(const PassRecord& record, const PassMarkers& markers) noexcept {
    const u32 begun = markers.begun;
    const u32 ended = markers.ended;
    if (begun == record.serial && ended == record.serial) {
        return PassProgress::Completed;
    }
    if (!is_earlier(ended, record.serial)) {
        return PassProgress::Unreadable;
    }
    if (begun == record.serial) {
        return PassProgress::Running;
    }
    if (!is_earlier(begun, record.serial)) {
        return PassProgress::Unreadable;
    }
    return record.timeline == 0 ? PassProgress::NotSubmitted : PassProgress::NotBegun;
}

DeviceJournal::~DeviceJournal() {
    if (records_ != nullptr) {
        allocator_->deallocate(records_, kRecordBytes, alignof(PassRecord));
    }
    if (pipelines_ != nullptr) {
        allocator_->deallocate(pipelines_, kPipelineBytes, alignof(PipelineIdentity));
    }
}

u32 DeviceJournal::slots_used() const noexcept {
    return static_cast<u32>(
        std::min<u64>(next_.load(std::memory_order_acquire), kJournalPassCapacity));
}

Status DeviceJournal::create() noexcept {
    if (Status sized = host_words_.resize(kMarkerWordCount); !sized) {
        return sized;
    }
    records_ = static_cast<PassRecord*>(allocator_->allocate(kRecordBytes, alignof(PassRecord)));
    pipelines_ = static_cast<PipelineIdentity*>(
        allocator_->allocate(kPipelineBytes, alignof(PipelineIdentity)));
    if (records_ == nullptr || pipelines_ == nullptr) {
        return fail(ErrorCode::OutOfMemory, "no memory for the device's journal");
    }
    std::ranges::fill(host_words_, 0U);
    attach(host_words_.data(), MarkerLevel::Off);
    return ok();
}

void DeviceJournal::attach(u32* words, MarkerLevel level) noexcept {
    words_ = words != nullptr ? words : host_words_.data();
    level_ = level;
}

PassRecord* DeviceJournal::find(PassSerial serial) const noexcept {
    if (serial == 0 || (serial - 1U) % kJournalPassCapacity >= slots_used()) {
        return nullptr;
    }
    PassRecord* const record = records_ + ((serial - 1U) % kJournalPassCapacity);
    return record->serial == serial ? record : nullptr;
}

PassSerial DeviceJournal::reserve(QueueKind queue, u64 frame, u32 count) noexcept {
    if (level_ == MarkerLevel::Off || count == 0 || count > kJournalPassCapacity ||
        records_ == nullptr) {
        return 0;
    }
    u64 first = next_.fetch_add(count, std::memory_order_relaxed);
    if ((first % kSerials) + count > kSerials) {
        // The range would straddle the wrap, and a caller counts up from the first. The records
        // skipped here keep their passes.
        first = next_.fetch_add(count, std::memory_order_relaxed);
    }
    for (u32 index = 0; index < count; ++index) {
        const u64 ordinal = first + index;
        PassRecord* const slot = records_ + (ordinal % kJournalPassCapacity);
        if (ordinal < kJournalPassCapacity) {
            ::new (static_cast<void*>(slot)) PassRecord();
        }
        PassRecord& record = *slot;
        record.ordinal = ordinal + 1;
        record.serial = static_cast<PassSerial>((ordinal % kSerials) + 1);
        record.frame = frame;
        record.timeline = 0;
        record.queue = queue;
        record.name.text[0] = '\0';
        record.group_count = 0;
        record.use_count = 0;
        record.barrier_count = 0;
    }
    return static_cast<PassSerial>((first % kSerials) + 1);
}

void DeviceJournal::name_pass(PassSerial serial, const char* name) noexcept {
    if (PassRecord* record = find(serial); record != nullptr) {
        record->name.assign(name);
    }
}

void DeviceJournal::note_use(PassSerial serial, const JournalUse& use) noexcept {
    PassRecord* record = find(serial);
    if (record == nullptr) {
        return;
    }
    if (record->use_count < kJournalUsesPerPass) {
        record->uses[record->use_count] = use;
    }
    ++record->use_count;
}

void DeviceJournal::note_barrier(PassSerial serial, const char* resource, const char* from,
                                 const char* to, bool ownership_transfer) noexcept {
    PassRecord* record = find(serial);
    if (record == nullptr) {
        return;
    }
    if (record->barrier_count < kJournalBarriersPerPass) {
        JournalBarrier& barrier = record->barriers[record->barrier_count];
        barrier.resource.assign(resource);
        barrier.from = from;
        barrier.to = to;
        barrier.ownership_transfer = ownership_transfer;
    }
    ++record->barrier_count;
}

u32 DeviceJournal::note_pipeline(PassSerial serial, u32 pipeline) noexcept {
    PassRecord* record = find(serial);
    if (record == nullptr) {
        return 0;
    }
    const u32 count = record->group_count;
    if (count != 0 && count <= kJournalGroupsPerPass && record->groups[count - 1] == pipeline) {
        return 0;
    }
    if (count < kJournalGroupsPerPass) {
        record->groups[count] = pipeline;
    }
    record->group_count = count + 1;
    return record->group_count;
}

void DeviceJournal::note_submitted(PassSerial first, u32 count, u64 timeline) noexcept {
    for (u32 index = 0; first != 0 && index < count; ++index) {
        if (PassRecord* record = find(first + index); record != nullptr) {
            record->timeline = timeline;
        }
    }
}

u32 DeviceJournal::register_pipeline(const PipelineIdentity& identity) noexcept {
    const std::lock_guard<std::mutex> lock(pipeline_mutex_);
    for (u32 index = 0; index < pipeline_count_; ++index) {
        if (pipelines_[index].code_hash == identity.code_hash &&
            std::strcmp(pipelines_[index].name.text, identity.name.text) == 0) {
            return index + 1;
        }
    }
    if (pipelines_ == nullptr || pipeline_count_ >= kJournalPipelineCapacity) {
        return 0;
    }
    ::new (static_cast<void*>(pipelines_ + pipeline_count_)) PipelineIdentity(identity);
    return ++pipeline_count_;
}

const PipelineIdentity* DeviceJournal::pipeline(u32 number) const noexcept {
    const std::lock_guard<std::mutex> lock(pipeline_mutex_);
    return number != 0 && number <= pipeline_count_ ? &pipelines_[number - 1] : nullptr;
}

PassMarkers DeviceJournal::markers(PassSerial serial) const noexcept {
    PassMarkers out;
    if (serial == 0 || words_ == nullptr) {
        return out;
    }
    // Volatile: the device writes this memory behind the compiler's back.
    const volatile u32* from = words_ + marker_index(serial, MarkerWord::Begun);
    out.begun = from[0];
    out.ended = from[1];
    return out;
}

u32 DeviceJournal::running_group(const PassRecord& record) const noexcept {
    const u32 marked = std::min(record.group_count, kJournalGroupsPerPass);
    const volatile u32* from = words_;
    // The device reads ahead: it may have reached group five with group three still drawing. The
    // first that has not completed is the one everything after it waits for.
    for (u32 group = 1; group <= marked; ++group) {
        if (from[marker_index(record.serial, MarkerWord::GroupEnded, group)] != record.serial) {
            const u32 begun = from[marker_index(record.serial, MarkerWord::GroupBegun, group)];
            // Between two groups, the one it had just finished is the nearest there is.
            return begun == record.serial ? group : group - 1;
        }
    }
    // Every marked group completed. With more than are marked, the words do not say.
    return record.group_count == marked ? marked : 0;
}

u64 DeviceJournal::progress_sum() const noexcept {
    u64 sum = 0;
    const volatile u32* from = words_;
    for (u32 index = 0; from != nullptr && index < kMarkerWordCount; ++index) {
        sum += from[index];
    }
    return sum;
}

void DeviceJournal::write_word(PassSerial serial, MarkerWord word, u32 value, u32 group) noexcept {
    if (serial != 0 && words_ != nullptr) {
        volatile u32* to = words_ + marker_index(serial, word, group);
        *to = value;
    }
}

void DeviceJournal::write_groups(PassSerial serial, u32 begun, u32 ended) noexcept {
    for (u32 group = 1; group <= std::min(begun, kJournalGroupsPerPass); ++group) {
        write_word(serial, MarkerWord::GroupBegun, serial, group);
        if (group <= ended) {
            write_word(serial, MarkerWord::GroupEnded, serial, group);
        }
    }
}

Span<const PassRecord* const> DeviceJournal::in_order() noexcept {
    usize count = 0;
    for (u32 slot = 0; slot < slots_used(); ++slot) {
        ordered_[count++] = records_ + slot;
    }
    std::sort(ordered_, ordered_ + count,
              [](const PassRecord* a, const PassRecord* b) { return a->ordinal < b->ordinal; });
    return {ordered_, count};
}

}  // namespace cy::rhi
