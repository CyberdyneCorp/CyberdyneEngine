// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_RTS_API_FRAME_TIMING_H
#define CY_SAMPLE_RTS_API_FRAME_TIMING_H
// frame_timing.h — what a played frame cost, frame by frame: `--play --frame-log <file>`.
//
// A FRAME IS THE GAME'S AND THE RENDERER'S. The host's frame — its fixed tick (the lockstep
// session, the soldiers' nodes, the bodies, physics, the fog), the Swift game's update and the GI's
// host half — runs while the device draws the frame before; then the renderer waits for that
// frame, prepares, records and submits its own. A game at sixty frames a second pays both in
// 16.7 ms, so the WHOLE frame is their sum — the wall time of the step, with the device's time
// in it as far as the host's frame did not cover it — and the budget is held by its 99th
// percentile and its worst, not by an average that a slow frame in a hundred disappears into.
// Presenting, which waits for the display, is apart, as `smoke.rts_api_play` has always kept it.
//
// Header-only, with no engine type, so the smoke test that reads a log parses it with the same
// definition of a percentile that wrote the summary.

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace sample::rts {

/// One timed frame, milliseconds.
struct FrameCost {
    unsigned long long frame = 0;
    unsigned ticks = 0;
    /// The host's frame: fixed ticks, the game's update, the GI's host half.
    double game_ms = 0.0;
    /// Where the host's frame went: the Swift game's fixed step, the lockstep session and the
    /// soldiers' nodes, the bodies and physics, the fog, the Swift game's update, the GI's host
    /// half and the interface's layout.
    double swift_fixed_ms = 0.0;
    double lockstep_ms = 0.0;
    double physics_ms = 0.0;
    double fog_ms = 0.0;
    double swift_frame_ms = 0.0;
    double gi_ms = 0.0;
    double ui_ms = 0.0;
    /// The renderer's: the wait for the frame before, then this one prepared (figures, fog, HUD),
    /// assembled into its graph and uploaded, recorded and submitted.
    double render_ms = 0.0;
    double prepare_ms = 0.0;
    double assemble_ms = 0.0;
    double record_ms = 0.0;
    double device_wait_ms = 0.0;
    double gi_device_ms = 0.0;
    double fog_device_ms = 0.0;
    double opaque_device_ms = 0.0;
    double shadow_device_ms = 0.0;
    double depth_device_ms = 0.0;
    unsigned draws = 0;

    [[nodiscard]] double whole_ms() const noexcept { return game_ms + render_ms; }
};

/// The nearest-rank percentile `p` in [0, 100] of `values`: the smallest value at least `p`
/// percent of them do not exceed. Zero for none.
[[nodiscard]] inline double percentile(std::vector<double> values, double p) {
    if (values.empty()) {
        return 0.0;
    }
    std::ranges::sort(values);
    const double rank = (p / 100.0) * static_cast<double>(values.size());
    auto index = static_cast<std::size_t>(rank);
    if (static_cast<double>(index) < rank) {
        ++index;
    }
    index = index == 0 ? 0 : index - 1;
    return values[std::min(index, values.size() - 1)];
}

/// The whole frames' summary.
struct FrameSummary {
    std::size_t frames = 0;
    double mean_ms = 0.0;
    double p50_ms = 0.0;
    double p99_ms = 0.0;
    double worst_ms = 0.0;
    /// The worst frame's number and halves: where to look first.
    unsigned long long worst_frame = 0;
    double worst_game_ms = 0.0;
    double worst_render_ms = 0.0;
};

[[nodiscard]] inline FrameSummary summarise(const std::vector<FrameCost>& costs) {
    FrameSummary summary;
    summary.frames = costs.size();
    if (costs.empty()) {
        return summary;
    }
    std::vector<double> whole;
    whole.reserve(costs.size());
    double total = 0.0;
    const FrameCost* worst = &costs.front();
    for (const FrameCost& cost : costs) {
        whole.push_back(cost.whole_ms());
        total += cost.whole_ms();
        if (cost.whole_ms() > worst->whole_ms()) {
            worst = &cost;
        }
    }
    summary.mean_ms = total / static_cast<double>(costs.size());
    summary.p50_ms = percentile(whole, 50.0);
    summary.p99_ms = percentile(whole, 99.0);
    summary.worst_ms = worst->whole_ms();
    summary.worst_frame = worst->frame;
    summary.worst_game_ms = worst->game_ms;
    summary.worst_render_ms = worst->render_ms;
    return summary;
}

/// The log's header and one line a frame, comma-separated.
inline constexpr const char* kFrameLogHeader =
    "frame,ticks,whole_ms,game_ms,swift_fixed_ms,lockstep_ms,physics_ms,fog_ms,swift_frame_ms,"
    "gi_ms,ui_ms,render_ms,prepare_ms,assemble_ms,record_ms,device_wait_ms,gi_device_ms,"
    "fog_device_ms,draws,opaque_device_ms,shadow_device_ms,depth_device_ms\n";

/// Write `costs` to `path`. False when the file cannot be written.
[[nodiscard]] inline bool write_frame_log(const std::string& path,
                                          const std::vector<FrameCost>& costs) {
    std::FILE* file = std::fopen(path.c_str(), "w");
    if (file == nullptr) {
        return false;
    }
    std::fputs(kFrameLogHeader, file);
    for (const FrameCost& cost : costs) {
        std::fprintf(file,
                     "%llu,%u,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,"
                     "%.4f,%.4f,%.4f,%u,%.4f,%.4f,%.4f\n",
                     cost.frame, cost.ticks, cost.whole_ms(), cost.game_ms, cost.swift_fixed_ms,
                     cost.lockstep_ms, cost.physics_ms, cost.fog_ms, cost.swift_frame_ms,
                     cost.gi_ms, cost.ui_ms, cost.render_ms, cost.prepare_ms, cost.assemble_ms,
                     cost.record_ms, cost.device_wait_ms, cost.gi_device_ms, cost.fog_device_ms,
                     cost.draws, cost.opaque_device_ms, cost.shadow_device_ms,
                     cost.depth_device_ms);
    }
    return std::fclose(file) == 0;
}

}  // namespace sample::rts

#endif  // CY_SAMPLE_RTS_API_FRAME_TIMING_H
