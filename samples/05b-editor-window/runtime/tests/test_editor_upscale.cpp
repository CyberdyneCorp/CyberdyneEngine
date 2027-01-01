// SPDX-License-Identifier: MIT
// An authored world drawn smaller than it is shown, in the frame that the viewport, Play and a
// packaged game draw. A part of `smoke.editor_effects`; how a picture is rebuilt from its samples
// is render.upscale's.
#include "effects_studio.h"
#include "selection_overlay.h"

namespace {
using namespace cy;
using namespace cy::effects_test;
using cy::sample::editor_window::SelectionOverlay;

struct Upscale {
    bool enabled = true;
    f32 scale = 0.5F;
    f32 sharpness = 0.0F;
};

Scene upscaled(Scene scene, const Upscale& upscale = {}) {
    return scene.object("Upscaling")
        .with("Upscaling", {{"bool", "enabled", upscale.enabled ? "true" : "false"},
                            {"float", "scale", number(upscale.scale)},
                            {"float", "sharpness", number(upscale.sharpness)}});
}

/// Lit boxes on a floor, with edges at every slope.
Scene boxes() {
    Scene scene;
    scene.box(Vec3{0.0F, -0.5F, 0.0F}, Vec3{40.0F, 1.0F, 40.0F})
        .box(Vec3{-1.2F, 0.7F, 0.0F}, Vec3{1.2F, 1.4F, 1.2F},
             Quat::from_axis_angle({0, 1, 0}, 0.4F))
        .box(Vec3{1.2F, 0.5F, 0.4F}, Vec3{1.0F, 1.0F, 1.0F}, Quat::from_axis_angle({0, 1, 0}, 1.0F))
        .sun(Vec3{0.6F, -1.0F, -0.5F}, 90000.0F);
    return scene;
}
const Camera kEye = look(Vec3{0.0F, 1.8F, 4.5F}, Vec3{0.0F, 0.4F, 0.0F});
/// More than one round of the jitter of a picture drawn at half its size.
constexpr u32 kSettled = 40;

Picture settle(Studio& studio, const Scene& scene, const Camera& camera, u32 frames,
               const char* name = nullptr) {
    for (u32 frame = 1; frame < frames; ++frame) {
        (void)studio.draw(scene, camera);
    }
    return studio.draw(scene, camera, name);
}
/// The mean difference of two pictures, in levels.
f64 apart(const Picture& a, const Picture& b) {
    CY_REQUIRE_EQ(a.size(), b.size());
    f64 sum = 0.0;
    for (usize at = 0; at < a.size(); ++at) {
        sum += static_cast<f64>(std::abs(level(a[at]) - level(b[at])));
    }
    return sum / static_cast<f64>(a.size());
}
f64 mean(const Picture& picture) {
    f64 sum = 0.0;
    for (const u32 texel : picture) {
        sum += static_cast<f64>(level(texel));
    }
    return sum / static_cast<f64>(picture.size());
}

}  // namespace

CY_TEST_CASE("a world that is not upscaled is drawn as before, byte for byte") {
    Studio plain(true);
    Studio asked(true);
    if (!plain.usable() || !asked.usable()) {
        return;
    }
    const auto& upscale = asked.frame().effects().upscale();
    for (const Upscale& nothing : {Upscale{.enabled = false}, Upscale{.scale = 1.0F}}) {
        CY_CHECK(asked.draw(upscaled(boxes(), nothing), kEye) == plain.draw(boxes(), kEye));
        CY_CHECK_FALSE(upscale.active());
        // The clouds' noise stays where it was too.
        CY_CHECK_EQ(upscale.noise_turn(), 0.0F);
    }
    // A frame that keeps no history has nothing to rebuild a picture from.
    Studio still(false);
    const Picture without = still.draw(boxes(), kEye);
    CY_CHECK(still.draw(upscaled(boxes()), kEye) == without);
    CY_CHECK_FALSE(still.frame().effects().upscale().active());
}

