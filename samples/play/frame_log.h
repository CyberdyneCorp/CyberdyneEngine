// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_PLAY_FRAME_LOG_H
#define CY_SAMPLE_PLAY_FRAME_LOG_H
// frame_log.h — every played frame's time, phase by phase, and the game's own scopes beside it:
// what `--frame-log <file>` writes, one CSV row a frame.
//
// A mean and a 99th percentile say THAT a frame was slow; a row says which part of it was, and
// what the game was doing then. The third-person game's 25-35 ms frames were found from these
// rows: the game's frame (not the draw, not the present) every time the hero crossed a GI brick
// boundary, and the GI's distance field re-solving the slab it uncovered.
//
//   frame       the frame's number, from zero (the warm frames included, and marked)
//   warm        1 for the frames the statistics leave out
//   input       the script's events, the platform pumped, the window's events
//   simulate    the fixed ticks
//   update      the game's frame: the interface, `onUpdate`, presentation's systems
//   draw        the game's draw, the device's time for it included where the renderer waits
//   present     the presenter: acquire, the interface, present, and the device idle again
//   work        everything but the present: what the budget holds
//   frame_ms    the whole frame
//   <scopes>    the game's own numbers for the frame (`PlayGame::frame_scopes`), by name

#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>

#include <string>
#include <vector>

namespace cy::play {

/// One of a game's own numbers for a frame: a scope's milliseconds, or a count.
struct FrameScope {
    const char* name = "";
    f64 value = 0.0;
};

/// A frame's phases, milliseconds.
struct FramePhases {
    f64 input = 0.0;
    f64 simulate = 0.0;
    f64 update = 0.0;
    f64 draw = 0.0;
    f64 present = 0.0;
    f64 whole = 0.0;

    [[nodiscard]] f64 work() const noexcept { return whole - present; }
};

class FrameLog {
public:
    /// One frame's row. The first row's scopes name the columns; a later row's are taken in that
    /// order, and a missing one is left empty.
    void add(u64 frame, bool warm, const FramePhases& phases, Span<const FrameScope> scopes);
    [[nodiscard]] usize rows() const noexcept { return rows_.size(); }
    /// The rows as CSV, the header first.
    [[nodiscard]] std::string csv() const;
    /// `csv()` written to `path`; false when it could not be.
    [[nodiscard]] bool write(const char* path) const;

private:
    struct Row {
        u64 frame = 0;
        bool warm = false;
        FramePhases phases;
        std::vector<f64> scopes;
    };
    std::vector<std::string> scope_names_;
    std::vector<Row> rows_;
};

}  // namespace cy::play

#endif  // CY_SAMPLE_PLAY_FRAME_LOG_H
