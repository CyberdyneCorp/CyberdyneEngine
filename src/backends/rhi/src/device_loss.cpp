// SPDX-License-Identifier: MIT
// The lost device's section of a crash report.

#include <cy/backends/rhi/device.h>
#include <cy/backends/rhi/device_loss.h>

#include <cy/core/base/diagnostic_sink.h>
#include <cy/core/diagnostics/crash.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace cy::rhi {
namespace {

/// Enough for three frames of a hundred passes with their resources and barriers.
constexpr usize kSectionBytes = 256ULL * 1024ULL;
constexpr char kCut[] = "gpu_truncated: the rest did not fit\n";

/// Lines into a fixed buffer. A line that does not fit is not begun, and nothing after it is.
class Lines {
public:
    Lines(char* out, usize capacity) noexcept : out_(out), capacity_(capacity) {
        if (capacity_ != 0) {
            out_[0] = '\0';
        }
    }

    CY_PRINTF_FORMAT(2, 3) void add(const char* format, ...) noexcept {
        if (cut_ || length_ + sizeof(kCut) >= capacity_) {
            cut();
            return;
        }
        const usize room = capacity_ - length_ - sizeof(kCut);
        std::va_list arguments;
        va_start(arguments, format);
        const int wanted = std::vsnprintf(out_ + length_, room, format, arguments);
        va_end(arguments);
        if (wanted < 0 || std::cmp_greater_equal(wanted, room)) {
            out_[length_] = '\0';
            cut();
            return;
        }
        length_ += static_cast<usize>(wanted);
    }

    [[nodiscard]] usize length() const noexcept { return length_; }

private:
    void cut() noexcept {
        if (!cut_ && length_ + sizeof(kCut) <= capacity_) {
            std::memcpy(out_ + length_, kCut, sizeof(kCut));
            length_ += sizeof(kCut) - 1;
        }
        cut_ = true;
    }

