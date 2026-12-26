// The startup-order probe. Tasks 3.4.4 and 4.5.
//
// It starts a runtime, shuts it down, and prints the two journals:
//
//   startup  platform core modules-core display servers ... boot
//   shutdown boot ... display modules-core core platform
//
// A test runs it a hundred times and compares the output. The comparison is across *processes*, not
// across iterations of one loop, because that is what makes the claim worth making: a fresh address
// space each run, so an order that depended on an allocation address, a hash seed or a static
// initialiser would differ between runs rather than being reproduced identically by all of them.
//
// WITH `--modules` it also populates a cy::config::ModuleRegistry and prints two further lines:
//
//   modules-started  <name>...
//   modules-stopped  <name>...
//
// which is task 4.5's claim — the order the four module stages bring the project graph's modules up
// and take them down in. The extra lines are behind a flag so that the default output is byte for
// byte what tests/smoke/test_startup_order.cpp already compares; one probe, two claims, and neither
// test has to know about the other.
//
// The synthetic modules are added in an order that is neither their level order nor alphabetical,
// so a registry that replayed insertion order would print something different from what it prints.
// The project graph's own modules are added first, from the generated table, which is what ties the
// printed order to the manifest rather than to this file.
//
// WITH `--fail-servers` (which implies `--modules`) one more module is added at level Servers whose
// registration refuses. The runtime must then leave every stage it entered in reverse and name the
// failing stage, and the probe prints both journals and exits 3 so that a test can read the unwind
// that a successful startup never exercises — `engine-architecture`, "Failure during startup
// unwinds cleanly".
//
// WITH `--crash-handler` the runtime installs its crash handler, still with no trace, and the probe
// prints whether a failed assertion would reach diagnostics while it runs and after it stops. While
// it runs the probe also warns through base's sink and prints the crash report as it stands.
//
// Headless, with no window and no trace: this measures the sequence, not what the stages do.

#include <cy/core/base/assert.h>
#include <cy/core/base/diagnostic_sink.h>
#include <cy/core/config/module_registry.h>
#include <cy/core/diagnostics/crash.h>
#include <cy/platform/headless_display_server.h>
#include <cy/platform/sdl3_platform.h>
#include <cy/runtime/runtime.h>

#include <cstdio>
#include <cstring>
#include <span>

namespace {

void print_journal(const char* label, std::span<const cy::StartupStage> stages) {
    std::fputs(label, stdout);
    for (const cy::StartupStage stage : stages) {
        std::fprintf(stdout, " %s", cy::startup_stage_name(stage));
    }
    std::fputc('\n', stdout);
}

void print_names(const char* label, std::span<const char* const> names) {
    std::fputs(label, stdout);
    for (const char* name : names) {
        std::fprintf(stdout, " %s", name);
    }
    std::fputc('\n', stdout);
}

cy::Status count_registration(void* user) {
    ++*static_cast<int*>(user);
    return cy::ok();
}

void count_unregistration(void* user) {
    --*static_cast<int*>(user);
}

cy::Status refuse_registration(void* /*user*/) {
    return cy::fail(cy::ErrorCode::Unavailable, "the probe's failing module refuses to register");
}

cy::Status add_failing_module(cy::config::ModuleRegistry& registry) {
    cy::config::ModuleRegistration registration;
    registration.name = "probe-failing-servers";
    registration.level = cy::config::ModuleLevel::Servers;
    registration.on_register = &refuse_registration;
    return registry.add(registration);
}

// Five synthetic modules over the four levels, two of them at Core so that ordering *within* a
// level is exercised as well as ordering between them. Deliberately not in level order and not in
// alphabetical order.
struct Synthetic {
    const char* name;
    cy::config::ModuleLevel level;
};

constexpr Synthetic kSynthetic[] = {
    {"probe-november-scene", cy::config::ModuleLevel::Scene},
    {"probe-zulu-core", cy::config::ModuleLevel::Core},
    {"probe-sierra-editor", cy::config::ModuleLevel::Editor},
    {"probe-mike-servers", cy::config::ModuleLevel::Servers},
    {"probe-alpha-core", cy::config::ModuleLevel::Core},
};

int populate(cy::config::ModuleRegistry& registry, int& live) {
    if (const cy::Status added = registry.add_project_modules(); !added) {
        std::fprintf(stderr, "modules: %s\n", added.error().message);
        return 1;
    }
    for (const cy::config::ModuleRegistration& registration : registry.modules()) {
        if (const cy::Status bound =
                registry.bind(registration.name, &count_registration, &count_unregistration, &live);
            !bound) {
            std::fprintf(stderr, "modules: %s\n", bound.error().message);
            return 1;
        }
    }
    for (const Synthetic& synthetic : kSynthetic) {
        cy::config::ModuleRegistration registration;
        registration.name = synthetic.name;
        registration.level = synthetic.level;
        registration.on_register = &count_registration;
        registration.on_unregister = &count_unregistration;
        registration.user = &live;
        if (const cy::Status added = registry.add(registration); !added) {
            std::fprintf(stderr, "modules: %s\n", added.error().message);
            return 1;
        }
    }
    return 0;
}

/// Whether a failed assertion reaches diagnostics, or only base's default message. Read by
/// exchanging the handler and putting it back.
void print_assertion_handler(const char* when) {
    const cy::AssertionHandler handler = cy::set_assertion_handler(nullptr, nullptr);
    (void)cy::set_assertion_handler(handler, nullptr);
    std::fprintf(stdout, "assertions-%s %s\n", when, handler != nullptr ? "bridged" : "default");
}

/// The report a crash here would leave, on standard output.
void print_crash_report() {
    cy::emit_diagnostic(cy::DiagnosticSeverity::Warning, "probe", "said through base's sink");
    (void)std::fflush(stdout);
    constexpr cy::i32 kStandardOutput = 1;
    (void)cy::diag::write_crash_report_to_fd(kStandardOutput, cy::diag::CrashSignal{});
}

}  // namespace

