#pragma once
// SPDX-License-Identifier: MIT
// What the device was asked to do, kept so that a lost device can be asked what it was doing.
//
// `diagnostics-profiling-and-crash` — "Graphics device diagnostics": on device loss the engine
// captures the render graph as built, the last submitted and last completed passes, the pipelines,
// the resources and their states and the barriers, and names the pass and the pipeline most likely
// responsible. `"Device removed" alone SHALL NOT be considered a diagnosis.`
//
// TWO HALVES. The host half is this journal: one record per render-graph pass, in a ring allocated
// with the device, written while the pass is recorded. The device half is a small host-visible
// buffer of MARKERS the device writes as it executes: a pair of words per pass, and a pair for each
// of its draw groups. After a loss the buffer is still readable — the memory is the host's — and a
// record beside its words says whether that pass had completed, was running, or had not begun.
//
//   begun, ended              the pass's serial, written when the device reaches the pass, and when
//                             everything before that point has completed
//   group begun, group ended  the same, for one draw group
//
// EVERY WORD IS WRITTEN ONCE by the pass that owns it. Two writes of one word would need a barrier
// between them, which a render pass does not admit, and Vulkan's synchronisation says so.
//
// A DRAW GROUP is what a pass draws or dispatches with one pipeline. A pass that binds five
// pipelines is five groups, so the markers name the pipeline and not only the pass.
//
// A SERIAL IS NEVER REUSED while the record is alive, and that is what lets frames overlap. The
// ring's slot is the serial modulo its capacity, so a word that is not this record's own value is
// either an earlier occupant's — the pass has not begun — or it is neither, and the word is
// reported as unreadable rather than guessed at.

#include <cy/backends/rhi/pipeline.h>
#include <cy/backends/rhi/types.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>

#include <atomic>
#include <mutex>

namespace cy::rhi {

inline constexpr u32 kJournalPassCapacity = 512;
inline constexpr u32 kJournalGroupsPerPass = 64;
inline constexpr u32 kJournalUsesPerPass = 12;
inline constexpr u32 kJournalBarriersPerPass = 12;
inline constexpr u32 kJournalPipelineCapacity = 4096;
inline constexpr u32 kMarkerWordsPerPass = 2 + (2 * kJournalGroupsPerPass);
inline constexpr u32 kMarkerWordCount = kJournalPassCapacity * kMarkerWordsPerPass;

/// Names the pass a command belongs to. Zero is no pass.
using PassSerial = u32;

/// Which of a pass's words.
enum class MarkerWord : u8 { Begun = 0, Ended, GroupBegun, GroupEnded };

/// Where in the marker buffer a word is, in words. `group` is read for a group's words only, and is
/// from 1 to kJournalGroupsPerPass.
[[nodiscard]] constexpr u32 marker_index(PassSerial serial, MarkerWord word,
                                         u32 group = 1) noexcept {
    const u32 pair = word >= MarkerWord::GroupBegun ? 2U * (group - 1U) : 0U;
    return (((serial - 1U) % kJournalPassCapacity) * kMarkerWordsPerPass) + pair +
           static_cast<u32>(word);
}

/// A copy of a name, cut to what fits. The caller's may not outlive the frame.
template <u32 Capacity>
struct JournalName {
    char text[Capacity] = {};
    void assign(const char* source) noexcept {
        u32 index = 0;
        for (; source != nullptr && source[index] != '\0' && index + 1 < Capacity; ++index) {
            text[index] = source[index];
        }
        text[index] = '\0';
    }
};

/// A pipeline as a report names it. Kept for the device's life: a pipeline destroyed after its last
/// submission is still the one the device was running.
struct PipelineIdentity {
    JournalName<64> name;
    JournalName<48> shaders[2];  // vertex and fragment, or the compute shader
    u64 code_hash = 0;           // of the shaders' code
};

/// One resource a pass declared, and how it uses it — which is the state it is in while the pass
/// runs. `access` and `format` are the RHI's own literals.
struct JournalUse {
    JournalName<40> resource;
    const char* access = "";
    const char* format = "";  // empty for a buffer
    u32 width = 0;
    u32 height = 0;
    u64 bytes = 0;  // buffers only
    bool write = false;
};

/// One barrier recorded before the pass, as the change of state it makes.
struct JournalBarrier {
    JournalName<40> resource;
    const char* from = "";
    const char* to = "";
    bool ownership_transfer = false;
};

/// One recorded pass.
struct PassRecord {
    u64 ordinal = 0;  // order of recording since the device was made, from 1; zero is unused
    PassSerial serial = 0;
    u64 frame = 0;
    u64 timeline = 0;  // the value its submission signals; zero until it is submitted
    QueueKind queue = QueueKind::Graphics;
    JournalName<64> name;
    u32 group_count = 0;
    u32 use_count = 0;
    u32 barrier_count = 0;                   // these three count past what is stored
    u32 groups[kJournalGroupsPerPass] = {};  // pipelines, as `DeviceJournal::pipeline` numbers them
    JournalUse uses[kJournalUsesPerPass];
    JournalBarrier barriers[kJournalBarriersPerPass];
};

enum class PassProgress : u8 {
    NotSubmitted = 0,
    NotBegun,
    Running,
    Completed,
    Unreadable,  // its words are neither this pass's nor an earlier one's
};
[[nodiscard]] const char* pass_progress_name(PassProgress progress) noexcept;

/// A pass's own two words, copied once and read as one.
struct PassMarkers {
    u32 begun = 0;
    u32 ended = 0;
};
[[nodiscard]] PassProgress read_progress(const PassRecord& record,
                                         const PassMarkers& markers) noexcept;

/// How finely a device marks what it executes.
enum class MarkerLevel : u8 {
    Off = 0,
    Passes,
    /// And each draw group inside a pass. A device without markers of its own marks passes only.
    DrawGroups,
};
[[nodiscard]] const char* marker_level_name(MarkerLevel level) noexcept;

class DeviceJournal {
public:
    explicit DeviceJournal(Allocator& allocator) noexcept
        : allocator_(&allocator), host_words_(allocator) {}
    ~DeviceJournal();
    DeviceJournal(const DeviceJournal&) = delete;
    DeviceJournal& operator=(const DeviceJournal&) = delete;
    DeviceJournal(DeviceJournal&&) = delete;
    DeviceJournal& operator=(DeviceJournal&&) = delete;