    char* out_;
    usize capacity_;
    usize length_ = 0;
    bool cut_ = false;
};

[[nodiscard]] unsigned long long wide(u64 value) noexcept {
    return value;
}

[[nodiscard]] const char* or_unnamed(const char* name) noexcept {
    return name[0] != '\0' ? name : "<unnamed>";
}

[[nodiscard]] const char* kind_text(LossKind kind) noexcept {
    switch (kind) {
        case LossKind::Reported:
            return "the graphics driver reported the device lost";
        case LossKind::Hang:
            return "the graphics device stopped making progress";
        case LossKind::Injected:
            break;
    }
    return "SIMULATED: a test asked for this loss, and the device is healthy";
}

[[nodiscard]] PassProgress progress_of(const DeviceJournal& journal,
                                       const PassRecord& record) noexcept {
    return read_progress(record, journal.markers(record.serial));
}

/// The draw group a pass was in, and the pipeline it draws with.
void place_group(const DeviceJournal& journal, Suspect& suspect) noexcept {
    const PassRecord& record = *suspect.pass;
    suspect.group = suspect.progress == PassProgress::Running ? journal.running_group(record) : 0;
    // Without a group, one pipeline is still an answer: it is the only one the pass has.
    const u32 only = record.group_count == 1 ? 1U : 0U;
    const u32 at = suspect.group != 0 ? suspect.group : only;
    if (at != 0 && at <= kJournalGroupsPerPass) {
        suspect.pipeline = journal.pipeline(record.groups[at - 1]);
    }
}

void write_pipeline(Lines& out, const char* before, const PipelineIdentity& pipeline) noexcept {
    out.add("%s\"%s\" code=0x%016llx", before, or_unnamed(pipeline.name.text),
            wide(pipeline.code_hash));
    for (const JournalName<48>& shader : pipeline.shaders) {
        if (shader.text[0] != '\0') {
            out.add(" shader=\"%s\"", shader.text);
        }
    }
    out.add("\n");
}

void write_suspect(Lines& out, DeviceJournal& journal) noexcept {
    const Suspect suspect = find_suspect(journal);
    if (suspect.pass == nullptr) {
        out.add("gpu_likely_pass: <none: the device was marking no pass>\n");
        return;
    }
    const PassRecord& pass = *suspect.pass;
    out.add("gpu_likely_pass: \"%s\" on %s, frame %llu, %s\n", or_unnamed(pass.name.text),
            queue_kind_name(pass.queue), wide(pass.frame), pass_progress_name(suspect.progress));
    out.add("gpu_likely_because: %s\n", suspect.because);
    if (suspect.pipeline != nullptr) {
        write_pipeline(out, "gpu_likely_pipeline: ", *suspect.pipeline);
    } else if (pass.group_count == 0) {
        out.add("gpu_likely_pipeline: <none: the pass binds no pipeline>\n");
    } else {
        out.add("gpu_likely_pipeline: <one of the pass's %u, listed below>\n", pass.group_count);
    }
    if (suspect.group != 0) {
        out.add("gpu_likely_draw_group: %u of %u\n", suspect.group, pass.group_count);
    }
}

void write_device(Lines& out, const Device& device, const DeviceJournal& journal,
                  const DeviceFault& fault) noexcept {
    const DeviceCapabilities& capabilities = device.capabilities();
    out.add("gpu_device: %s\n", capabilities.device_name());
    out.add("gpu_vendor_id: 0x%04x\n", capabilities.vendor_id());
    out.add("gpu_driver: %s\n", capabilities.driver_version());
    out.add("gpu_backend: %s\n", backend_kind_name(capabilities.backend()));
    out.add("gpu_frame: %llu\n", wide(device.frame_index()));
    out.add("gpu_frames_in_flight: %u\n", device.frames_in_flight());
    if (journal.resolution().width != 0) {
        out.add("gpu_resolution: %ux%u\n", journal.resolution().width, journal.resolution().height);
    }
    out.add("gpu_markers: %s%s%s\n", marker_level_name(journal.level()),
            fault.marker_source[0] != '\0' ? ", by " : "", fault.marker_source);
}

void write_memory(Lines& out, const Device& device) noexcept {
    const GpuMemoryReport memory = device.memory_report();
    if (memory.device_heap_budget != 0) {
        out.add("gpu_memory: used=%llu budget=%llu heap=%llu\n", wide(memory.device_heap_used),
                wide(memory.device_heap_budget), wide(memory.device_heap_size));
    } else {
        out.add("gpu_memory: <the driver reports no budget>\n");
    }
    out.add("gpu_memory_engine:");
    for (u32 index = 0; index < kGpuMemoryCategoryCount; ++index) {
        out.add(" %s=%llu", gpu_memory_category_name(static_cast<GpuMemoryCategory>(index)),
                wide(memory.live_bytes[index]));
    }
    out.add("\n");
}

void write_driver_fault(Lines& out, const DeviceFault& fault) noexcept {
    if (fault.fault_source[0] == '\0') {
        out.add("gpu_fault: <the driver has no fault report>\n");
        return;
    }
    out.add("gpu_fault: %s, by %s\n",
            fault.description.text[0] != '\0' ? fault.description.text : "no description",
            fault.fault_source);
    for (u32 index = 0; index < std::min(fault.address_count, kMaxFaultAddresses); ++index) {
        const FaultAddress& address = fault.addresses[index];
        out.add("  address 0x%016llx %s, known to %llu bytes\n", wide(address.address),
                address.kind, wide(address.precision));
    }
    for (u32 index = 0; index < std::min(fault.vendor_count, kMaxVendorFaults); ++index) {
        const VendorFault& vendor = fault.vendors[index];
        out.add("  vendor code=0x%llx data=0x%llx \"%s\"\n", wide(vendor.code), wide(vendor.data),
                vendor.description.text);
    }
}

struct QueueCounts {
    u32 of[static_cast<u32>(PassProgress::Unreadable) + 1] = {};
    const PassRecord* last_submitted = nullptr;
    const PassRecord* last_completed = nullptr;
};

[[nodiscard]] QueueCounts count_queue(const DeviceJournal& journal,
                                      Span<const PassRecord* const> passes, QueueKind queue,
                                      u64 first_frame) noexcept {
    QueueCounts counts;
    for (const PassRecord* pass : passes) {
        if (pass->queue != queue) {
            continue;
        }
        const PassProgress progress = progress_of(journal, *pass);
        counts.last_submitted = pass->timeline != 0 ? pass : counts.last_submitted;
        counts.last_completed = progress == PassProgress::Completed ? pass : counts.last_completed;
        counts.of[static_cast<u32>(progress)] += pass->frame >= first_frame ? 1U : 0U;
    }
    return counts;
}

/// The oldest frame with a pass that had not completed: where the listing starts.
[[nodiscard]] u64 first_open_frame(const DeviceJournal& journal,
                                   Span<const PassRecord* const> passes) noexcept {
    for (const PassRecord* pass : passes) {
        if (progress_of(journal, *pass) != PassProgress::Completed) {
            return pass->frame;
        }
    }
    return passes.empty() ? 0 : passes[passes.size() - 1]->frame;
}

void write_queues(Lines& out, const DeviceJournal& journal, const DeviceFault& fault,
                  Span<const PassRecord* const> passes, u64 first_frame) noexcept {
    out.add("\ngpu_queues: work submitted to each, and the passes of frame %llu on\n",
            wide(first_frame));
    for (u32 index = 0; index < kQueueKindCount; ++index) {
        const QueueProgress& queue = fault.queues[index];
        const auto kind = static_cast<QueueKind>(index);
        if (!queue.present) {
            continue;
        }
        const QueueCounts counts = count_queue(journal, passes, kind, first_frame);
        out.add("  %s submitted=%llu completed=", queue_kind_name(kind), wide(queue.submitted));
        if (queue.completed_known) {
            out.add("%llu", wide(queue.completed));
        } else {
            out.add("unknown");
        }
        for (u32 state = 0; state <= static_cast<u32>(PassProgress::Unreadable); ++state) {
            out.add(" %s=%u", pass_progress_name(static_cast<PassProgress>(state)),
                    counts.of[state]);
        }
        out.add("\n");
        for (const auto& [label, pass] :
             {std::pair{"last submitted pass", counts.last_submitted},
              std::pair{"last completed pass", counts.last_completed}}) {
            out.add("    %s: ", label);
            if (pass != nullptr) {
                out.add("\"%s\" frame=%llu submission=%llu\n", or_unnamed(pass->name.text),
                        wide(pass->frame), wide(pass->timeline));
            } else {
                out.add("<none>\n");
            }
        }
    }
}

void write_pass_pipelines(Lines& out, const DeviceJournal& journal,
                          const PassRecord& pass) noexcept {
    const u32 stored = std::min(pass.group_count, kJournalGroupsPerPass);
    for (u32 index = 0; index < stored; ++index) {
        if (const PipelineIdentity* pipeline = journal.pipeline(pass.groups[index]);
            pipeline != nullptr) {
            out.add("    draw group %u", index + 1);
            write_pipeline(out, " pipeline ", *pipeline);
        }
    }
    if (pass.group_count > stored) {
        out.add("    and %u more draw groups\n", pass.group_count - stored);
    }
}

void write_pass_resources(Lines& out, const PassRecord& pass) noexcept {
    const u32 uses = std::min(pass.use_count, kJournalUsesPerPass);
    for (u32 index = 0; index < uses; ++index) {
        const JournalUse& use = pass.uses[index];
        out.add("    %s \"%s\" as %s", use.write ? "writes" : "reads",
                or_unnamed(use.resource.text), use.access);
        if (use.format[0] != '\0') {
            out.add(" %ux%u %s\n", use.width, use.height, use.format);
        } else {
            out.add(" %llu bytes\n", wide(use.bytes));
        }
    }
    if (pass.use_count > uses) {
        out.add("    and %u more resources\n", pass.use_count - uses);
    }
    const u32 barriers = std::min(pass.barrier_count, kJournalBarriersPerPass);
    for (u32 index = 0; index < barriers; ++index) {
        const JournalBarrier& barrier = pass.barriers[index];
        out.add("    barrier before it: \"%s\" %s -> %s%s\n", or_unnamed(barrier.resource.text),
                barrier.from, barrier.to, barrier.ownership_transfer ? ", between two queues" : "");
    }
    if (pass.barrier_count > barriers) {
        out.add("    and %u more barriers\n", pass.barrier_count - barriers);
    }
}

void write_passes(Lines& out, const DeviceJournal& journal, Span<const PassRecord* const> passes,
                  u64 first_frame) noexcept {
    out.add("\ngpu_passes: in the order they were recorded\n");
    for (const PassRecord* pass : passes) {
        if (pass->frame < first_frame) {
            continue;
        }
        const PassMarkers markers = journal.markers(pass->serial);
        const PassProgress progress = read_progress(*pass, markers);
        out.add("  %-13s frame=%llu %s submission=%llu \"%s\"", pass_progress_name(progress),
                wide(pass->frame), queue_kind_name(pass->queue), wide(pass->timeline),
                or_unnamed(pass->name.text));
        if (progress == PassProgress::Unreadable) {
            out.add(" pass=0x%08x begun=0x%08x ended=0x%08x", pass->serial, markers.begun,
                    markers.ended);
        }
        out.add("\n");
    }
    // The graph's detail after the whole list, so that a cut takes detail and never a pass.
    out.add("\ngpu_graph: what each of those passes binds, reads and writes\n");
    for (const PassRecord* pass : passes) {
        if (pass->frame >= first_frame) {
            out.add("  \"%s\" frame=%llu\n", or_unnamed(pass->name.text), wide(pass->frame));
            write_pass_pipelines(out, journal, *pass);
            write_pass_resources(out, *pass);
        }
    }
}

/// The decimal number `text` starts with, and `text` moved past it. False when it starts with none.
[[nodiscard]] bool take_number(const char*& text, u64& out) noexcept {
    if (*text < '0' || *text > '9') {
        return false;
    }
    char* end = nullptr;
    out = std::strtoull(text, &end, 10);
    text = end;
    return true;
}

}  // namespace

