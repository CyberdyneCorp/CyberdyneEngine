// A program that really crashes, so the crash artefact is proved by reading one back.
//
// Run by test_crash.py, which starts it, lets it die, and reads the report it left behind. It is a
// separate executable because the only honest test of a signal handler is a signal.

#include <cy/core/base/assert.h>
#include <cy/core/base/diagnostic_sink.h>

#include <cy/core/diagnostics/breadcrumb.h>
#include <cy/core/diagnostics/bridge.h>
#include <cy/core/diagnostics/crash.h>
#include <cy/core/diagnostics/log.h>
#include <cy/core/diagnostics/trace.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

// UndefinedBehaviorSanitizer diagnoses the store below before the hardware faults, so the process
// exits through the tool rather than through a signal and there is no crash artefact to read back.
// That is the sanitizer working, not the handler failing, so this mode reports itself skipped in an
// instrumented binary — the same shape the assertion mode already uses when CY_ASSERT is compiled
// out. The other three modes still run, and an uninstrumented build still proves the signal path.
// GCC defines no macro for it, so cmake/sanitizers.cmake defines CY_SANITIZE_UNDEFINED when the
// build asked for it. Clang's __has_feature is checked too, so a hand-rolled clang build with
// -fsanitize=undefined and no CMake still gets the right answer.
#if defined(CY_SANITIZE_UNDEFINED)
#    define CY_PROBE_UBSAN 1
#endif
#if !defined(CY_PROBE_UBSAN) && defined(__has_feature)
#    if __has_feature(undefined_behavior_sanitizer)
#        define CY_PROBE_UBSAN 1
#    endif
#endif

// A sanitizer has an allocator of its own, which this may not come before.
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#    define CY_PROBE_SANITIZED_HEAP 1
#elif defined(__has_feature)
#    if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || \
        __has_feature(memory_sanitizer)
#        define CY_PROBE_SANITIZED_HEAP 1
#    endif
#endif
#if defined(__GLIBC__) && !defined(CY_PROBE_SANITIZED_HEAP)
#    include <unistd.h>
#    define CY_PROBE_WATCHES_HEAP 1
#endif

using namespace cy::diag;

#if defined(CY_PROBE_WATCHES_HEAP)
namespace {
/// Set as the `unallocated` mode dies. A process that died inside malloc() holds its lock.
volatile bool g_heap_is_held = false;
}  // namespace

// glibc's own, under the name it keeps for a program that has a malloc() of its own.
// NOLINTNEXTLINE(bugprone-reserved-identifier)
extern "C" void* __libc_malloc(std::size_t size) noexcept;

/// Every malloc() of the process, the loader's too. Status 77 is what test_crash.py looks for.
extern "C" void* malloc(std::size_t size) noexcept {
    if (g_heap_is_held) {
        ::_exit(77);
    }
    return __libc_malloc(size);
}
#endif

namespace {
CY_TRACE_CATEGORY(probe_category, "probe")
CY_TRACE_NAME(probe_event, "probe.working")
CY_TRACE_FIELD(probe_message, string, cy::Privacy::Developer)
CY_TRACE_FIELD(probe_retries, u64, cy::Privacy::Public)
CY_TRACE_FIELD(probe_token, string, cy::Privacy::Secret)

/// The modes that open no trace, which is how a shipped game runs: a fatal assertion, the one level
/// live in every profile, and a fault.
bool opens_a_trace(const char* mode) {
    return std::strcmp(mode, "fatal") != 0 && std::strcmp(mode, "untraced") != 0;
}

/// What a game says before it dies: a line a trace's consumer drains, then one it never reaches,
/// which quotes a path on the player's machine and carries a credential.
void say_last_words() {
    CY_LOG(probe_category(), LogLevel::Info, "probe.drained", field_u64(probe_retries(), 1));
    trace_flush();
    const char message[] = "cannot open /home/player/saves/slot1.sav";
    const char token[] = "hunter2";
    CY_LOG(probe_category(), LogLevel::Error, "probe.save_failed",
           field_text(probe_message(), message, static_cast<u32>(sizeof(message) - 1)),
           field_u64(probe_retries(), 3),
           field_text(probe_token(), token, static_cast<u32>(sizeof(token) - 1)));
}

#if !defined(CY_PROBE_UBSAN)
#    if defined(_MSC_VER)
#        define CY_PROBE_NOINLINE __declspec(noinline)
#    else
#        define CY_PROBE_NOINLINE [[gnu::noinline]]
#    endif
/// The fault, one call below main, as an engine fault is. A store through an address the compiler
/// cannot fold to a literal null, so the fault happens at run time rather than being diagnosed at
/// compile time.
///
/// ITS OWN FRAME, AND A CALL BEFORE THE STORE. A backtrace walked from the faulting context — the
/// macOS path — sees the stack the program had: a fault in `main` itself is `main` and `start` and
/// nothing else, two frames, where glibc's backtrace() also lists the handler's own. The call keeps
/// this function a non-leaf, so every ABI gives it a frame record the walk can follow to its
/// caller.
CY_PROBE_NOINLINE void fault_at(const char* address) {
    (void)std::fflush(stdout);
    // The address is the point: this probe exists to fault at run time.
    // NOLINTNEXTLINE(performance-no-int-to-ptr)
    auto* target = reinterpret_cast<volatile int*>(std::strtoull(address, nullptr, 0));
    *target = 1;
}
#endif
}  // namespace

