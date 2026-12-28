// SPDX-License-Identifier: MIT
// When the viewport's frame drops its temporal history. No device: the decision is plain values.

#include <cy/test/test.h>

#include "driven_camera.h"
#include "frame_history.h"

#include <cmath>

using cy::u32;
using cy::u64;
using cy::Vec3;
using cy::sample::editor_window::driven_camera;
using cy::sample::editor_window::FrameHistory;
using cy::sample::editor_window::FrameView;

namespace {

constexpr Vec3 kAhead{0.0F, 0.0F, -1.0F};

/// What one frame is drawn with.
struct Drawn {
    u32 light = 1;
    u32 late = 0;
    FrameView view = {7, {}, kAhead};
};

[[nodiscard]] bool settle(FrameHistory& history, const Drawn& drawn) {
    history.begin();
    history.sign(&drawn.light, sizeof(drawn.light));
    // As the frame's GI state is: known only once everything else is signed.
    history.sign(&drawn.late, sizeof(drawn.late));
    return history.settle(drawn.view);
}

/// Draw one whole frame. True when it dropped its history.
[[nodiscard]] bool draw(FrameHistory& history, const Drawn& drawn) {
    const bool dropped = settle(history, drawn);
    history.drawn();
    return dropped;
}

}  // namespace

CY_TEST_CASE("a view nothing changes in drops its history on the first frame only") {
    FrameHistory history;
    CY_CHECK(draw(history, {}));
    for (u32 frame = 0; frame < 16; ++frame) {
        CY_CHECK_FALSE(draw(history, {}));
    }
}

CY_TEST_CASE("each change of what a frame shows drops its history once") {
    const Drawn changes[] = {
        {.light = 2},
        {.late = 1},
        {.view = {8, {}, kAhead}},
        {.view = {7, {}, Vec3{1.0F, 0.0F, 0.0F}}},
        {.view = {7, {}, Vec3{0.0F, 0.0F, 1.0F}}},
        {.view = {7, Vec3{0.0F, 0.0F, 5.0F}, kAhead}},
    };
    for (const Drawn& changed : changes) {
        FrameHistory history;
        (void)draw(history, {});
        CY_REQUIRE_FALSE(draw(history, {}));
        CY_CHECK(draw(history, changed));
        CY_CHECK_FALSE(draw(history, changed));
        CY_CHECK(draw(history, {}));
    }
}

CY_TEST_CASE("a camera that travels keeps its history until it turns fast") {
    struct Turn {
        cy::f32 radians;
        bool dropped;
    };
    // Six degrees a frame is a quick turn of the mouse, and left a ghost of the player behind it.
    for (const Turn turn :
         {Turn{0.0F, false}, Turn{0.008F, false}, Turn{0.01F, true}, Turn{0.1047F, true}}) {
        FrameHistory history;
        (void)draw(history, {});
        for (u32 frame = 1; frame <= 60; ++frame) {
            const cy::f32 angle = turn.radians * static_cast<cy::f32>(frame);
            const Vec3 forward{std::sin(angle), 0.0F, -std::cos(angle)};
            const Vec3 position{0.5F * static_cast<cy::f32>(frame), 0.0F, 0.0F};  // 30 m/s
            CY_CHECK_EQ(draw(history, {.view = {7, position, forward}}), turn.dropped);
        }
    }
}

CY_TEST_CASE("a cut asked for outside a frame holds until a frame is drawn") {
    FrameHistory history;
    (void)draw(history, {});
    CY_CHECK(history.kept_so_far());
    history.cut();
    CY_CHECK_FALSE(history.kept_so_far());
    CY_CHECK(settle(history, {}));  // and this frame failed
    CY_CHECK(draw(history, {}));
    CY_CHECK_FALSE(draw(history, {}));
}

CY_TEST_CASE("a change seen by a frame that failed is still a change to the next") {
    FrameHistory history;
    (void)draw(history, {});
    CY_CHECK(settle(history, {.light = 2}));
    CY_CHECK(draw(history, {.light = 2}));
    CY_CHECK_FALSE(draw(history, {.light = 2}));
}

// The playable level's character does this. Its game shook although the edit view did not.
CY_TEST_CASE("a behaviour that sets its camera's target every frame keeps the history") {
    FrameHistory history;
    cy::camera::EvaluatedCamera driven;
    driven.history_id = 21;
    (void)draw(history, {.view = {driven_camera(driven), {}, kAhead}});
    for (u32 frame = 0; frame < 8; ++frame) {
        ++driven.cut_epoch;
        CY_CHECK_FALSE(draw(history, {.view = {driven_camera(driven), {}, kAhead}}));
    }
    driven.history_id = 22;
    CY_CHECK(draw(history, {.view = {driven_camera(driven), {}, kAhead}}));
}

CY_TEST_CASE("what is kept of the world goes only with the place, not with a turn or the light") {
    struct Change {
        Drawn drawn;
        bool cuts = false;
    };
    const Change changes[] = {
        {{.light = 2}, false},
        {{.late = 1}, false},
        {{.view = {7, {}, Vec3{1.0F, 0.0F, 0.0F}}}, false},
        {{.view = {7, Vec3{0.0F, 0.0F, 3.0F}, kAhead}}, false},
        {{.view = {7, Vec3{0.0F, 0.0F, 5.0F}, kAhead}}, true},
        {{.view = {8, {}, kAhead}}, true},
    };
    for (const Change& change : changes) {
        FrameHistory history;
        (void)settle(history, {});
        CY_CHECK(history.cuts_world());
        history.drawn();
        (void)settle(history, change.drawn);
        CY_CHECK_EQ(history.cuts_world(), change.cuts);
    }
    FrameHistory history;
    (void)draw(history, {});
    history.cut();
    (void)settle(history, {});
    CY_CHECK(history.cuts_world());
}