const char* loss_reason(LossKind kind, const char* reported) noexcept {
    switch (kind) {
        case LossKind::Injected:
            return "an injected loss";
        case LossKind::Hang:
            return "no queue and no marker moved";
        case LossKind::Reported:
            break;
    }
    return reported;
}

Suspect find_suspect(DeviceJournal& journal) noexcept {
    Suspect running;
    Suspect waiting;
    Suspect completed;
    for (const PassRecord* pass : journal.in_order()) {
        const PassProgress progress = progress_of(journal, *pass);
        const bool ran = progress == PassProgress::Running || progress == PassProgress::Unreadable;
        if (ran && running.pass == nullptr) {
            running = Suspect{pass, progress, 0, nullptr,
                              progress == PassProgress::Running
                                  ? "the oldest pass the device had begun and not completed"
                                  : "the oldest pass whose markers were left half written"};
        } else if (progress == PassProgress::NotBegun && waiting.pass == nullptr) {
            waiting = Suspect{pass, progress, 0, nullptr,
                              "no pass was running: the device stopped before the first submitted "
                              "pass it had not begun, in its barriers or in a wait"};
        } else if (progress == PassProgress::Completed) {
            completed = Suspect{pass, progress, 0, nullptr,
                                "every submitted pass had completed: this is the last of them, and "
                                "the loss is in work outside the render graph"};
        }
    }
    Suspect found = running;
    if (found.pass == nullptr) {
        found = waiting.pass != nullptr ? waiting : completed;
    }
    if (found.pass != nullptr) {
        place_group(journal, found);
    }
    return found;
}

