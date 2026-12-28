// The crash artefact's body, written into a file descriptor and nothing else.
//
// `diagnostics-profiling-and-crash` — "Crash artefacts": self-contained, symbol-independent, and
// written with no editor, no network and no debugger present. The capture path assumes the process
// is damaged, so this file allocates nothing, takes no lock, calls no variadic formatter, and
// re-enters no subsystem. Integers are formatted by hand into stack buffers; strings are literals
// the caller supplied when it installed the handler.
//
// What the report carries: build identity, the system, the fault, the process and thread it
// happened on, the last frame the process reached, health, the breadcrumb ring, the log and trace
// tails, and the backtrace with module identities and offsets. Symbolication happens later, against
// the symbols the build archived — the report itself is usable on a machine that has none.

#include <cy/core/diagnostics/crash.h>

#include "internal.h"
#include "platform_bits.h"
#include "tail.h"

#include <cy/core/diagnostics/breadcrumb.h>
#include <cy/core/diagnostics/field.h>
#include <cy/core/diagnostics/health.h>
#include <cy/core/diagnostics/log.h>
#include <cy/core/diagnostics/reproduction.h>
#include <cy/core/diagnostics/source.h>
#include <cy/core/diagnostics/trace.h>

#include <atomic>
#include <cstring>

namespace cy::diag {
namespace {

constexpr u32 kPathCapacity = 512;

/// The configuration, flattened at installation into storage the handler can read without touching
/// anything that allocates.
struct CrashState {
    char path[kPathCapacity] = {};
    char written[kPathCapacity] = {};
    const char* engine_version = "";
    const char* build_identity = "";
    ExportPolicy policy = ExportPolicy::upload();
    SystemDescription system;
    std::atomic<bool> installed{false};
};

CrashState& state() noexcept {
    static CrashState instance;
    return instance;
}

/// A descriptor and a byte count. Every write goes through one call; nothing is buffered, because a
/// buffer that is not flushed when the process dies is a report that does not exist.
class SafeStream {
public:
    explicit SafeStream(i32 handle) noexcept : handle_(handle) {}

    void text(const char* value) noexcept {
        if (value == nullptr) {
            return;
        }
        const usize length = std::strlen(value);
        const i64 written = platform_write(handle_, value, length);
        if (written > 0) {
            bytes_ += static_cast<u64>(written);
        }
    }

    void number(u64 value) noexcept {
        char digits[24];
        u32 index = sizeof(digits);
        digits[--index] = '\0';
        do {
            digits[--index] = static_cast<char>('0' + (value % 10));
            value /= 10;
        } while (value != 0 && index > 0);
        text(digits + index);
    }

    void signed_number(i64 value) noexcept {
        if (value < 0) {
            text("-");
            number(static_cast<u64>(-value));
        } else {
            number(static_cast<u64>(value));
        }
    }

    void hex(u64 value) noexcept {
        static const char kDigits[] = "0123456789abcdef";
        char out[19];
        out[0] = '0';
        out[1] = 'x';
        for (u32 index = 0; index < 16; ++index) {
            out[2 + index] = kDigits[(value >> (60u - (index * 4u))) & 0xFu];
        }
        out[18] = '\0';
        text(out);
    }

    void line(const char* key, const char* value) noexcept {
        text(key);
        text(": ");
        text((value != nullptr) ? value : "");
        text("\n");
    }

