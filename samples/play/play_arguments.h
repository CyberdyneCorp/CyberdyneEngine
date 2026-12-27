// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_PLAY_PLAY_ARGUMENTS_H
#define CY_SAMPLE_PLAY_PLAY_ARGUMENTS_H
// play_arguments.h — the command line every played game takes, and the report it prints.
//
//   --play                       open a window and play (what `just play-fps` / `play-tps` run)
//   --window <w>x<h>             the window's size (1280x720)
//   --fullscreen                 borderless, at the desktop's resolution
//   --no-vsync                   present the newest frame without waiting for the display
//   --no-draw                    a window and no device: the play loop driven with no picture
//   --headless                   SDL's dummy video driver: no display either (what CI runs)
//   --frames <n>                 stop after n frames
//   --fixed-clock                one step a frame whatever the wall says: reproducible runs
//   --no-focus-pause             another window taking the focus does not pause (a film, a timing)
//   --input-script <file>        platform events at given frames (input_script.h)
//   --bindings <file>            a player's rebinding (bindings_file.h), kept with the settings
//   --settings <file>            the player's settings file (player_settings.h); a person's --play
//                                keeps them in the user's configuration directory without it
//   --pipelines <file>           the device's compiled pipelines, kept between runs; a person's
//                                --play keeps them in the user's cache directory without it
//   --audio <device|simulated|off>  the output device (play_audio.h); a person's --play sounds on
//                                the platform's device, a headless or scripted one on none
//   --capture <dir>              every --capture-every <n>-th presented frame as a PNG there
//   --validation                 the graphics API's validation layer (off when playing)
//   --any-core                   the main thread wherever the system puts it
//   --fast-cores                 the main thread on a hybrid processor's fast cores even with no
//                                picture; with one that is the default (thread_placement.h)
//   --frame-log <file>           every frame's phases and the game's scopes, as CSV (frame_log.h)
//
// The report is the `play` lines a test reads: what the loop did, what paused it, the frame times
// at the window's size, the sound, and which cores the main thread was kept on.

#include <cy/core/base/types.h>

#include <string>

#include "play_host.h"

namespace cy::play {

struct PlayArguments {
    bool play = false;
    PlayOptions options;
    std::string capture_directory;
    std::string input_script;
    std::string bindings;
    std::string settings;
    std::string pipelines;
    std::string ship_settings;
    std::string frame_log;
    /// `--audio` was given: the default for the run is not applied over it.
    bool audio_given = false;
};

/// Consume the play flag at `argv[index]` (and its value). True when it was one.
[[nodiscard]] bool parse_play_flag(int argc, char** argv, int& index, PlayArguments& out) noexcept;

/// The defaults that depend on the rest of the command line, once it is all parsed. A PERSON's
/// `--play` — a window, no input script — sounds on the platform's device and keeps its settings in
/// `application`'s configuration directory; a headless or scripted run does neither unless asked,
/// so the tests' runs and digests are what they were. `ship_settings` is a packaged game's
/// settings.cfg (`Launch::settings_file()`), or empty.
void finish_play_arguments(PlayArguments& out, const char* application,
                           const std::string& ship_settings);

/// Whether `--play` is on the command line, before anything else is parsed.
[[nodiscard]] bool wants_play(int argc, char** argv) noexcept;

/// The `play` report lines.
void print_play_report(const PlayReport& report) noexcept;

}  // namespace cy::play

#endif  // CY_SAMPLE_PLAY_PLAY_ARGUMENTS_H