usize render_loss_section(Device& device, DeviceJournal& journal, const DeviceFault& fault,
                          char* out, usize capacity) noexcept {
    Lines lines(out, capacity);
    // The diagnosis first: it is what the file is opened for.
    lines.add("gpu_loss: %s\n", kind_text(fault.kind));
    lines.add("gpu_reason: %s (%lld) from %s\n", fault.reason, static_cast<long long>(fault.code),
              fault.where);
    write_suspect(lines, journal);
    write_driver_fault(lines, fault);
    write_device(lines, device, journal, fault);
    write_memory(lines, device);
    const Span<const PassRecord* const> passes = journal.in_order();
    const u64 first_frame = first_open_frame(journal, passes);
    write_queues(lines, journal, fault, passes, first_frame);
    write_passes(lines, journal, passes, first_frame);
    return lines.length();
}

Error device_lost_error() noexcept {
    return Error{ErrorCode::Internal,
                 "the graphics device was lost; the crash report says what it was doing", 0};
}

void report_device_loss(Allocator& allocator, Device& device, DeviceJournal& journal,
                        const DeviceFault& fault) noexcept {
    const Suspect suspect = find_suspect(journal);
    emit_diagnosticf(DiagnosticSeverity::Error, "rhi",
                     R"(graphics device lost: %s; %s from %s; pass "%s", pipeline "%s")",
                     kind_text(fault.kind), fault.reason, fault.where,
                     suspect.pass != nullptr ? suspect.pass->name.text : "",
                     suspect.pipeline != nullptr ? suspect.pipeline->name.text : "");
    auto* text = static_cast<char*>(allocator.allocate(kSectionBytes, 16));
    char small[2048];
    // A process out of memory still gets the diagnosis, which is the section's first lines.
    char* out = text != nullptr ? text : small;
    const usize capacity = text != nullptr ? kSectionBytes : sizeof(small);
    (void)render_loss_section(device, journal, fault, out, capacity);

    diag::CrashSection section;
    section.name = "graphics";
    section.text = out;
    diag::CrashSignal signal;
    signal.description = "graphics device lost";
    signal.detail = kind_text(fault.kind);
    signal.sections = &section;
    signal.section_count = 1;
    signal.suffix = "graphics";
    (void)diag::write_crash_report(signal);
    if (text != nullptr) {
        allocator.deallocate(text, kSectionBytes, 16);
    }
}

