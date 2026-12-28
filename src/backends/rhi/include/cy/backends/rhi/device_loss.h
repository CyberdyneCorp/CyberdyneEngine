#pragma once
// SPDX-License-Identifier: MIT
// What a lost device's report says, and how it is written.
//
// `diagnostics-profiling-and-crash` — "Graphics device diagnostics". A backend that sees its device
// lost fills a `DeviceFault` with what its driver told it and calls `report_device_loss` once. The
// report is the engine's crash report, in the same place and format, with a `[graphics]` section:
// the pass and the pipeline most likely responsible, every queue's state, the passes that had
// completed, were running and had not begun, the resources and barriers of the frame, the memory,
// and the driver's own fault data where it has any.

#include <cy/backends/rhi/device_journal.h>
#include <cy/backends/rhi/types.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>

namespace cy::rhi {

class Device;

enum class LossKind : u8 {
    /// The API said the device is lost.
    Reported = 0,
    /// It said nothing: work was pending, and neither a queue nor a marker moved for the whole of
    /// the device's hang limit.
    Hang,
    /// A test asked for it. Nothing happened to the device, and the report says so.
    Injected,
};
/// A loss's reason, `reported` being the API's own name for it.
[[nodiscard]] const char* loss_reason(LossKind kind, const char* reported) noexcept;

struct FaultAddress {
    const char* kind = "";  // a literal
    u64 address = 0;
    /// The address is known to within this many bytes. Zero when the driver did not say.
    u64 precision = 0;
};

struct VendorFault {
    JournalName<96> description;
    u64 code = 0;
    u64 data = 0;
};

struct QueueProgress {
    bool present = false;
    u64 submitted = 0;
    u64 completed = 0;
    /// False when the queue could not be asked. `completed` is then meaningless.
    bool completed_known = false;
};

inline constexpr u32 kMaxFaultAddresses = 8;
inline constexpr u32 kMaxVendorFaults = 8;

struct DeviceFault {
    LossKind kind = LossKind::Reported;
    /// The engine's call that saw it, and the API's own result. Literals.
    const char* where = "";
    const char* reason = "";
    i64 code = 0;
    QueueProgress queues[kQueueKindCount];
    /// What writes the markers: an extension's name, or how it is done without one.
    const char* marker_source = "";

    /// Whether the driver has a fault report at all, and what it held.
    const char* fault_source = "";  // empty when the driver has none
    JournalName<256> description;
    FaultAddress addresses[kMaxFaultAddresses];
    u32 address_count = 0;
    VendorFault vendors[kMaxVendorFaults];
    u32 vendor_count = 0;
};

/// The pass and pipeline a report names, and why. `pass` is null only when nothing was marked.
struct Suspect {
    const PassRecord* pass = nullptr;
    PassProgress progress = PassProgress::NotSubmitted;
    u32 group = 0;  // from 1; zero when the draw group is not known
    const PipelineIdentity* pipeline = nullptr;
    /// Why this one, as a sentence. A literal.
    const char* because = "";
};
/// The oldest running pass; failing one, the first submitted pass that had not begun; failing that,
/// the last that completed.
[[nodiscard]] Suspect find_suspect(DeviceJournal& journal) noexcept;

/// The `[graphics]` section's text into `out`, always terminated. Returns its length. What does not
/// fit is cut at a line, and the last line says so.
[[nodiscard]] usize render_loss_section(Device& device, DeviceJournal& journal,
                                        const DeviceFault& fault, char* out,
                                        usize capacity) noexcept;

/// What every call on a lost device answers.
[[nodiscard]] Error device_lost_error() noexcept;

/// Log the loss, and write the report where the process's crash reports go. Without a crash handler
/// there is no such place, and the loss is logged alone.
void report_device_loss(Allocator& allocator, Device& device, DeviceJournal& journal,
                        const DeviceFault& fault) noexcept;

/// Ends a device early, as a test does. See `DeviceDescription::injected_loss`.
struct InjectedLoss {
    /// The submission, counted from 1 over the device's life, that is lost instead of executed.
    /// Zero injects nothing.
    u64 at_submission = 0;
    /// How far into its passes the device is said to have come: this many completed, and the next
    /// one running in this draw group. A submission of fewer passes completes them all.
    u32 completed_passes = 0;
    u32 running_group = 1;
    /// Leave the running pass's first word half written.
    bool torn = false;
};
/// The environment variable that asks any program for one: `<submission>[:<completed passes>[:<draw
/// group>[:torn]]]`. Read by `create_device` when the description asks for none, so a packaged game
/// can be shown losing its device without being built for it.
inline constexpr const char* kLoseDeviceVariable = "CY_RHI_LOSE_DEVICE";
/// False, leaving `out` alone, for text that is not one.
[[nodiscard]] bool parse_injected_loss(const char* text, InjectedLoss& out) noexcept;
/// `off`, `passes` or `draws` (`MarkerLevel`), over what the program asked for: what a player's
/// support or a measurement changes without a build.
inline constexpr const char* kMarkersVariable = "CY_RHI_MARKERS";
[[nodiscard]] bool parse_marker_level(const char* text, MarkerLevel& out) noexcept;
/// Write the markers of `[first, first + count)` as `loss` describes.
void write_injected_markers(DeviceJournal& journal, const InjectedLoss& loss, PassSerial first,
                            u32 count) noexcept;

/// Watches a wait that has no limit of its own. A device that is working moves a queue or a marker;
/// one that moves neither for `limit_ns` of waiting is hung.
///
/// COUNTED IN WAITS, NOT BY A CLOCK. Every slice is a wait that ran its whole length and saw the
/// device still pending, so a machine that slept, or a debugger that held the process, adds
/// nothing.
class HangWatch {
public:
    static constexpr u64 kSliceNs = 100'000'000ULL;

    explicit HangWatch(u64 limit_ns) noexcept : limit_ns_(limit_ns) {}
    /// A slice ended with the work still pending. True when the device is to be called hung.
    [[nodiscard]] bool slice_expired(u64 progress) noexcept;

private:
    u64 limit_ns_ = 0;
    u64 idle_ns_ = 0;
    u64 last_ = ~0ULL;
};

/// The limit a device uses when its description names none: ten seconds for a graphics processor,
/// two minutes for a software device, whose one pass may honestly take many seconds.
[[nodiscard]] u64 default_hang_limit_ns(bool software) noexcept;

}  // namespace cy::rhi
