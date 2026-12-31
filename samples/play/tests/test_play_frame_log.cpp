// SPDX-License-Identifier: MIT
// `unit.play_host` — the frame log `--frame-log <file>` writes: a row a frame, the phases and the
// game's own scopes by name. See frame_log.h.

#include <cy/test/test.h>

#include <string>

#include "frame_log.h"
#include "play_arguments.h"

using cy::play::FrameLog;
using cy::play::FramePhases;
using cy::play::FrameScope;

CY_TEST_CASE("the frame log writes a row a frame, the phases and then the game's scopes") {
    FrameLog log;
    FramePhases phases;
    phases.input = 0.25;
    phases.simulate = 1.0;
    phases.update = 2.5;
    phases.draw = 6.0;
    phases.present = 1.5;
    phases.whole = 11.25;
    const FrameScope first[] = {{"gi_field_ms", 3.5}, {"bricks", 512.0}};
    log.add(0, true, phases, {first, 2});
    // A later frame names its scopes in another order and leaves one out: the columns are the
    // first row's, and the missing one is empty.
    const FrameScope second[] = {{"bricks", 0.0}};
    log.add(1, false, phases, {second, 1});
    CY_CHECK_EQ(log.rows(), 2U);
    CY_CHECK_EQ(log.csv(),
                std::string("frame,warm,input,simulate,update,draw,present,work,frame_ms,"
                            "gi_field_ms,bricks\n"
                            "0,1,0.250,1.000,2.500,6.000,1.500,9.750,11.250,3.500,512.000\n"
                            "1,0,0.250,1.000,2.500,6.000,1.500,9.750,11.250,,0.000\n"));
}

CY_TEST_CASE("--frame-log names the file the play host writes the log to") {
    std::string program = "game";
    std::string flag = "--frame-log";
    std::string path = "frames.csv";
    char* argv[] = {program.data(), flag.data(), path.data()};
    cy::play::PlayArguments arguments;
    int index = 1;
    CY_REQUIRE(cy::play::parse_play_flag(3, argv, index, arguments));
    CY_CHECK_EQ(index, 2);
    CY_REQUIRE(arguments.options.frame_log != nullptr);
    CY_CHECK_EQ(std::string(arguments.options.frame_log), path);
    // Without the flag, no log.
    CY_CHECK(cy::play::PlayArguments{}.options.frame_log == nullptr);
}

CY_TEST_CASE("--draw-unseen opens no window and draws all the same") {
    std::string program = "game";
    std::string flag = "--draw-unseen";
    char* argv[] = {program.data(), flag.data()};
    cy::play::PlayArguments arguments;
    int index = 1;
    CY_REQUIRE(cy::play::parse_play_flag(2, argv, index, arguments));
    CY_CHECK(arguments.options.headless);
    CY_CHECK(arguments.options.draw_unseen);
    CY_CHECK(!cy::play::PlayArguments{}.options.draw_unseen);
}

CY_TEST_CASE("compiled pipelines are kept where --pipelines says, and by no scripted run") {
    std::string program = "game";
    std::string flag = "--pipelines";
    std::string path = "mine.bin";
    char* argv[] = {program.data(), flag.data(), path.data()};
    cy::play::PlayArguments named;
    int index = 1;
    CY_REQUIRE(cy::play::parse_play_flag(3, argv, index, named));
    cy::play::finish_play_arguments(named, "CyberdyneTest", "");
    CY_REQUIRE(named.options.pipelines != nullptr);
    CY_CHECK_EQ(std::string(named.options.pipelines), path);

    cy::play::PlayArguments headless;
    headless.options.headless = true;
    cy::play::finish_play_arguments(headless, "CyberdyneTest", "");
    CY_CHECK(headless.options.pipelines == nullptr);
}