bool parse_injected_loss(const char* text, InjectedLoss& out) noexcept {
    InjectedLoss parsed;
    if (text == nullptr || !take_number(text, parsed.at_submission) || parsed.at_submission == 0) {
        return false;
    }
    for (u32* const field : {&parsed.completed_passes, &parsed.running_group}) {
        const char* after = text + 1;
        u64 value = 0;
        if (*text != ':' || !take_number(after, value)) {
            break;
        }
        *field = static_cast<u32>(std::min<u64>(value, ~0U));
        text = after;
    }
    parsed.torn = std::strcmp(text, ":torn") == 0;
    if (!parsed.torn && *text != '\0') {
        return false;
    }
    out = parsed;
    return true;
}

bool parse_marker_level(const char* text, MarkerLevel& out) noexcept {
    constexpr std::pair<const char*, MarkerLevel> kLevels[] = {
        {"off", MarkerLevel::Off},
        {"passes", MarkerLevel::Passes},
        {"draws", MarkerLevel::DrawGroups},
    };
    for (const auto& [name, level] : kLevels) {
        if (text != nullptr && std::strcmp(text, name) == 0) {
            out = level;
            return true;
        }
    }
    return false;
}

void write_injected_markers(DeviceJournal& journal, const InjectedLoss& loss, PassSerial first,
                            u32 count) noexcept {
    if (first == 0) {
        return;
    }
    const u32 completed = std::min(loss.completed_passes, count);
    for (u32 index = 0; index < completed; ++index) {
        journal.write_word(first + index, MarkerWord::Begun, first + index);
        journal.write_word(first + index, MarkerWord::Ended, first + index);
    }
    if (completed == count) {
        return;
    }
    const PassSerial running = first + completed;
    // Half a word: the low bytes of this pass's serial under none of an earlier one's.
    journal.write_word(running, MarkerWord::Begun, loss.torn ? running ^ 0x5A5A0001U : running);
    if (loss.running_group != 0 && journal.level() == MarkerLevel::DrawGroups) {
        journal.write_groups(running, loss.running_group, loss.running_group - 1);
    }
}

bool HangWatch::slice_expired(u64 progress) noexcept {
    if (progress != last_) {
        last_ = progress;
        idle_ns_ = 0;
        return false;
    }
    idle_ns_ += kSliceNs;
    return limit_ns_ != 0 && idle_ns_ >= limit_ns_;
}

u64 default_hang_limit_ns(bool software) noexcept {
    return software ? 120'000'000'000ULL : 10'000'000'000ULL;
}

}  // namespace cy::rhi
