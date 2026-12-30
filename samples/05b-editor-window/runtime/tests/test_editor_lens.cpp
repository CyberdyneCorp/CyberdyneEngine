// SPDX-License-Identifier: MIT
// The depth of field and the motion blur of a world's camera, in the frame that the viewport, Play
// and a packaged game draw. A part of `smoke.editor_effects`; what the two gather is
// render.depth_of_field's and render.motion_blur's.
#include "effects_studio.h"

#include <optional>

namespace {
using namespace cy;
using namespace cy::effects_test;

constexpr f32 kNearRow = 3.0F;
constexpr f32 kFarRow = 24.0F;
const Camera kEye = look(Vec3{0.0F, 1.2F, 0.0F}, Vec3{0.0F, 1.2F, -10.0F});
/// More than the history of temporal anti-aliasing keeps.
constexpr u32 kSettled = 24;

/// Upright bars, a near row on the left and a far one on the right.
Scene bars() {
    Scene scene;
    scene.box(Vec3{0.0F, -0.5F, -20.0F}, Vec3{80.0F, 1.0F, 80.0F});
    for (u32 bar = 0; bar < 5U; ++bar) {
        const auto step = static_cast<f32>(bar);
        scene.box(Vec3{-1.3F + (0.22F * step), 1.2F, -kNearRow}, Vec3{0.08F, 1.2F, 0.08F});
        scene.box(Vec3{2.0F + (1.76F * step), 1.2F, -kFarRow}, Vec3{0.64F, 9.6F, 0.64F});
    }
    return scene.sun(Vec3{0.3F, -0.6F, -1.0F}, 90000.0F);
}

/// The world's camera, whose own place no picture here is taken from.
Scene& camera(Scene& scene) {
    return scene.object("Camera")
        .at(Vec3{0.0F, 1.2F, 0.0F})
        .with("Camera", {{"bool", "enabled", "true"}});
}
Scene focused(f32 distance, f32 blur = 1.0F, bool enabled = true) {
    Scene scene = bars();
    return camera(scene).with("DepthOfField", {{"bool", "enabled", enabled ? "true" : "false"},
                                               {"float", "focus_distance", number(distance)},
                                               {"float", "blur", number(blur)}});
}
Scene shuttered(f32 amount, f32 of_camera = 1.0F) {
    Scene scene = bars();
    return camera(scene).with("MotionBlur", {{"bool", "enabled", "true"},
                                             {"float", "amount", number(amount)},
                                             {"float", "camera", number(of_camera)}});
}

/// How steep the edges of a row of bars are: the mean square of what neighbouring pixels differ by.
/// A blur spreads the same step over more of them.
f64 contrast(const Picture& picture, f32 distance, const Extent& extent = {}) {
    const bool near = distance == kNearRow;
    const f32 half = near ? 0.05F : 0.4F;
    const f32 first = near ? -1.3F : 2.0F;
    const f32 last = near ? -0.42F : 9.04F;
    const Vec2 from = seen_at(kEye, Vec3{first - half, 1.4F, -distance}, extent);
    const Vec2 to = seen_at(kEye, Vec3{last + half, 1.0F, -distance}, extent);
    f64 sum = 0.0;
    u32 count = 0;
    for (auto y = static_cast<usize>(from.y); y < static_cast<usize>(to.y); ++y) {
        for (auto x = static_cast<usize>(from.x); x < static_cast<usize>(to.x); ++x) {
            const usize at = (y * extent.width) + x;
            const f32 step = level(picture[at + 1U]) - level(picture[at]);
            sum += static_cast<f64>(step * step);
            ++count;
        }
    }
    CY_REQUIRE((count > 100U));
    return sum / static_cast<f64>(count);
}

Picture settle(Studio& studio, const Scene& scene, const char* name = nullptr) {
    for (u32 frame = 1; frame < kSettled; ++frame) {
        (void)studio.draw(scene, kEye);
    }
    return studio.draw(scene, kEye, name);
}

/// The last picture of a camera that slides `step` metres to the right in each frame.
Picture slide(Studio& studio, const Scene& scene, f32 step, const char* name = nullptr) {
    Picture last;
    constexpr u32 kFrames = 12;
    for (u32 frame = 0; frame <= kFrames; ++frame) {
        const f32 x = step * (static_cast<f32>(frame) - static_cast<f32>(kFrames));
        last = studio.draw(scene, look(Vec3{x, 1.2F, 0.0F}, Vec3{x, 1.2F, -10.0F}),
                           frame == kFrames ? name : nullptr);
    }
    return last;
}

}  // namespace

CY_TEST_CASE("a view that is not the camera's is drawn without its lens, byte for byte") {
    Studio plain(true);
    Studio asked(true);
    if (!plain.usable() || !asked.usable()) {
        return;
    }
    Scene both = focused(kNearRow);
    both.with("MotionBlur", {{"bool", "enabled", "true"}, {"float", "amount", "1"}});
    Scene without = bars();
    (void)camera(without);
    const auto same = [&](const Scene& scene) {
        for (const f32 x : {0.0F, 0.1F, 0.2F}) {
            const Camera eye = look(Vec3{x, 1.2F, 0.0F}, Vec3{x, 1.2F, -10.0F});
            CY_CHECK(asked.draw(scene, eye) == plain.draw(without, eye));
        }
    };
    // The view a world is edited in.
    asked.frame().see_as(std::nullopt);
    same(both);
    // The camera's, whose effects are switched off or do nothing.
    asked.frame().see_as(0);
    same(focused(kNearRow, 1.0F, false));
    same(focused(kNearRow, 0.0F));
    same(shuttered(0.0F));
    // One that the world does not have.
    asked.frame().see_as(12345);
    same(both);
}