int main(int argument_count, char** arguments) {
    bool with_modules = false;
    bool fail_servers = false;
    bool crash_handler = false;
    for (int index = 1; index < argument_count; ++index) {
        if (std::strcmp(arguments[index], "--modules") == 0) {
            with_modules = true;
        }
        if (std::strcmp(arguments[index], "--fail-servers") == 0) {
            with_modules = true;
            fail_servers = true;
        }
        if (std::strcmp(arguments[index], "--crash-handler") == 0) {
            crash_handler = true;
        }
    }

    cy::Sdl3Platform platform;
    if (const cy::Status started = platform.initialise(argument_count, arguments); !started) {
        std::fprintf(stderr, "platform: %s\n", started.error().message);
        return 1;
    }

    cy::HeadlessDisplayServer display;
    if (const cy::Status started = display.initialise(); !started) {
        std::fprintf(stderr, "display: %s\n", started.error().message);
        return 1;
    }

    cy::config::ModuleRegistry registry;
    int live = 0;
    if (with_modules && populate(registry, live) != 0) {
        return 1;
    }
    if (fail_servers) {
        if (const cy::Status added = add_failing_module(registry); !added) {
            std::fprintf(stderr, "modules: %s\n", added.error().message);
            return 1;
        }
    }

    cy::RuntimeConfig config;
    config.platform = &platform;
    config.display = &display;
    config.create_window = false;
    config.install_crash_handler = crash_handler;
    config.modules = with_modules ? &registry : nullptr;

    cy::Runtime runtime;
    const cy::Status started = runtime.startup(config);
    if (!started && !fail_servers) {
        std::fprintf(stderr, "runtime: %s\n", started.error().message);
        return 1;
    }
    // Only a runtime that started is shut down here. After a failed startup the journals must
    // already hold the runtime's own unwind, and a shutdown call would mask its absence.
    if (crash_handler) {
        print_assertion_handler("running");
        print_crash_report();
    }
    if (started) {
        runtime.shutdown();
    }
    if (crash_handler) {
        print_assertion_handler("stopped");
    }

    print_journal("startup ", runtime.startup_order());
    print_journal("shutdown", runtime.shutdown_order());
    if (with_modules) {
        print_names("modules-started ", registry.start_journal());
        print_names("modules-stopped ", registry.stop_journal());
        // The two claims a reader would otherwise have to take on trust, as one word each: every
        // module that registered has unregistered, and the second journal is the first reversed.
        std::fprintf(stdout, "modules-balanced %s\n", live == 0 ? "yes" : "no");
        std::fprintf(stdout, "modules-reversed %s\n",
                     registry.journal_is_reversed() ? "yes" : "no");
    }

    display.shutdown();
    platform.shutdown();
    if (fail_servers) {
        // A startup that succeeded with a refusing module is the defect, so it is its own status.
        return started ? 4 : 3;
    }
    return 0;
}
