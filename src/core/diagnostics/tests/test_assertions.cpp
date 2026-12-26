// SPDX-License-Identifier: MIT
// The assertion levels, and what each does in the configuration this was built in.
//
// `diagnostics-profiling-and-crash` — "Assertions and health": the engine defines checked, ensured,
// verified and fatal assertions, and their behaviour per build configuration is declared rather
// than assumed. The declaration is `cy::kAssertionBehaviour`. The first case fails one assertion of
// each level in a real process and requires the row for this configuration to be what happened, so
// building the suite in each profile checks each row.

#include <cy/core/base/assert.h>
#include <cy/core/diagnostics/bridge.h>
#include <cy/core/diagnostics/capture.h>
#include <cy/core/diagnostics/trace.h>

#include <cy/test/test.h>

#include "../../../../tests/smoke/process.h"
#include "trace_reader.h"

#include <cstring>
#include <string>

namespace {

struct Outcome {
    bool evaluated = false;
    bool reported = false;
    bool aborted = false;
    std::string output;
};

bool contains(const std::string& text, const char* needle) {
    return text.find(needle) != std::string::npos;
}

Outcome fail_one(const char* level, cy::u32 index) {
    const cy::test::smoke::ProcessResult result =
        cy::test::smoke::run(cy::test::smoke::quoted(CY_ASSERTION_PROBE) + " " + level);
    CY_REQUIRE(result.ran);
    CY_REQUIRE_MESSAGE(result.exit_code != 2, "the probe knows every level");
    Outcome outcome;
    outcome.output = result.output;
    outcome.evaluated = contains(result.output, "evaluated");
    outcome.reported = contains(result.output, ("reported level=" + std::to_string(index)).c_str());
    outcome.aborted = !contains(result.output, "survived") && result.exit_code != 0;
    return outcome;
}

const cy::AssertionBehaviourRow* row_for(const char* configuration) {
    for (const cy::AssertionBehaviourRow& row : cy::kAssertionBehaviour) {
        if (std::strcmp(row.configuration, configuration) == 0) {
            return &row;
        }
    }
    return nullptr;
}

cy::u32 occurrences(const std::string& text, const char* needle) {
    cy::u32 count = 0;
    for (auto at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1)) {
        ++count;
    }
    return count;
}

}  // namespace

CY_TEST_CASE("assertions: each level does what this configuration's row declares") {
    const cy::AssertionBehaviourRow* row = row_for(CY_BUILD_CONFIGURATION);
    CY_REQUIRE_MESSAGE(row != nullptr, "every build configuration has a declared row");

    const char* const names[cy::kAssertionLevelCount] = {"checked", "verified", "ensured", "fatal"};
    for (cy::u32 level = 0; level < cy::kAssertionLevelCount; ++level) {
        const Outcome outcome = fail_one(names[level], level);
        const cy::AssertionBehaviour& declared = row->levels[level];
        const std::string what =
            std::string(names[level]) + " in " + row->configuration + ":\n" + outcome.output;
        CY_CHECK_MESSAGE(outcome.evaluated == declared.evaluated, what);
        CY_CHECK_MESSAGE(outcome.reported == declared.reported, what);
        CY_CHECK_MESSAGE(outcome.aborted == declared.aborts, what);
    }
}

CY_TEST_CASE("assertions: a failing ensure recovers every time and reports its site once") {
    const Outcome outcome = fail_one("ensured", 2);
    CY_CHECK(occurrences(outcome.output, "recovered") == 3u);
    CY_CHECK(occurrences(outcome.output, "reported") == 1u);
}

CY_TEST_CASE("assertions: a failed ensure is an error on the timeline and triggers a capture") {
    using namespace cy::diag;
    RollingConfig config;
    config.consumer_thread = false;
    config.post_trigger_ns = 0;
    CY_REQUIRE(rolling_open(config).has_value());
    CY_CHECK(!CY_ENSURE_MSG(config.arena_bytes == 0, "the arena has a size"));
    trace_flush();
    rolling_poll();
    CY_CHECK(rolling_stats().captures_written == 1u);
    const cy_test::Capture capture = cy_test::read_capture(last_capture_path());
    rolling_close();

    bool found = false;
    for (const auto& record : capture.records) {
        const auto name = capture.names.find(record.name);
        found = found || (static_cast<EventKind>(record.kind) == EventKind::Log &&
                          record.a == static_cast<u64>(LogLevel::Error) &&
                          name != capture.names.end() && name->second == "ensure.failed");
    }
    CY_CHECK_MESSAGE(found, "the capture holds the failure that asked for it");
}

CY_TEST_CASE("assertions: a trace that closes leaves the crash handler's bridge in place") {
    using namespace cy::diag;
    CY_REQUIRE(install_assertion_bridge());
    TraceConfig config;
    config.path = "cy_diag_assertions.cytrace";
    config.consumer_thread = false;
    CY_REQUIRE(trace_open(config).has_value());
    CY_REQUIRE(trace_close().has_value());
    // The handler set_assertion_handler hands back is the bridge's, not base's null default.
    const cy::AssertionHandler installed = cy::set_assertion_handler(nullptr, nullptr);
    CY_CHECK(installed != nullptr);
    uninstall_assertion_bridge();
}