    /// Everything the journal will ever hold is allocated here: a loss may be the consequence of
    /// memory running out, and the frame is no place to allocate. Allocated and not touched: a
    /// device that records ten passes pays for ten.
    [[nodiscard]] Status create() noexcept;

    /// Where the device writes its words, and what it can mark. Without a call the words are the
    /// journal's own, which only a device that executes nothing uses.
    void attach(u32* words, MarkerLevel level) noexcept;
    [[nodiscard]] MarkerLevel level() const noexcept { return level_; }

    // --- While recording. Safe from several threads, each on passes of its own. ------------------

    /// Take `count` consecutive records for one submission's passes. Zero when marking is off.
    [[nodiscard]] PassSerial reserve(QueueKind queue, u64 frame, u32 count) noexcept;
    void name_pass(PassSerial serial, const char* name) noexcept;
    void note_use(PassSerial serial, const JournalUse& use) noexcept;
    void note_barrier(PassSerial serial, const char* resource, const char* from, const char* to,
                      bool ownership_transfer) noexcept;
    /// The pass binds a pipeline. Returns the draw group that starts, or zero when it is the one
    /// already bound.
    [[nodiscard]] u32 note_pipeline(PassSerial serial, u32 pipeline) noexcept;
    void note_submitted(PassSerial first, u32 count, u64 timeline) noexcept;
    void note_resolution(Extent2D extent) noexcept { resolution_ = extent; }

    /// Remember a pipeline, once per name and state. Returns its number, from 1; zero when the
    /// table is full.
    [[nodiscard]] u32 register_pipeline(const PipelineIdentity& identity) noexcept;

    // --- After a loss ----------------------------------------------------------------------------

    [[nodiscard]] const PipelineIdentity* pipeline(u32 number) const noexcept;
    [[nodiscard]] Extent2D resolution() const noexcept { return resolution_; }
    [[nodiscard]] PassMarkers markers(PassSerial serial) const noexcept;
    /// The draw group a running pass was in, from 1; zero when its words do not say.
    [[nodiscard]] u32 running_group(const PassRecord& record) const noexcept;
    [[nodiscard]] const PassRecord* record(PassSerial serial) const noexcept {
        return find(serial);
    }
    /// The records still held, oldest first.
    [[nodiscard]] Span<const PassRecord* const> in_order() noexcept;
    /// A sum over every word, which changes while the device makes progress.
    [[nodiscard]] u64 progress_sum() const noexcept;

    /// Write a word as the device would. The null device executes with it, and an injected loss
    /// stops part way with it.
    void write_word(PassSerial serial, MarkerWord word, u32 value, u32 group = 1) noexcept;
    /// The same for a pass's first groups: `begun` of them reached, `ended` of them completed.
    void write_groups(PassSerial serial, u32 begun, u32 ended) noexcept;

    /// Set once, by the first call that saw the device lost. False when it already was.
    [[nodiscard]] bool mark_lost() noexcept {
        return !lost_.exchange(true, std::memory_order_acq_rel);
    }
    [[nodiscard]] bool lost() const noexcept { return lost_.load(std::memory_order_acquire); }

private:
    /// The record of a pass still held, or null.
    [[nodiscard]] PassRecord* find(PassSerial serial) const noexcept;
    /// How many of the ring's slots have held a record. The rest are raw memory.
    [[nodiscard]] u32 slots_used() const noexcept;

    Allocator* allocator_ = nullptr;
    PassRecord* records_ = nullptr;
    PipelineIdentity* pipelines_ = nullptr;
    u32 pipeline_count_ = 0;
    Array<u32> host_words_;
    const PassRecord* ordered_[kJournalPassCapacity] = {};
    u32* words_ = nullptr;
    std::atomic<u64> next_{0};
    mutable std::mutex pipeline_mutex_;
    std::atomic<bool> lost_{false};
    Extent2D resolution_{};
    MarkerLevel level_ = MarkerLevel::Off;
};

}  // namespace cy::rhi
