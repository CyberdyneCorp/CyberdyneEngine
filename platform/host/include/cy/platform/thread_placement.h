// SPDX-License-Identifier: MIT
// The main thread kept on a hybrid processor's fast cores while a game plays.
//
//   cy::MainThreadPlacement cores;          // on the thread that runs the frames
//   cores.place();                          // once everything the game starts with has started
//   ... each frame: cores.tick(now);
//   cores.release();                        // or the destructor
//
// THE GENTLEST MEANS EACH SYSTEM HAS. Linux: the thread's affinity, set to all the fast cores.
// Windows: the thread's selected CPU sets, which the scheduler prefers and may leave. macOS and iOS
// have no way to name a core: the thread asks for the user-interactive quality of service.
//
// THE MAIN THREAD ONLY. On Linux a thread starts with the affinity of the one that made it, so
// everything the main thread starts afterwards (workers, the audio device's thread, a driver's)
// would be kept off the slow cores too. Two things give such a thread the whole machine back: the C
// library's default thread attributes, which cover a thread made without attributes from its first
// instruction, and `tick`, which once a second looks for the others. A thread that chose the same
// cores for itself after `place` cannot be told from one that inherited them, and is freed as well.
//
// NOT WHEN THEY ARE CROWDED. An affinity cannot be left, so where something else keeps the fast
// cores busy the thread would wait for one while the others stand idle. `tick` reads how long it
// has waited (Linux), and gives it the machine back for ten seconds or more when that is a tenth of
// the time.
//
// `std::thread::hardware_concurrency` counts the CALLING thread's processors on Linux: a job system
// sized after `place` would count the fast ones alone. Start it before.
//
// NEVER WIDER THAN WHAT WAS GIVEN. A process that was already restricted (taskset, a launcher, a
// container, a processor quota) is left as it is, as is a machine with one kind of core or one that
// does not say (cy/core/platform/core_classes.h).

#pragma once

#include <cy/core/base/types.h>
#include <cy/core/platform/core_classes.h>

#include <memory>

namespace cy {

namespace cores {
class HostThread;
class CrowdWatch;
enum class CrowdMove : u8;
}  // namespace cores

enum class PlacementOutcome : u8 {
    /// Nobody asked.
    Off,
    /// The main thread is kept on, or preferred on, the fast cores.
    Placed,
    /// `CoreVerdict`'s reasons to change nothing.
    OneKind,
    Unknown,
    Restricted,
    TooFew,
    /// The operating system would not.
    Refused,
};

/// One word for a report: "fast", or why not.
[[nodiscard]] const char* placement_outcome_name(PlacementOutcome outcome) noexcept;

struct PlacementReport {
    PlacementOutcome outcome = PlacementOutcome::Off;
    /// What placed the thread: "affinity", "cpu-sets", "qos", or "none".
    const char* means = "none";
    /// The fast cores and how many processors the thread had before. Unset on macOS, where cores
    /// have no numbers.
    CpuSet fast;
    u32 processors = 0;
    /// Threads that had inherited the main thread's cores and were given the machine back.
    u32 freed = 0;
    /// Times the thread left crowded fast cores for a while.
    u32 aside = 0;
};

/// "main=fast cpus=0-15 of=24 means=affinity freed=2 aside=0", or "main=restricted ..." where
/// nothing was changed: a run's report of it. NUL-terminated, cut when it does not fit.
void format_placement(const PlacementReport& report, char* buffer, usize capacity) noexcept;

class MainThreadPlacement {
public:
    MainThreadPlacement() noexcept;
    /// Releases.
    ~MainThreadPlacement();

    MainThreadPlacement(const MainThreadPlacement&) = delete;
    MainThreadPlacement& operator=(const MainThreadPlacement&) = delete;

    /// Place the calling thread, or change nothing and say why. Once; a second call reports.
    const PlacementReport& place() noexcept;
    /// Once a frame, on the placed thread, with a clock that does not go back.
    void tick(Nanoseconds now) noexcept;
    /// Give the thread back what it had. On the placed thread. Idempotent; the report stays.
    void release() noexcept;

    [[nodiscard]] const PlacementReport& report() const noexcept { return report_; }

private:
    void make_room(cores::CrowdMove move) noexcept;

    /// Set exactly while the thread is placed.
    std::unique_ptr<cores::HostThread> host_;
    std::unique_ptr<cores::CrowdWatch> crowd_;
    PlacementReport report_;
    Nanoseconds next_look_ = 0;
};

}  // namespace cy
