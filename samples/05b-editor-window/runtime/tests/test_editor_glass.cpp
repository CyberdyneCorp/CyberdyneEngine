// SPDX-License-Identifier: MIT
// What see-through materials do in an authored world: what is before, inside and behind them, in
// fog, exposure, bloom, temporal smoothing and the fog of war, under a selection and a click, and
// what a material cooked before they were carried does. `smoke.editor_spot_shadows`, whose frame it
// shares. `render.model_surface` holds the material.
#include "selection_overlay.h"
#include "shadow_project.h"
#include "shadow_studio.h"
#include "war_fog.h"

#include <cy/gameplay/fog/fog_of_war.h>
#include <cy/servers/render/picking.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace cy;
using namespace cy::sample::shadow_studio;

namespace {

constexpr Vec3 kWhite{0.8F, 0.8F, 0.8F};
constexpr Vec3 kRed{0.9F, 0.05F, 0.05F};
constexpr Vec3 kBlue{0.05F, 0.05F, 0.9F};
constexpr Vec3 kPane{2.4F, 2.4F, 0.05F};
const Camera kFromAhead = look(Vec3{0.0F, 1.4F, 6.0F}, Vec3{0.0F, 1.2F, 0.0F});

/// The ground, a wall and a sun. What a test looks through goes in between.
Scene yard() {
    Scene scene(Lamp::Casting);
    scene.ground()
        .box(Vec3{0.0F, 2.0F, -4.0F}, Vec3{12.0F, 4.0F, 0.3F})
        .sun(Sun{.towards = Vec3{0.3F, -1.0F, -0.8F}, .intensity = 9.0e4F});
    return scene;
}
Scene& pane(Scene& scene, f32 z, const char* material) {
    return scene.box(Vec3{0.0F, 1.2F, z}, kPane).made_of(material);
}

u32 texel(const Picture& picture, Vec3 at) {
    const Pixel pixel = pixel_of(kFromAhead, at);
    return picture[(static_cast<usize>(pixel.y) * kWidth) + pixel.x];
}

}  // namespace

CY_TEST_CASE("panes are drawn from the furthest to the nearest, however the world lists them") {
    const Project project;
    project.cook("red", blended(kRed, 0.6F));
    project.cook("blue", blended(kBlue, 0.6F));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    const auto two = [](f32 red, f32 blue, bool red_first) {
        Scene scene = yard();
        if (red_first) {
            pane(scene, red, "red");
        }
        pane(scene, blue, "blue");
        if (!red_first) {
            pane(scene, red, "red");
        }
        return scene;
    };
    const Picture red_near = studio.draw(two(1.0F, 0.0F, true), kFromAhead, "glass-order");
    CY_CHECK_LE(apart(red_near, studio.draw(two(1.0F, 0.0F, false), kFromAhead)), 0);
    const Picture blue_near = studio.draw(two(0.0F, 1.0F, true), kFromAhead);
    const u32 over = texel(red_near, Vec3{0.3F, 1.5F, 0.0F});
    const u32 under = texel(blue_near, Vec3{0.3F, 1.5F, 0.0F});
    CY_CHECK_GT(lane(over, 0), lane(under, 0) + 15);
    CY_CHECK_GT(lane(under, 2), lane(over, 2) + 15);
}

CY_TEST_CASE(
    "glass tints what is behind it, and neither what is before it nor the ground's light") {
    const Project project;
    project.cook("green", glass(Vec3{0.1F, 1.0F, 0.1F}));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    // A ball a metre before the pane and another behind it.
    const auto balls = [](bool shown) {
        Scene scene = yard();
        scene.mesh("sphere", Vec3{-0.5F, 1.0F, 1.5F}, Vec3{0.5F, 0.5F, 0.5F})
            .mesh("sphere", Vec3{0.6F, 1.0F, -1.5F}, Vec3{0.5F, 0.5F, 0.5F});
        if (shown) {
            pane(scene, 0.0F, "green");
        }
        return scene;
    };
    const Picture without = studio.draw(balls(false), kFromAhead);
    CY_CHECK_EQ(studio.frame().glass_device_ms(), 0.0);
    const Picture through = studio.draw(balls(true), kFromAhead, "glass-tint");
    const Vec3 before{-0.5F, 1.25F, 1.9F};
    const Vec3 behind{0.6F, 1.25F, -1.1F};
    CY_CHECK_EQ(texel(through, before), texel(without, before));
    CY_CHECK_LT(lane(texel(through, behind), 0) * 3, lane(texel(without, behind), 0) * 2);
    CY_CHECK_LE(std::abs(lane(texel(through, behind), 1) - lane(texel(without, behind), 1)), 12);
    // Beside the pane nothing changed: it throws no shadow, and the ground beyond it has the sun.
    const Vec3 beside{1.6F, 0.0F, 0.6F};
    CY_CHECK_EQ(texel(through, beside), texel(without, beside));
    // The world without it is as it was, after a frame that had it.
    CY_CHECK(studio.draw(balls(false), kFromAhead) == without);
}

