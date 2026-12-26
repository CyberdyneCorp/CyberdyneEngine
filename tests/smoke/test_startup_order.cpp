// Startup and shutdown order, across a hundred processes. Task 3.4.4.
//
// `engine-architecture` requires the runtime to initialise subsystems in a fixed order and tear
// them down in exact reverse. "Fixed" is a claim about every run, so this runs the probe a hundred
// times, in a hundred processes, and requires all hundred to print the same two lines.
//
// Separate processes rather than a loop inside one: a fresh address space each time is what would
// expose an order that depended on an allocation address, a hash seed or the order of static
// initialisers. A hundred iterations of one loop would reproduce such an order faithfully and
// report it as deterministic.

#include <cy/test/test.h>

#include <string>

#include "process.h"

namespace {

constexpr int kRuns = 100;

// The order the specification fixes, as text, so that a reordering fails with the two sequences
// side by side rather than with "run 37 differs from run 1".
constexpr const char* kExpected =
    "startup  platform core modules-core display servers modules-servers ecs-scene modules-scene "
    "scripting editor boot\n"
    "shutdown boot editor scripting modules-scene ecs-scene modules-servers servers display "
    "modules-core core platform\n";

}  // namespace

CY_TEST_CASE("startup and shutdown order is identical across 100 runs") {
    const std::string command = cy::test::smoke::quoted(CY_STARTUP_PROBE);

    const cy::test::smoke::ProcessResult first = cy::test::smoke::run(command);
    CY_REQUIRE(first.ran);
    CY_REQUIRE_EQ(first.exit_code, 0);
    CY_CHECK_EQ(first.output, std::string{kExpected});

    int identical = 1;
    for (int run = 1; run < kRuns; ++run) {
        const cy::test::smoke::ProcessResult next = cy::test::smoke::run(command);
        CY_REQUIRE(next.ran);
        CY_REQUIRE_EQ(next.exit_code, 0);
        if (next.output == first.output) {
            ++identical;
        } else {
            CY_TEST_FAIL_CHECK("run " << run << " differs.\n  first: " << first.output
                                      << "  this:  " << next.output);
        }
    }

    CY_CHECK_EQ(identical, kRuns);
    CY_TEST_MESSAGE(identical << " of " << kRuns << " runs produced the same order");
}

CY_TEST_CASE("a stage that fails unwinds every stage entered, in reverse, and names itself") {
    // "Failure during startup unwinds cleanly". The probe adds a Servers-level module that refuses
    // to register, so `modules-servers` fails after five stages have been entered; exit status 3
    // says the startup failed as asked. Standard error is read too, because the diagnostic naming
    // the stage is the runtime's own and goes there.
    const std::string command = cy::test::smoke::quoted(CY_STARTUP_PROBE) + " --fail-servers 2>&1";
    const cy::test::smoke::ProcessResult failed = cy::test::smoke::run(command);
    CY_REQUIRE(failed.ran);
    CY_REQUIRE_EQ(failed.exit_code, 3);

    const auto has = [&failed](const char* text) {
        return failed.output.find(text) != std::string::npos;
    };
    CY_CHECK(has("startup  platform core modules-core display servers\n"));
    CY_CHECK(has("shutdown servers display modules-core core platform\n"));
    CY_CHECK(has("startup failed in stage 'modules-servers'"));
    CY_CHECK(has("modules-balanced yes\n"));
    CY_CHECK(has("modules-reversed yes\n"));
}

CY_TEST_CASE(
    "a runtime with a crash handler and no trace routes assertions into the crash report") {
    // A shipped game opens no trace. Its failed assertion once reached the report as a bare
    // SIGABRT, because only trace_open() installed the bridge.
    const cy::test::smoke::ProcessResult probe =
        cy::test::smoke::run(cy::test::smoke::quoted(CY_STARTUP_PROBE) + " --crash-handler");
    CY_REQUIRE(probe.ran);
    CY_REQUIRE_EQ(probe.exit_code, 0);
    CY_CHECK(probe.output.find("assertions-running bridged\n") != std::string::npos);
    CY_CHECK(probe.output.find("assertions-stopped default\n") != std::string::npos);
}

CY_TEST_CASE("a runtime with a crash handler and no trace keeps its log for the crash report") {
    // The tails were once filled only while a trace was open, so a player's report had neither.
    const cy::test::smoke::ProcessResult probe =
        cy::test::smoke::run(cy::test::smoke::quoted(CY_STARTUP_PROBE) + " --crash-handler");
    CY_REQUIRE(probe.ran);
    CY_REQUIRE_EQ(probe.exit_code, 0);
    const auto has = [&probe](const char* text) {
        return probe.output.find(text) != std::string::npos;
    };
    CY_CHECK_MESSAGE(has("info runtime runtime.started"), probe.output);
    CY_CHECK_MESSAGE(has("diagnostic_message=said through base's sink"), probe.output);
    CY_CHECK_MESSAGE(!has("[trace] 0 of"), probe.output);
}
