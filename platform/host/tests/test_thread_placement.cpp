// SPDX-License-Identifier: MIT
// integration.thread_placement — the placement's own rules, on whatever machine this is.

#include <cy/platform/thread_placement.h>
#include <cy/test/test.h>

#include <cstring>
#include <string>

using cy::MainThreadPlacement;
using cy::PlacementOutcome;

CY_TEST_CASE("a placement says what it did, once, and can be let go of twice") {
    MainThreadPlacement cores;
    CY_CHECK(cores.report().outcome == PlacementOutcome::Off);
    cores.tick(0);
    cores.release();
    const PlacementOutcome outcome = cores.place().outcome;
    CY_CHECK(outcome != PlacementOutcome::Off);
    CY_CHECK(cores.place().outcome == outcome);
    // A means exactly when something was done with it.
    CY_CHECK_EQ(std::strcmp(cores.report().means, "none") != 0,
                outcome == PlacementOutcome::Placed);
    cores.tick(1);
    cores.release();
    cores.release();
    CY_CHECK(cores.report().outcome == outcome);
}

CY_TEST_CASE("the report is one line that says why") {
    cy::PlacementReport report;
    char line[256];
    cy::format_placement(report, line, sizeof(line));
    CY_CHECK_EQ(std::string(line),
                std::string("main=off cpus=any of=0 means=none freed=0 aside=0"));
    report.outcome = PlacementOutcome::Placed;
    report.means = "affinity";
    report.processors = 24;
    report.freed = 2;
    report.aside = 1;
    CY_CHECK(cy::parse_cpu_list("0-15", report.fast));
    cy::format_placement(report, line, sizeof(line));
    CY_CHECK_EQ(std::string(line),
                std::string("main=fast cpus=0-15 of=24 means=affinity freed=2 aside=1"));
}