CY_TEST_CASE("what a camera is focused on is sharp and the rest is not") {
    Studio studio(true);
    if (!studio.usable()) {
        return;
    }
    studio.frame().see_as(0);
    const Picture off = settle(studio, bars(), "lens-off");
    const Picture near = settle(studio, focused(kNearRow), "lens-near");
    const Picture far = settle(studio, focused(kFarRow), "lens-far");
    const f64 near_row = contrast(off, kNearRow);
    const f64 far_row = contrast(off, kFarRow);
    std::printf("focus: near row %.2f, focused %.2f, else %.2f; far row %.2f, %.2f, %.2f\n",
                near_row, contrast(near, kNearRow), contrast(far, kNearRow), far_row,
                contrast(far, kFarRow), contrast(near, kFarRow));
    CY_CHECK_GT(contrast(near, kNearRow), near_row * 0.9);
    CY_CHECK_LT(contrast(near, kFarRow), far_row * 0.6);
    CY_CHECK_GT(contrast(far, kFarRow), far_row * 0.9);
    CY_CHECK_LT(contrast(far, kNearRow), near_row * 0.6);

    // The same where the picture is rebuilt from fewer samples: the lens is after that.
    const auto upscaled = [](Scene scene) {
        return scene.object("Upscaling")
            .with("Upscaling", {{"bool", "enabled", "true"}, {"float", "scale", "0.5"}});
    };
    const Picture whole = settle(studio, upscaled(bars()));
    const Picture small = settle(studio, upscaled(focused(kNearRow)), "lens-upscaled");
    CY_CHECK_GT(contrast(small, kNearRow), contrast(whole, kNearRow) * 0.9);
    CY_CHECK_LT(contrast(small, kFarRow), contrast(whole, kFarRow) * 0.6);
    // And no halo about what is sharp: the sky beside the near row is as dark as it was.
    f32 halo = 0.0F;
    for (const f32 beside : {-0.02F, 0.02F}) {
        for (u32 bar = 0; bar < 5U; ++bar) {
            const f32 x = -1.3F + (0.22F * static_cast<f32>(bar)) + std::copysign(0.04F, beside);
            const Vec3 sky{x + beside, 1.6F, -kNearRow};
            halo = std::max(halo, level_at(small, kEye, sky) - level_at(whole, kEye, sky));
        }
    }
    std::printf("focus: %.2f levels of halo\n", static_cast<double>(halo));
    CY_CHECK_LT(halo, 3.0F);
}

CY_TEST_CASE("a moving camera blurs what it passes, and a still one nothing") {
    Studio studio(true);
    Studio plain(true);
    if (!studio.usable() || !plain.usable()) {
        return;
    }
    studio.frame().see_as(0);
    Scene without = bars();
    (void)camera(without);
    // The first picture too, which has none before it.
    for (u32 frame = 0; frame < 4U; ++frame) {
        CY_CHECK_LE(worst_difference(studio.draw(shuttered(1.0F), kEye), plain.draw(without, kEye)),
                    1U);
    }
    // Eight pixels a frame for the near row and one for the far.
    constexpr f32 kStep = 0.065F;
    const Picture sharp = slide(studio, bars(), kStep, "motion-off");
    const Picture blurred = slide(studio, shuttered(1.0F), kStep, "motion-on");
    const Picture objects = slide(studio, shuttered(1.0F, 0.0F), kStep);
    std::printf("motion: near row %.2f, blurred %.2f, objects alone %.2f\n",
                contrast(sharp, kNearRow), contrast(blurred, kNearRow),
                contrast(objects, kNearRow));
    CY_CHECK_LT(contrast(blurred, kNearRow), contrast(sharp, kNearRow) * 0.7);
    CY_CHECK_GT(contrast(objects, kNearRow), contrast(sharp, kNearRow) * 0.95);
}

CY_TEST_CASE("an object that moves is blurred before a camera that stands") {
    Studio studio(true);
    if (!studio.usable()) {
        return;
    }
    studio.frame().see_as(0);
    // A block that slides across the picture; nothing else moves.
    const auto passing = [](f32 x, bool shutter) {
        Scene scene = shutter ? shuttered(1.0F) : bars();
        return scene.box(Vec3{x, 1.4F, -6.0F}, Vec3{0.3F, 0.5F, 0.3F});
    };
    // Objects that come, go and move leave the history alone in a game.
    studio.frame().set_playing(true);
    const auto drawn = [&](bool shutter, const char* name) {
        Picture last;
        for (u32 frame = 0; frame <= 12U; ++frame) {
            const f32 x = 0.1F * (static_cast<f32>(frame) - 12.0F);
            last = studio.draw(passing(x, shutter), kEye, frame == 12U ? name : nullptr);
        }
        return last;
    };
    const Picture sharp = drawn(false, "motion-object-off");
    const Picture blurred = drawn(true, "motion-object-on");
    u32 changed = 0;
    for (usize at = 0; at < sharp.size(); ++at) {
        changed += std::abs(level(sharp[at]) - level(blurred[at])) > 6.0F ? 1U : 0U;
    }
    const f64 rows = contrast(blurred, kNearRow) / contrast(sharp, kNearRow);
    std::printf("motion: %u pixels of a passing block, the bars at %.3f\n", changed, rows);
    CY_CHECK_GT(changed, 200U);
    CY_CHECK_LT(changed, 6000U);
    CY_CHECK_NEAR(rows, 1.0, 0.03);
}
