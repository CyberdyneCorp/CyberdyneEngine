// The overlay rasteriser's bounds checking, over geometry that is mostly off the canvas. M7 task
// 5b.3.
//
// INTEGRATION RATHER THAN UNIT, and the reason is the rasteriser rather than the assertion. A gizmo
// whose handles sit at (-50, -50) and (400, 400) on a 24x24 frame makes `draw_gizmo` walk axis
// lines hundreds of pixels long of which about a dozen land inside, and every one of those steps
// goes through the bounds-checked blend this case exists to exercise. Shortening the lines is the
// one thing that would make it cheaper and it is also the thing that would stop it testing
// anything: the property is that a coordinate far outside the canvas is clipped rather than
// written.
//
// It was found by M7's closing gate. In the Debug configuration on a quiet machine it measured 0.81
// to 0.98 ms of CPU against the unit suite's 1.00 ms — two per cent of margin at worst — and 1.94
// ms on the same machine while the four-profile build was running, which is what took
// `unit.editor_window_runtime` down in that run. Its siblings in `test_runtime.cpp` draw into the
// frame rather than past it and are an order of magnitude cheaper.
//
// The canvas is built inline rather than through `test_runtime.cpp`'s `Frame`, because this case
// needs a cleared buffer and one pixel back and nothing else that helper offers.

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include "overlay.h"

using cy::f32;
using cy::u32;
using cy::u8;
using namespace cy::sample::editor_window;

CY_TEST_CASE("drawing outside the frame is clipped rather than corrupting memory") {
    // A handle whose object is at the edge of the viewport is drawn partly off it, and every
    // rasteriser in overlay.cpp goes through one bounds-checked blend for exactly that reason.
    constexpr u32 kAcross = 24;
    constexpr u32 kDown = 24;
    cy::Array<u8> pixels;
    CY_REQUIRE(pixels.resize(static_cast<cy::usize>(kAcross) * kDown * 4));
    for (cy::usize index = 0; index < pixels.size(); index += 4) {
        pixels[index] = 0;
        pixels[index + 1] = 0;
        pixels[index + 2] = 0;
        pixels[index + 3] = 0xFF;
    }
    const Canvas canvas{pixels.data(), kAcross, kDown};

    cy::render::GizmoLayout layout;
    layout.frame_id = 1;
    layout.centre_x = 0.0F;
    layout.centre_y = 0.0F;
    layout.extent = 100.0F;
    CY_REQUIRE(layout.spots.push_back(
        cy::render::GizmoHandleSpot{cy::render::GizmoHandle::AxisX, -50.0F, -50.0F, 9.0F, 1.0F}));
    CY_REQUIRE(layout.spots.push_back(
        cy::render::GizmoHandleSpot{cy::render::GizmoHandle::AxisY, 400.0F, 400.0F, 9.0F, 1.0F}));
    draw_gizmo(canvas, layout, cy::render::GizmoHandle::Count);
    draw_selection_marker(canvas, -20.0F, 200.0F, 30.0F);
    draw_light_marker(canvas, 12.0F, 12.0F, cy::render::LightKind::Point);
    draw_camera_marker(canvas, 2.0F, 2.0F);
    draw_decal_marker(canvas, 21.0F, 2.0F);
    draw_direction_marker(canvas, 12.0F, 12.0F, 40.0F, 40.0F, true);

    // Reaching here without a sanitiser report is the assertion; the pixel is a witness that the
    // canvas was not simply ignored.
    const cy::usize centre = ((cy::usize{12} * kAcross) + 12U) * 4U;
    CY_CHECK(pixels[centre] > 0);
}

CY_TEST_CASE("an audio source is drawn with a solid inner ring and a dashed outer ring") {
    // #29: the viewport's spatial audio preview. The caller projects min_distance and
    // max_distance to pixels; this draws them. Integration for the reason above: the outer ring is
    // walked along its perimeter, which is several hundred discs.
    constexpr u32 kSide = 160;
    cy::Array<u8> pixels;
    CY_REQUIRE(pixels.resize(static_cast<cy::usize>(kSide) * kSide * 4));
    for (cy::usize index = 0; index < pixels.size(); ++index) {
        pixels[index] = (index % 4 == 3) ? 0xFF : 0;
    }
    const Canvas canvas{pixels.data(), kSide, kSide};
    draw_audio_source_marker(canvas, 80.0F, 80.0F, 20.0F, 60.0F);
    const auto green = [&](u32 x, u32 y) {
        return pixels[(((static_cast<cy::usize>(y) * kSide) + x) * 4) + 1];
    };
    CY_CHECK(green(100, 80) > 120);  // the inner ring, where attenuation starts
    CY_CHECK(green(80, 100) > 120);  // ...and it is solid all the way round
    CY_CHECK(green(139, 80) > 120);  // the outer ring's first dash
    CY_CHECK(green(139, 86) < 40);   // ...and the gap after it: dashed, not solid
    CY_CHECK(green(80, 120) < 40);   // nothing between the two radii
    CY_CHECK(green(77, 80) > 120);   // the speaker at the source itself
    // Teal, which is neither the light's yellow nor the camera's blue.
    const cy::usize at = ((cy::usize{80} * kSide) + 100U) * 4U;
    CY_CHECK(pixels[at + 1] > pixels[at]);
    CY_CHECK(pixels[at + 2] > pixels[at]);
}