CY_TEST_CASE("a world drawn at half its size is close to the whole one, and sharper where asked") {
    Studio studio(true);
    if (!studio.usable()) {
        return;
    }
    const AuthoredFrame& frame = studio.frame();
    const Picture whole = settle(studio, boxes(), kEye, kSettled, "upscale-off");
    CY_CHECK_EQ(frame.scene_width(), studio.extent().width);
    const Picture first = studio.draw(upscaled(boxes()), kEye);
    CY_CHECK_EQ(frame.scene_width(), studio.extent().width / 2U);
    CY_CHECK_EQ(frame.scene_height(), studio.extent().height / 2U);
    // What is seen through has no motion of its own: the upscaler is told where it is.
    CY_CHECK(frame.effects().upscale().report().reactive);
    const Picture half = settle(studio, upscaled(boxes()), kEye, kSettled, "upscale-half");
    std::printf("upscaled: %.3f levels from the whole picture, %.3f in the first frame\n",
                apart(half, whole), apart(first, whole));
    CY_CHECK_LT(apart(half, whole), 0.8);
    CY_CHECK_LT(apart(half, whole), apart(first, whole));
    const Picture sharp = settle(studio, upscaled(boxes(), {.sharpness = 1.0F}), kEye, 2);
    CY_CHECK_GT(apart(sharp, half), 0.05);
    // And whole again when it is switched off.
    const Picture again = settle(studio, boxes(), kEye, kSettled);
    CY_CHECK_EQ(frame.scene_width(), studio.extent().width);
    CY_CHECK_LT(apart(again, whole), 0.1);
}

CY_TEST_CASE("a lake drawn at half its size is the whole one's, from over it and from in it") {
    Studio studio(true);
    if (!studio.usable()) {
        return;
    }
    Scene lake = boxes();
    lake.object("Lake")
        .at(Vec3{0.0F, 0.6F, 0.0F}, Vec3{30.0F, 1.0F, 30.0F})
        .with("Lake", {{"text", "shape", quoted("box")},
                       {"float", "depth_metres", "2"},
                       {"float", "clarity_metres", "6"},
                       {"float", "ripples", "0"}});
    const Camera under = look(Vec3{0.0F, 0.3F, 4.5F}, Vec3{0.0F, 0.2F, 0.0F});
    u32 name = 0;
    for (const Camera& eye : {kEye, under}) {
        const bool over = name++ == 0U;
        const Picture dry = settle(studio, boxes(), eye, 2);
        const Picture whole =
            settle(studio, lake, eye, kSettled, over ? "lake-whole" : "under-whole");
        const Picture half =
            settle(studio, upscaled(lake), eye, kSettled, over ? "lake-half" : "under-half");
        std::printf(
            "%s a lake: %.3f levels from the whole picture, which is %.3f from the dry one\n",
            over ? "over" : "in", apart(half, whole), apart(whole, dry));
        CY_CHECK_GT(apart(whole, dry), 5.0);
        CY_CHECK_LT(apart(half, whole), 1.0);
    }
}

CY_TEST_CASE("a player's scale goes before the world's, and no farther than a half") {
    Studio studio(true);
    if (!studio.usable()) {
        return;
    }
    const AuthoredFrame& frame = studio.frame();
    studio.frame().prefer_upscaling({.scale = 0.75F, .sharpness = {}});
    (void)studio.draw(boxes(), kEye);
    CY_CHECK_EQ(frame.scene_width(), 480U);
    studio.frame().prefer_upscaling({.scale = 0.1F, .sharpness = {}});
    (void)studio.draw(upscaled(boxes(), {.scale = 0.75F}), kEye);
    CY_CHECK_EQ(frame.scene_width(), 320U);
    studio.frame().prefer_upscaling({.scale = 1.0F, .sharpness = {}});
    (void)studio.draw(upscaled(boxes()), kEye);
    CY_CHECK_EQ(frame.scene_width(), 640U);
}