namespace {

/// What else a world may ask of its picture, over the same yard.
struct Around {
    const char* name = "";
    void (*add)(Scene& scene) = nullptr;
    /// How far alpha one may be from solid, levels. A bloom carries what the occlusion takes at the
    /// edges of a solid one into its middle.
    i32 off = 3;
};
constexpr Around kAround[] = {
    {"nothing", [](Scene&) {}},
    {"fog", [](Scene& scene) { scene.fog(60.0F); }},
    {"its own exposure", [](Scene& scene) { scene.exposure("automatic", 0.0F); }},
    {"bloom", [](Scene& scene) { scene.exposure("manual", 15.0F).bloom(0.4F); }, 5},
};

/// A pane of no alpha is as nothing in `studio`, and one of all of it as the solid one.
void check_ends(Studio& studio, const Around& around) {
    const auto draw = [&](const char* material, const char* name = nullptr) {
        Scene scene = yard();
        if (material != nullptr) {
            pane(scene, 0.0F, material);
        }
        around.add(scene);
        // An exposure of its own is what the frame before it was found to need.
        (void)studio.draw(scene, kFromAhead);
        (void)studio.draw(scene, kFromAhead);
        return studio.draw(scene, kFromAhead, name);
    };
    const Picture without = draw(nullptr);
    CY_CHECK_LE(apart(draw("nothing"), without), 1);
    const Picture solid = draw("solid");
    CY_CHECK_GT(apart(solid, without), 20);
    const Picture all = draw("all", "glass-solid");
    CY_TEST_MESSAGE("in ", std::string(around.name), " alpha one is ", apart(all, solid),
                    " from solid");
    // Its middle: at an edge the occlusion of the solid one reaches the wall behind it.
    for (const Vec3 at : {Vec3{0.0F, 1.2F, 0.0F}, Vec3{0.7F, 1.8F, 0.0F}}) {
        for (u32 index = 0; index < 3U; ++index) {
            CY_CHECK_LE(std::abs(lane(texel(all, at), index) - lane(texel(solid, at), index)),
                        around.off);
        }
    }
}

void cook_ends(const Project& project) {
    project.cook("nothing", blended(kRed, 0.0F));
    project.cook("all", blended(kRed, 1.0F));
    project.cook("solid", coloured(kRed));
}

}  // namespace

CY_TEST_CASE(
    "a pane with no alpha is not there and one with all of it is solid, whatever else is") {
    const Project project;
    cook_ends(project);
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    for (const Around& around : kAround) {
        check_ends(studio, around);
    }
}

CY_TEST_CASE("the fog of war lies over glass as it lies over what is behind it") {
    const Project project;
    cook_ends(project);
    project.cook("blue", blended(kBlue, 0.6F));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    // A team that sees nothing but the ground at one side, and one that has seen nothing.
    gameplay::fog::FogOfWar known(allocator());
    gameplay::fog::FogGridDescription grid;
    grid.width = 32;
    grid.height = 32;
    grid.origin_x_raw = -16 * gameplay::fog::kOneMetreRaw;
    grid.origin_z_raw = -16 * gameplay::fog::kOneMetreRaw;
    CY_REQUIRE(known.create(grid).has_value());
    cy::sample::editor_window::WarFog fog(allocator());
    CY_REQUIRE(studio.add_overlay(fog).has_value());
    Scene scene = yard();
    pane(scene, 0.0F, "blue");
    const Picture open = studio.draw(scene, kFromAhead);
    fog.show(&known, 1);
    const Picture hidden = studio.draw(scene, kFromAhead, "glass-war-fog");
    CY_REQUIRE(fog.drawn());
    const Vec3 in_pane{0.3F, 1.5F, 0.0F};
    for (u32 index = 0; index < 3U; ++index) {
        CY_CHECK_LT(lane(texel(hidden, in_pane), index) * 2, lane(texel(open, in_pane), index));
    }
    check_ends(studio, kAround[0]);
}

