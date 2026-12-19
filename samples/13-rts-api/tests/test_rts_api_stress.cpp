// SPDX-License-Identifier: MIT
// smoke.rts_api_stress — strategy stress: M12's two hundred units selected and ordered across the
// field, on a device, at 1920 by 1080, held to the frame budget frame by frame.
//
//   the stress is real     `--play --stress`: two hundred blue units and sixty red, the player's
//                          hand (play/stress.input) selecting the whole army three times and giving
//                          it an attack-move, a move and an attack — six hundred orders — while
//                          the armies fight under blue's fog, with the topographic minimap, the
//                          GI, shadows, ambient occlusion, the skinned soldiers and the HUD
//   every frame holds 60   the WHOLE frame — the host's (the lockstep ticks, the Swift game, the
//                          GI's host half) and the renderer's (the wait for the frame before,
//                          then this one prepared, recorded and submitted) — has its 99th
//                          percentile AND its worst within 16.7 ms (frame_timing.h)
//
// The frame log (`--frame-log`) is written beside the test's binary for whoever investigates a
// failure: a line a frame, the game's and the renderer's halves and the device's timestamps.
//
// Skipped, naming why, on a machine with no display or no device, which is every CI runner.

#include <cy/test/test.h>

#include <cstdlib>
#include <string>

#include "process.h"

namespace {

[[nodiscard]] std::string line_with(const std::string& output, const char* marker) {
    const std::string::size_type found = output.find(marker);
    if (found == std::string::npos) {
        return {};
    }
    const std::string::size_type end = output.find('\n', found);
    return output.substr(found, end == std::string::npos ? end : end - found);
}

[[nodiscard]] double number_after(const std::string& line, const char* key) {
    const std::string::size_type found = line.find(key);
    if (found == std::string::npos) {
        return -1e30;
    }
    return std::strtod(line.c_str() + found + std::char_traits<char>::length(key), nullptr);
}

[[nodiscard]] std::string quoted(const std::string& path) {
    return "\"" + path + "\"";
}

constexpr double kBudgetMs = 1000.0 / 60.0;
constexpr double kStressUnits = 200.0;

}  // namespace

CY_TEST_CASE("rts api stress: 200 units selected and ordered, every frame within 16.7 ms") {
    const std::string log = std::string(CY_TEST_BINARY_DIR) + "/rts-stress-frames.csv";
    const auto run = cy::test::smoke::run(
        quoted(CY_SAMPLE_RTS_API) + " --play --stress --map " + quoted(CY_RTS_MAP_PACKAGE) +
        " --input " + quoted(std::string(CY_RTS_API_PLAY_DIR) + "/stress.input") +
        " --width 1920 --height 1080 --frames 1000 --frame-log " + quoted(log));
    CY_REQUIRE(run.ran);
    CY_REQUIRE_EQ(run.exit_code, 0);
    const std::string session = line_with(run.output, "rts play");
    if (session.empty()) {
        // No display or no device: `--play` said so on its error stream, which the suite's skip
        // expression matches, exited zero and ran nothing.
        return;
    }
    CY_TEST_INFO(run.output);
    CY_CHECK_EQ(number_after(session, "window="), 1.0);
    CY_CHECK_EQ(number_after(session, "missed_aims="), 0.0);
    CY_CHECK_EQ(number_after(session, "validation_errors="), 0.0);

    // The stress is what it says: two hundred blue units, all selected and ordered — the first
    // order reaches all two hundred; the later ones every unit still standing.
    const std::string skirmish = line_with(run.output, "rts skirmish");
    const std::string battle = line_with(run.output, "rts battle");
    CY_CHECK(number_after(battle, "units=") >= kStressUnits);
    CY_CHECK_EQ(number_after(skirmish, "attack_moves="), kStressUnits);
    CY_CHECK(number_after(skirmish, "moves=") > 0.0);
    CY_CHECK(number_after(skirmish, "moves=") <= kStressUnits);
    CY_CHECK(number_after(skirmish, "attacks=") > 0.0);
    CY_CHECK(number_after(battle, "damage=") > 0.0);

    // Every frame, not the average: the 99th percentile and the worst of the whole frame.
    const std::string frames = line_with(run.output, "rts frames");
    CY_CHECK(number_after(frames, "timed=") > 900.0);
    const double p99 = number_after(frames, "p99_ms=");
    const double worst = number_after(frames, "worst_ms=");
    CY_CHECK(p99 > 0.0);
    CY_CHECK(p99 < kBudgetMs);
    CY_CHECK(worst < kBudgetMs);
}
