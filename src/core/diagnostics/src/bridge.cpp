#include <cy/core/diagnostics/bridge.h>

#include <cy/core/diagnostics/breadcrumb.h>
#include <cy/core/diagnostics/capture.h>
#include <cy/core/diagnostics/crash.h>
#include <cy/core/diagnostics/log.h>
#include <cy/core/diagnostics/source.h>
#include <cy/core/diagnostics/trace.h>

#include <cy/core/base/assert.h>
#include <cy/core/base/diagnostic_sink.h>

#include <atomic>
#include <cstdio>
#include <cstring>

namespace cy::diag {
namespace {

CY_LOG_CATEGORY(assert_category, "assert")
CY_TRACE_NAME(assertion_failed, "assertion.failed")
CY_TRACE_NAME(ensure_failed, "ensure.failed")
CY_TRACE_FIELD(assert_expression, string, cy::Privacy::Developer)
CY_TRACE_FIELD(assert_message, string, cy::Privacy::Developer)
CY_TRACE_FIELD(assert_line, u64, cy::Privacy::Public)

CY_TRACE_FIELD(diagnostic_message, string, cy::Privacy::Developer)

/// How many of the trace and the crash handler want each bridge. A trace that closes while a crash
/// handler is still installed must not take what the report is told with it.
std::atomic<u32> g_assertion_users{0};
std::atomic<u32> g_diagnostic_users{0};

/// True when this user was the first.
bool add_user(std::atomic<u32>& users) noexcept {
    return users.fetch_add(1, std::memory_order_acq_rel) == 0;
}

/// True when this user was the last. Removing one that was never added does nothing.
bool remove_user(std::atomic<u32>& users) noexcept {
    u32 count = users.load(std::memory_order_acquire);
    while (count != 0 &&
           !users.compare_exchange_weak(count, count - 1, std::memory_order_acq_rel)) {
    }
    return count == 1;
}

u32 text_length(const char* text) noexcept {
    if (text == nullptr) {
        return 0;
    }
    const usize length = std::strlen(text);
    return static_cast<u32>((length > kMaxTextBytesPerRecord) ? kMaxTextBytesPerRecord : length);
}

/// The structured record both kinds of failure leave. With no trace open there is no timeline to
/// put it on, so it goes to standard error as well as to the crash report's tail: a failure is
/// never silent.
void log_failure(const ::cy::AssertionFailure& failure, LogLevel level, NameId message) noexcept {
    if (!trace_is_open()) {
        std::fprintf(stderr, "%s: %s\n  at %s:%u in %s\n  %s\n", lookup_name(message),
                     failure.expression, failure.file, failure.line, failure.function,
                     failure.message != nullptr ? failure.message : "");
    }
    const FieldValue fields[] = {
        field_text(assert_expression(), failure.expression, text_length(failure.expression)),
        field_text(assert_message(), failure.message, text_length(failure.message)),
        field_u64(assert_line(), failure.line),
    };
    // `failure.file` is `__FILE__` from whatever translation unit asserted — which may be a plugin
    // or a third-party unit compiled without this engine's flags, so it may be an absolute path
    // naming someone's home directory. It goes into the CLASSIFIED location table, where the writer
    // sanitises and redacts it; registering it as a NAME is the shape the specification forbids and
    // the shape M0's gate found here.
    log_emit(assert_category(), level, message,
             register_source_location(failure.file, failure.line), fields, 3);
}

/// A failed CY_ENSURE: the caller recovers, so the process goes on. It leaves the record and asks
/// for the window around it; there is no crash to report.
void on_ensure_failure(const ::cy::AssertionFailure& failure) noexcept {
    CY_BREADCRUMB("ensure.failed", failure.line);
    log_failure(failure, LogLevel::Error, ensure_failed());
    capture_on_ensure(failure.line);
}

/// Called by base after an assertion failed and before it aborts. Everything here is on the way to
/// a process that is about to end, so it records and returns rather than deciding anything.
void on_assertion_failure(const ::cy::AssertionFailure& failure, void* /*user*/) {
    if (failure.level == ::cy::AssertionLevel::Ensured) {
        on_ensure_failure(failure);
        return;
    }
    CY_BREADCRUMB("assertion.failed", failure.line);
    log_failure(failure, LogLevel::Fatal, assertion_failed());
    trace_flush();

    // "Capture SHALL be triggerable automatically by declared conditions — ... an assertion". This
    // writes the window around the failure BEFORE the crash report, because the process is about to
    // abort and the rolling buffer's post-trigger window will never arrive. With no rolling buffer
    // open it is a load and a return.
    capture_on_assertion();

    // A failed assertion is a fault the engine detected itself, and it deserves the same artefact a
    // signal produces. Written only when a crash handler is installed, because that is what
    // prepared the path this must not compose now.
    if (crash_report_path()[0] != '\0') {
        CrashSignal signal;
        signal.description = "fatal assertion";
        signal.detail = failure.expression;
        signal.file = failure.file;
        signal.line = failure.line;
        signal.message = failure.message;
        (void)write_crash_report(signal);
    }
}

LogLevel level_of(::cy::DiagnosticSeverity severity) noexcept {
    switch (severity) {
        case ::cy::DiagnosticSeverity::Error:
            return LogLevel::Error;
        case ::cy::DiagnosticSeverity::Warning:
            return LogLevel::Warning;
        case ::cy::DiagnosticSeverity::Info:
        default:
            return LogLevel::Info;
    }
}

/// base's sink is a category and a formatted message, because it exists for callers that have no
/// structured vocabulary of their own. The message becomes one classified text field, so it is
/// redactable like anything else rather than being an unclassified string in the artefact. With no
/// trace open the line is printed too, as base's own sink would have printed it.
void on_diagnostic(::cy::DiagnosticSeverity severity, const char* category, const char* message,
                   void* /*user*/) {
    const CategoryId id = register_category((category != nullptr) ? category : "diagnostic");
    const LogLevel level = level_of(severity);
    if (!trace_is_open()) {
        std::fprintf(stderr, "[%s] %s: %s\n", log_level_name(level),
                     (category != nullptr) ? category : "diagnostic",
                     (message != nullptr) ? message : "");
    }
    if (!log_should_emit(id, level)) {
        return;
    }
    const FieldValue fields[] = {field_text(diagnostic_message(), message, text_length(message))};
    log_emit(id, level, register_name("diagnostic"), kInvalidLocation, fields, 1);
}

}  // namespace

bool install_assertion_bridge() noexcept {
    if (add_user(g_assertion_users)) {
        ::cy::set_assertion_handler(&on_assertion_failure, nullptr);
    }
    return true;
}

void uninstall_assertion_bridge() noexcept {
    if (remove_user(g_assertion_users)) {
        ::cy::set_assertion_handler(nullptr, nullptr);
    }
}

bool install_diagnostic_bridge() noexcept {
    if (add_user(g_diagnostic_users)) {
        ::cy::set_diagnostic_sink(&on_diagnostic, nullptr);
    }
    return true;
}

void uninstall_diagnostic_bridge() noexcept {
    if (remove_user(g_diagnostic_users)) {
        ::cy::set_diagnostic_sink(nullptr, nullptr);
    }
}

}  // namespace cy::diag