CY_TEST_CASE("a camera that turns keeps what an upscaled picture was rebuilt from") {
    Studio studio(true);
    if (!studio.usable()) {
        return;
    }
    // Two degrees a frame, which ends the history of temporal anti-aliasing.
    const auto turned = [](u32 frame) {
        const f32 by = 0.035F * (static_cast<f32>(frame) - 20.0F);
        return look(Vec3{0.0F, 1.8F, 4.5F},
                    Vec3{4.5F * std::sin(by), 0.4F, 4.5F - (4.5F * std::cos(by))});
    };
    (void)studio.draw(boxes(), turned(0));
    (void)studio.draw(boxes(), turned(1));
    CY_CHECK(studio.frame().history_dropped());
    for (u32 frame = 2; frame < 20; ++frame) {
        (void)studio.draw(upscaled(boxes()), turned(frame));
        CY_CHECK_EQ(studio.frame().history_dropped(), frame == 2U);
    }
    // And one that is somewhere else starts over.
    (void)studio.draw(upscaled(boxes()), look(Vec3{0.0F, 9.0F, 20.0F}, Vec3{}));
    CY_CHECK(studio.frame().history_dropped());
}

CY_TEST_CASE("an automatic exposure meters the whole of an upscaled picture") {
    Studio studio(true);
    if (!studio.usable()) {
        return;
    }
    const auto exposed = [](Scene scene) {
        return scene.object("Exposure")
            .with("Exposure", {{"text", "mode", "\"automatic\""}, {"float", "ev100", "14"}});
    };
    f32 seconds = 0.0F;
    const auto drawn = [&](const Scene& scene) {
        Picture picture;
        for (u32 frame = 0; frame < 12U; ++frame) {
            seconds += 1.0F;
            picture = studio.draw(scene, kEye, nullptr, seconds);
        }
        return mean(picture);
    };
    const f64 whole = drawn(exposed(boxes()));
    const f64 half = drawn(upscaled(exposed(boxes())));
    std::printf("metered: %.2f whole, %.2f upscaled\n", whole, half);
    CY_CHECK_NEAR(half, whole, 1.5);
}

CY_TEST_CASE("an outline is drawn over an upscaled picture at the picture's own size") {
    constexpr rendering::selection::HighlightColour kPink{255, 0, 255, 255};
    struct Outlined {
        i64 outline = 0;
        /// Pixels that a mark changed and that are not its outline.
        i64 tinted = 0;
    };
    bool drew = false;
    const auto drawn = [&](const Scene& scene, const char* name) {
        Outlined out;
        Studio studio(true);
        if (!studio.usable()) {
            return out;
        }
        drew = true;
        SelectionOverlay outlines(allocator());
        CY_REQUIRE(studio.frame().add_overlay(outlines).has_value());
        ser::World world(allocator());
        studio.read(scene, world);
        for (u32 frame = 1; frame < kSettled; ++frame) {
            (void)studio.draw(world, kEye);
        }
        // The box on the left, in the next picture and not in this one. They are of two moments of
        // the jitter, which a settled picture hardly shows.
        const Picture plain = studio.draw(world, kEye);
        CY_REQUIRE(outlines.marks().select(world.nodes()[1].identity, kPink).has_value());
        const Picture marked = studio.draw(world, kEye, name);
        for (usize at = 0; at < plain.size(); ++at) {
            const bool pink = marked[at] == kPink.packed();
            out.outline += pink ? 1 : 0;
            out.tinted += !pink && std::abs(level(marked[at]) - level(plain[at])) > 12.0F ? 1 : 0;
        }
        return out;
    };
    const Outlined whole = drawn(boxes(), "outline-whole");
    const Outlined half = drawn(upscaled(boxes()), "outline-upscaled");
    std::printf("outline: %lld pixels whole, %lld upscaled; tinted %lld and %lld\n",
                static_cast<long long>(whole.outline), static_cast<long long>(half.outline),
                static_cast<long long>(whole.tinted), static_cast<long long>(half.tinted));
    if (!drew) {
        return;
    }
    CY_REQUIRE((whole.outline > 100));
    // One drawn small and scaled would be twice as wide. The edge it follows is that of the smaller
    // scene, so the two are not the same to a tenth.
    CY_CHECK_GT(half.outline, whole.outline * 3 / 4);
    CY_CHECK_LT(half.outline, whole.outline * 5 / 4);
    // No more of the box counts as hidden than there is at its edge.
    CY_CHECK_LE(half.tinted, whole.tinted + (whole.outline / 10));
}
