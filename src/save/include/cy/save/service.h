#pragma once
// Capturing on the main thread, writing in the background. Task 6.2.
//
// `save-and-persistence` — "Consistent snapshots and background writing": a save is taken from a
// **tick-consistent** view of authoritative state captured at a commit boundary; serialisation,
// compression and writing proceed in the background while simulation continues; the main-thread
// cost of the capture is bounded and budgeted; and **the simulation is not paused for the duration
// of a save**.
//
// TWO THREADS AND ONE HANDOVER. `begin_save()` runs on the caller's thread — the main thread, at a
// commit boundary — and does one thing: it clones the overlay's records into a buffer this service
// owns. Everything after that (encoding, hashing, verification, the manifest, the switch) happens
// on the async service's thread, which is the only thread in this engine where blocking is legal:
// `core-jobs-and-concurrency` refuses a blocking region on a job worker, and file I/O is a blocking
// region. The engine's own asset system reaches the filesystem the same way and for the same
// reason.
//
// WHAT THE CAPTURE COSTS. The specification requires the bounded main-thread cost to be achieved
// "by exploiting chunked storage — versioning or copy-on-write of the chunks that hold persistent
// state — rather than by copying the world". The service keeps ONE snapshot for its whole life and
// refreshes it with `Overlay::refresh_snapshot()`: every region carries a version stamped by each
// change, and a region whose version equals the one the snapshot already holds is kept without
// being read. The capture copies the regions that changed since the previous save and nothing
// else, and `last_capture()` says how many that was against the budget the game set.
//
// WHICH DIRTY FLAGS A COMMITTED SAVE CLEARS. A save that is captured, written and committed makes
// its captured records clean — but changes made DURING the write are not part of it, and clearing
// the live overlay when the write lands would silently drop them. `clear_committed()` clears a
// region or fragment only when its version still equals the one the committed snapshot holds, so a
// change made mid-write keeps its flag and goes into the next save.
//
// TEARDOWN IS A TESTED PATH, NOT AN AFTERTHOUGHT. `shutdown()` waits for an in-flight write and is
// idempotent, and the destructor calls it. M5.5's gate found this engine's first real defect in a
// subsystem torn down while a worker was still inside it, so src/save/tests/ destroys a service
// mid-write, repeatedly, rather than only after a quiet frame.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/jobs/async.h>
#include <cy/core/jobs/job_system.h>
#include <cy/save/archive.h>
#include <cy/save/overlay.h>

#include <atomic>

namespace cy::save {

/// What a requested save writes.
enum class SaveKind : u8 {
    /// A full generation: every region, a manifest, and the atomic switch.
    Checkpoint = 0,
    /// The dirty regions appended to the active generation's journal. Cheap and frequent.
    Journal = 1,
};

const char* save_kind_name(SaveKind kind) noexcept;

/// The main-thread budget of one capture. A capture over budget still completes — refusing to save
/// is worse than a slow frame — and is counted, so a game that outgrows its budget finds out.
struct CaptureBudget {
    /// Entries a capture may copy. Zero is unbounded.
    u32 entries = 0;
    /// Nanoseconds a capture may take on the calling thread. Zero is unbounded.
    i64 nanoseconds = 0;
};

/// What the last capture did on the calling thread.
struct CaptureReport {
    SnapshotReport snapshot;
    i64 nanoseconds = 0;
    bool within_budget = true;
};

/// What one completed save did.
struct SaveOutcome {
    SaveKind kind = SaveKind::Checkpoint;
    /// The generation committed, or the one the journal extends.
    u32 generation = 0;
    bool succeeded = false;
    /// Set when it did not. `code` is `ErrorCode::None` on success.
    Error error;
    /// How many regions and entries the capture carried.
    u32 regions = 0;
    u32 entries = 0;
};

class SaveService {
public:
    explicit SaveService(Allocator& allocator = current_allocator()) noexcept
        : captured_(allocator) {}

    SaveService(const SaveService&) = delete;
    SaveService& operator=(const SaveService&) = delete;
    ~SaveService();

    /// Attach to the running job system, the async service and an open archive. None is owned.
    [[nodiscard]] Status start(jobs::JobSystem& jobs, jobs::AsyncService& async,
                               SaveArchive& archive, const SaveIdentity& identity) noexcept;

    /// Wait for an in-flight write and detach. Idempotent, and called by the destructor.
    void shutdown() noexcept;

    [[nodiscard]] bool is_running() const noexcept { return jobs_ != nullptr; }

    /// Capture `live` and start writing it. Fails with `Unavailable` while a save is in flight:
    /// two overlapping saves would race for the pointer, and refusing is what a game does with an
    /// autosave that arrives while a manual save is still writing.
    [[nodiscard]] Status begin_save(const Overlay& live, SaveKind kind) noexcept;

    [[nodiscard]] bool is_saving() const noexcept;

    /// Clear the dirty flags of what the last committed save captured and nothing changed since.
    /// Call it after `take_outcome()` reports success; refused while a save is in flight, and when
    /// the last save did not succeed. Returns how many regions and fragments it cleared.
    [[nodiscard]] Expected<usize, Error> clear_committed(Overlay& live) noexcept;

    void set_capture_budget(const CaptureBudget& budget) noexcept { budget_ = budget; }
    [[nodiscard]] const CaptureBudget& capture_budget() const noexcept { return budget_; }
    [[nodiscard]] const CaptureReport& last_capture() const noexcept { return last_capture_; }
    /// Captures that went over the budget since the service was constructed.
    [[nodiscard]] u64 captures_over_budget() const noexcept { return over_budget_; }

    /// Wait for the in-flight write. Runs other ready tasks rather than blocking a worker.
    void wait() noexcept;

    /// The last completed save, or nothing when none has completed since the last call.
    [[nodiscard]] Expected<SaveOutcome, Error> take_outcome() noexcept;

    [[nodiscard]] u64 saves_started() const noexcept { return started_; }
    [[nodiscard]] u64 saves_completed() const noexcept {
        return completed_.load(std::memory_order_relaxed);
    }
    [[nodiscard]] u64 saves_failed() const noexcept {
        return failed_.load(std::memory_order_relaxed);
    }
    /// Nanoseconds the last capture cost on the calling thread. The budgeted number.
    [[nodiscard]] i64 last_capture_ns() const noexcept { return last_capture_ns_; }

private:
    static void write_operation(void* user) noexcept;
    void perform_write() noexcept;

    jobs::JobSystem* jobs_ = nullptr;
    jobs::AsyncService* async_ = nullptr;
    SaveArchive* archive_ = nullptr;
    SaveIdentity identity_;

    /// The snapshot the background thread reads. Owned here for the service's whole life, so each
    /// capture refreshes only what changed; written only by `begin_save`, never while a save is in
    /// flight.
    Overlay captured_;
    CaptureBudget budget_;
    CaptureReport last_capture_;
    u64 over_budget_ = 0;
    std::atomic<bool> last_succeeded_{false};
    SaveKind kind_ = SaveKind::Checkpoint;
    jobs::JobHandle in_flight_;
    /// Written by the writing thread, read by the caller's. `outcome_pending_` is the release/
    /// acquire pair that publishes it: a reader that sees the flag sees the outcome beside it.
    SaveOutcome outcome_;
    std::atomic<bool> outcome_pending_{false};

    u64 started_ = 0;
    std::atomic<u64> completed_{0};
    std::atomic<u64> failed_{0};
    i64 last_capture_ns_ = 0;
};

}  // namespace cy::save