int main(int argc, char** argv) {
    const char* directory = (argc > 1) ? argv[1] : ".";
    const char* mode = (argc > 2) ? argv[2] : "segv";

    CrashConfig crash;
    crash.directory = directory;
    crash.engine_version = "0.0.0-probe";
    crash.build_identity = "crash-probe";
    const auto installed = install_crash_handler(crash);
    if (!installed) {
        std::fprintf(stderr, "install failed: %s\n", error_code_name(installed.error().code));
        return 2;
    }
    // The test finds the report through this line; the path was composed at installation, not now.
    std::printf("%s\n", crash_report_path());
    std::fflush(stdout);

    // What the runtime installs beside its crash handler.
    (void)install_assertion_bridge();
    (void)install_diagnostic_bridge();
    if (opens_a_trace(mode)) {
        TraceConfig config;
        config.path = "cy_diag_crash_probe.cytrace";
        config.consumer_thread = false;
        (void)trace_open(config);
    }

    trace_frame_begin(4242);
    CY_BREADCRUMB("level.transition", 7);
    CY_BREADCRUMB("asset.activation", 99);
    trace_instant(probe_event(), probe_category(), Channel::Important);

    say_last_words();
    cy::emit_diagnostic(cy::DiagnosticSeverity::Warning, "probe", "a warning from a layer above");

    if (std::strcmp(mode, "fatal") == 0) {
        CY_FATAL_ASSERT(argc < 0, "the save index is corrupt: /home/player/saves/index.db");
    }
    if (std::strcmp(mode, "assert") == 0) {
#if defined(CY_DEVELOPMENT)
        // A real CY_ASSERT failure, routed through the bridge: it records, writes the artefact, and
        // base aborts as it always would have.
        const int resident = 4096;
        CY_ASSERT_MSG(resident < 0, "resident bytes must be negative, which they never are");
        return 0;
#else
        // Profile and Shipping compile assertions out (design.md §7), so there is no failed
        // assertion to produce an artefact from. Say so on the line the caller reads as a path,
        // rather than leaving it to conclude the crash handler is broken.
        std::printf("assertions-compiled-out\n");
        return 0;
#endif
    }
    if (std::strcmp(mode, "report") == 0) {
        CrashSignal signal;
        signal.description = "synthetic";
        const auto written = write_crash_report(signal);
        return written.has_value() ? 0 : 3;
    }
    if (std::strcmp(mode, "abort") == 0) {
        std::abort();
    }
#if defined(CY_PROBE_UBSAN)
    std::printf("mode-not-available\n");
    return 0;
#else
    if (std::strcmp(mode, "unallocated") == 0) {
#    if defined(CY_PROBE_WATCHES_HEAP)
        (void)std::fflush(stdout);
        g_heap_is_held = true;
#    else
        std::printf("heap-not-watched\n");
        return 0;
#    endif
    }
    // A real fault.
    fault_at((argc > 3) ? argv[3] : "0");
    return 0;
#endif
}