CY_TEST_CASE("temporal smoothing leaves glass and what is behind it where they are") {
    const Project project;
    cook_ends(project);
    project.cook("green", glass(Vec3{0.1F, 1.0F, 0.1F}));
    Studio smoothed(project.path(), true);
    Studio plain(project.path());
    if (!plain.usable()) {
        return;
    }
    Scene scene = yard();
    scene.mesh("sphere", Vec3{0.6F, 1.0F, -1.5F}, Vec3{0.5F, 0.5F, 0.5F});
    pane(scene, 0.0F, "green");
    // The camera goes by, and stops where the plain picture is taken from.
    const auto from = [](f32 aside) {
        return look(Vec3{aside, 1.4F, 6.0F}, Vec3{aside, 1.2F, 0.0F});
    };
    constexpr u32 kFrames = 24;
    Picture passing;
    for (u32 frame = 0; frame <= kFrames; ++frame) {
        passing = smoothed.draw(scene, from(0.03F * (static_cast<f32>(frame) - kFrames)),
                                "glass-smoothed");
    }
    const Picture still = plain.draw(scene, from(0.0F));
    u32 away = 0;
    for (usize at = 0; at < still.size(); ++at) {
        away += std::abs(lane(passing[at], 0) - lane(still[at], 0)) > 24 ? 1U : 0U;
    }
    std::printf("smoothed while passing: %u pixels are far from the plain picture\n", away);
    // The rims of the ball, the pane and the wall, and no trail behind any of them.
    CY_CHECK_LT(away, 1500U);
}

CY_TEST_CASE("a click finds glass as it finds a solid thing") {
    const Project project;
    project.cook("green", glass(Vec3{0.1F, 1.0F, 0.1F}));
    project.cook("solid", coloured(kWhite));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    std::vector<u64> found[2];
    for (const bool solid : {false, true}) {
        Scene scene = yard();
        scene.mesh("sphere", Vec3{0.0F, 0.8F, -1.5F}, Vec3{0.5F, 0.5F, 0.5F});
        pane(scene, 0.0F, solid ? "solid" : "green");
        (void)studio.draw(scene, kFromAhead);
        Array<render::GpuInstance> instances(allocator());
        Array<render::DrawItem> draws(allocator());
        CY_REQUIRE(studio.frame().publish(kFromAhead, instances, draws).has_value());
        Array<render::PickCandidate> under(allocator());
        const Vec3 eye{0.0F, 1.4F, 6.0F};
        CY_REQUIRE(render::pick_ray(instances.span(), draws.span(),
                                    Ray{eye, normalize(Vec3{0.0F, 1.0F, 0.0F} - eye)}, {}, under)
                       .has_value());
        for (const render::PickCandidate& candidate : under) {
            found[solid ? 1 : 0].push_back(candidate.stable_id);
        }
        CY_CHECK(std::ranges::count(found[solid ? 1 : 0], Studio::identity(scene, 4)) == 1);
    }
    CY_CHECK(found[0] == found[1]);
}

CY_TEST_CASE("a blended material that was cooked before is drawn solid, as it was") {
    const Project project;
    project.cook_as_before("before", blended(kRed, 0.3F));
    project.cook("now", blended(kRed, 0.3F));
    project.cook("solid", coloured(kRed));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    const auto draw = [&studio](const char* material) {
        Scene scene = yard();
        pane(scene, 0.0F, material);
        return studio.draw(scene, kFromAhead);
    };
    const Picture solid = draw("solid");
    CY_CHECK(draw("before") == solid);
    CY_CHECK_EQ(studio.frame().glass_device_ms(), 0.0);
    CY_CHECK(draw("now") != solid);
}

CY_TEST_CASE("a selected pane has its outline, where a solid one has it") {
    const Project project;
    project.cook("green", glass(Vec3{0.1F, 1.0F, 0.1F}));
    project.cook("solid", coloured(kWhite));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    cy::sample::editor_window::SelectionOverlay outline(allocator());
    CY_REQUIRE(studio.add_overlay(outline).has_value());
    std::vector<usize> drawn;
    for (const char* material : {"solid", "green"}) {
        Scene scene = yard();
        pane(scene, 0.0F, material);
        const Picture without = studio.draw(scene, kFromAhead);
        // The ground, the wall, the sun and then the pane.
        const u64 identity = Studio::identity(scene, 3);
        CY_REQUIRE(
            outline.marks().select(identity, rendering::selection::HighlightColour{}).has_value());
        const Picture with = studio.draw(scene, kFromAhead);
        outline.marks().clear();
        usize line = 0;
        for (usize at = 0; at < with.size(); ++at) {
            line += with[at] != without[at] ? 1U : 0U;
        }
        drawn.push_back(line);
    }
    CY_CHECK_GT(drawn[0], usize{500});
    CY_CHECK_EQ(drawn[1], drawn[0]);
}