    [[nodiscard]] u64 bytes() const noexcept { return bytes_; }
    [[nodiscard]] i32 handle() const noexcept { return handle_; }

private:
    i32 handle_;
    u64 bytes_ = 0;
};

const char* name_or_unregistered(const char* name) noexcept {
    return (name != nullptr) ? name : "<unregistered>";
}

/// `<prefix><file>:<line><suffix>`, sanitised as an artefact's location table is, when the policy
/// admits it.
void write_site(SafeStream& out, const CrashState& crash, const char* prefix,
                const SourceLocation& location, const char* suffix) noexcept {
    char file[256];
    if (!crash.policy.allows(location.privacy) ||
        sanitise_source_path(location.file, file, sizeof(file), nullptr) == PathForm::Empty) {
        return;
    }
    out.text(prefix);
    out.text(file);
    out.text(":");
    out.number(location.line);
    out.text(suffix);
}

/// What the caller that detected the fault said about it. Developer text, as the same words are in
/// the log record beside it.
void write_message(SafeStream& out, const CrashState& crash, const char* message) noexcept {
    if (message == nullptr || message[0] == '\0' || !crash.policy.allows(Privacy::Developer)) {
        return;
    }
    char text[kMaxTextBytesPerRecord];
    copy_without_paths(text, sizeof(text), message, static_cast<u32>(std::strlen(message)));
    out.line("message", text);
}

/// One section a subsystem rendered, line by line: a line is what a path is looked for in, and a
/// heading of the section's own would end it for a reader, so no line starts with a bracket.
void write_section(SafeStream& out, const CrashState& crash, const CrashSection& section) noexcept {
    if (section.text == nullptr || !crash.policy.allows(section.privacy)) {
        return;
    }
    out.text("\n[");
    out.text(section.name);
    out.text("]\n");
    const char* line = section.text;
    while (*line != '\0') {
        const char* end = std::strchr(line, '\n');
        const usize length = end != nullptr ? static_cast<usize>(end - line) : std::strlen(line);
        char clean[kMaxTextBytesPerRecord];
        copy_without_paths(clean, sizeof(clean), line, static_cast<u32>(length));
        out.text(clean[0] == '[' ? " " : "");
        out.text(clean);
        out.text("\n");
        line += length + (end != nullptr ? 1U : 0U);
    }
}

void write_breadcrumbs(SafeStream& out) noexcept {
    Breadcrumb crumbs[kBreadcrumbCapacity];
    const u32 count = breadcrumb_snapshot(crumbs, kBreadcrumbCapacity);
    out.text("\n[breadcrumbs] ");
    out.number(count);
    out.text(" of ");
    out.number(kBreadcrumbCapacity);
    out.text("\n");
    for (u32 index = 0; index < count; ++index) {
        const Breadcrumb& crumb = crumbs[index];
        out.text("  #");
        out.number(crumb.sequence);
        out.text(" ");
        out.text(name_or_unregistered(lookup_name(crumb.phase)));
        out.text(" detail=");
        out.number(crumb.detail);
        out.text(" t=");
        out.number(crumb.timestamp_ns);
        out.text("\n");
    }
}

/// The health state the process died in. `health_active()` reads a fixed array of relaxed atomics
/// and takes no lock, which is the only reason this section can exist in a damaged process at all.
void write_health(SafeStream& out, u64 now_ns) noexcept {
    HealthCondition conditions[kHealthConditionCount];
    HealthSeverity severities[kHealthConditionCount];
    u64 since[kHealthConditionCount];
    const u32 count = health_active(conditions, severities, since, kHealthConditionCount);
    out.text("\n[health] ");
    out.number(count);
    out.text(" active\n");
    for (u32 index = 0; index < count; ++index) {
        out.text("  ");
        out.text(health_condition_name(conditions[index]));
        out.text(" ");
        out.text(health_severity_name(severities[index]));
        // "Since when" as an age rather than an absolute stamp: the reader has no other clock.
        out.text(" for_ns=");
        out.number((now_ns > since[index]) ? (now_ns - since[index]) : 0);
        out.text("\n");
    }
}

/// The log tail: what the process said last, with the fields the report's policy admits.
void write_log_tail(SafeStream& out, const CrashState& crash) noexcept {
    u32 count = 0;
    const LogTailEntry* entries = log_tail(count);
    out.text("\n[log] ");
    out.number(count);
    out.text(" of last ");
    out.number(kLogTailCapacity);
    out.text("\n");
    for (u32 index = 0; index < count; ++index) {
        const TailEntry& record = entries[index].record;
        out.text("  t=");
        out.number(record.timestamp_ns);
        out.text(" ");
        out.text(log_level_name(static_cast<LogLevel>(record.a)));
        out.text(" ");
        out.text(name_or_unregistered(lookup_category(record.category)));
        out.text(" ");
        out.text(name_or_unregistered(lookup_name(record.name)));
        SourceLocation location;
        if (lookup_source_location(static_cast<LocationId>(record.b), location)) {
            write_site(out, crash, " at ", location, "");
        }
        if (entries[index].fields[0] != '\0') {
            out.text(" ");
            out.text(entries[index].fields);
        }
        out.text("\n");
    }
}

/// The trace tail: the last records of every thread, in time order.
void write_trace_tail(SafeStream& out) noexcept {
    u32 count = 0;
    const TailEntry* entries = trace_tail(count);
    out.text("\n[trace] ");
    out.number(count);
    out.text(" of last ");
    out.number(kTraceTailCapacity);
    out.text("\n");
    for (u32 index = 0; index < count; ++index) {
        const TailEntry& entry = entries[index];
        out.text("  t=");
        out.number(entry.timestamp_ns);
        out.text(" thread=");
        out.number(entry.thread);
        out.text(" ");
        out.text(event_kind_name(entry.kind));
        out.text(" ");
        out.text(name_or_unregistered(lookup_category(entry.category)));
        out.text(" ");
        out.text(name_or_unregistered(lookup_name(entry.name)));
        out.text(" a=");
        out.number(entry.a);
        out.text(" b=");
        out.number(entry.b);
        out.text("\n");
    }
}

/// The link, never the artefact. A crash may have no reproduction, so the absence is stated rather
/// than left to be inferred from a missing section.
void write_reproduction_link(SafeStream& out) noexcept {
    const ReproductionLink link = reproduction_link();
    out.text("\n[reproduction]\n");
    if (!link.present) {
        out.text("  <none registered for this session>\n");
        return;
    }
    out.line("  artefact", link.path);
    out.line("  fidelity", fidelity_name(link.fidelity));
    out.text("  first_tick: ");
    out.number(link.first_tick);
    out.text("\n  last_tick: ");
    out.number(link.last_tick);
    out.text("\n");
}

void write_identity(SafeStream& out, const CrashState& crash) noexcept {
    out.text("cyberdyne-crash-report 1\n");
    out.line("engine_version", crash.engine_version);
    out.line("build_configuration", CY_DIAG_BUILD_CONFIGURATION);
    out.line("build_identity", crash.build_identity);
    // What the artefact may contain, declared, because it is prepared to leave the machine.
    out.line("classifications", privacy_name(crash.policy.ceiling()));
    out.text("process: ");
    out.number(platform_process_id());
    out.text("\n");
    out.line("os", crash.system.os);
    out.text("processors: ");
    out.number(crash.system.processors);
    out.text("\nmemory_bytes: ");
    out.number(crash.system.memory_bytes);
    out.text("\n");
}

void write_fault(SafeStream& out, const CrashState& crash, const CrashSignal& signal) noexcept {
    out.text("\n[fault]\n");
    out.line("description", signal.description);
    out.text("signal: ");
    out.signed_number(signal.number);
    out.text(" (");
    out.text(platform_fault_name(signal.number));
    out.text(")\n");
    out.text("code: ");
    out.signed_number(signal.code);
    out.text("\n");
    out.text("address: ");
    out.hex(reinterpret_cast<u64>(signal.fault_address));
    out.text("\n");
    out.text("thread: ");
    out.number(platform_thread_id());
    out.text("\n");
    u64 program_counter = 0;
    u64 stack_pointer = 0;
    if (platform_fault_registers(program_counter, stack_pointer)) {
        out.text("pc: ");
        out.hex(program_counter);
        out.text("\nsp: ");
        out.hex(stack_pointer);
        out.text("\n");
    }
    if (signal.detail != nullptr && signal.detail[0] != '\0') {
        out.line("detail", signal.detail);
    }
    write_site(out, crash, "site: ", SourceLocation{signal.file, signal.line, Privacy::Developer},
               "\n");
    write_message(out, crash, signal.message);
    out.text("last_frame: ");
    out.number(trace_last_frame());
    out.text("\n");
    out.text("monotonic_ns: ");
    out.number(monotonic_now_ns());
    out.text("\n");
}

/// Append a literal to a fixed buffer, tracking the length. Truncates rather than overflowing.
void append_text(char* out, u32 capacity, u32& length, const char* text) noexcept {
    for (const char* c = text; *c != '\0' && length + 1 < capacity; ++c) {
        out[length++] = *c;
    }
    out[length] = '\0';
}

void append_decimal(char* out, u32 capacity, u32& length, u64 value) noexcept {
    char digits[24];
    u32 index = sizeof(digits);
    digits[--index] = '\0';
    do {
        digits[--index] = static_cast<char>('0' + (value % 10));
        value /= 10;
    } while (value != 0 && index > 0);
    append_text(out, capacity, length, digits + index);
}

/// `<path without .txt>-<suffix>.txt`, or the prepared path when there is no suffix.
void compose_path(char* out, const char* prepared, const char* suffix) noexcept {
    u32 length = 0;
    append_text(out, kPathCapacity, length, prepared);
    if (suffix == nullptr || suffix[0] == '\0') {
        return;
    }
    constexpr u32 kExtension = 4;  // ".txt"
    length = length > kExtension ? length - kExtension : 0;
    append_text(out, kPathCapacity, length, "-");
    append_text(out, kPathCapacity, length, suffix);
    append_text(out, kPathCapacity, length, ".txt");
}

}  // namespace

u64 write_crash_report_to_fd(i32 handle, const CrashSignal& signal) noexcept {
    SafeStream out(handle);
    const CrashState& crash = state();
    write_identity(out, crash);
    write_fault(out, crash, signal);
    // What the subsystem that detected the fault knows, beside the fault: it is the diagnosis.
    for (u32 index = 0; signal.sections != nullptr && index < signal.section_count; ++index) {
        write_section(out, crash, signal.sections[index]);
    }
    // Health before breadcrumbs: "what was wrong" frames "what it was doing". Both are read from
    // fixed storage with no lock, which is what lets either of them be here.
    write_health(out, monotonic_now_ns());
    write_breadcrumbs(out);
    write_log_tail(out, crash);
    write_trace_tail(out);
    write_reproduction_link(out);
    // The module table BEFORE the frames, because a frame is an offset into one of these and a
    // reader needs the table to make sense of it. Both are basenames and offsets: the artefact
    // declares itself potentially-personal and `diagnostics-profiling-and-crash` requires it to
    // carry no absolute path from the build machine, so the loader's resolved paths stay out of it.
    out.text("\n[modules]\n");
    if (platform_write_module_table(out.handle()) == 0) {
        out.text("  <no module table on this platform>\n");
    }
    out.text("\n[backtrace]\n");
    const u32 frames = platform_write_backtrace(out.handle());
    if (frames == 0) {
        out.text("  <no backtrace available on this platform>\n");
    }
    out.text("\n[end]\n");
    return out.bytes();
}

Expected<u64, cy::Error> write_crash_report(const CrashSignal& signal) noexcept {
    CrashState& crash = state();
    if (crash.path[0] == '\0') {
        return fail(ErrorCode::Unavailable,
                    "no crash handler is installed, so no path is prepared");
    }
    char path[kPathCapacity] = {};
    compose_path(path, crash.path, signal.suffix);
    const i32 handle = platform_create_file(path);
    if (handle < 0) {
        return fail(ErrorCode::Io, "the crash report could not be created");
    }
    std::memcpy(crash.written, path, sizeof(path));
    const u64 bytes = write_crash_report_to_fd(handle, signal);
    platform_close_file(handle);
    return bytes;
}

const char* last_crash_report_path() noexcept {
    return state().written;
}

const char* crash_report_path() noexcept {
    return state().path;
}

Expected<u32, cy::Error> install_crash_handler(const CrashConfig& config) noexcept {
    CrashState& crash = state();
    crash.engine_version = (config.engine_version != nullptr && config.engine_version[0] != '\0')
                               ? config.engine_version
                               : CY_DIAG_ENGINE_VERSION;
    crash.build_identity = (config.build_identity != nullptr) ? config.build_identity : "";
    crash.policy = config.policy;
    crash.system = platform_describe_system();
    tail_set_policy(config.policy);

    char directory[kPathCapacity] = {};
    if (config.directory != nullptr && config.directory[0] != '\0') {
        std::strncpy(directory, config.directory, kPathCapacity - 1);
    } else {
        platform_default_crash_directory(directory, kPathCapacity);
    }
    if (!platform_make_directories(directory)) {
        return fail(ErrorCode::Io, "the crash directory could not be created");
    }

    // Composed now, not at fault time: the handler opens a path it was handed and formats nothing.
    std::memset(crash.path, 0, sizeof(crash.path));
    u32 length = 0;
    append_text(crash.path, kPathCapacity, length, directory);
    append_text(crash.path, kPathCapacity, length, "/crash-");
    append_decimal(crash.path, kPathCapacity, length, platform_process_id());
    append_text(crash.path, kPathCapacity, length, "-");
    append_decimal(crash.path, kPathCapacity, length, monotonic_now_ns());
    append_text(crash.path, kPathCapacity, length, ".txt");

    const u32 taken = platform_install_crash_handler();
    tail_set_armed(true);
    crash.installed.store(true, std::memory_order_release);
    return taken;
}

void uninstall_crash_handler() noexcept {
    platform_uninstall_crash_handler();
    tail_set_armed(false);
    state().installed.store(false, std::memory_order_release);
}

}  // namespace cy::diag
