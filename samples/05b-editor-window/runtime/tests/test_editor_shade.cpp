// SPDX-License-Identifier: MIT
// Ambient occlusion and contact shadows of an authored world, in the frame that the viewport, Play
// and a packaged game draw. A part of `smoke.editor_effects`; what each pass finds in a depth
// buffer is render.occlusion's and render.contact_shadows'.
#include "effects_studio.h"

namespace {
using namespace cy;
using namespace cy::effects_test;

struct Shade {
    bool enabled = true;
    f32 reach = 1.0F;
    f32 strength = 1.0F;
};

Scene occluded(Scene scene, const Shade& shade = {}) {
    return scene.object("Ambient Occlusion")
        .with("AmbientOcclusion", {{"bool", "enabled", shade.enabled ? "true" : "false"},
                                   {"float", "radius", number(shade.reach)},
                                   {"float", "strength", number(shade.strength)}});
}
Scene touching(Scene scene, const Shade& shade = {.reach = 0.3F}) {
    return scene.object("Contact Shadows")
        .with("ContactShadows", {{"bool", "enabled", shade.enabled ? "true" : "false"},
                                 {"float", "length", number(shade.reach)},
                                 {"float", "strength", number(shade.strength)}});
}

/// Across the picture, two metres for one down.
const Vec3 kSun{2.0F, -1.0F, 0.0F};

/// A floor and a wall that stands on it, behind which no sun comes from.
Scene corner(f32 lux) {
    Scene scene;
    scene.box(Vec3{0.0F, -0.5F, 0.0F}, Vec3{40.0F, 1.0F, 40.0F})
        .box(Vec3{0.0F, 2.0F, -2.5F}, Vec3{12.0F, 4.0F, 1.0F})
        .sun(Vec3{0.3F, -1.0F, -1.0F}, lux);
    return scene;
}
const Camera kCorner = look(Vec3{0.0F, 2.0F, 5.0F}, Vec3{0.0F, 0.6F, -2.0F});
/// On the floor, a hand from the wall; and out in the open.
constexpr Vec3 kBeside{0.0F, 0.0F, -1.9F};
constexpr Vec3 kOpen{0.0F, 0.0F, 1.5F};

/// A floor and a low step on it, whose shadow is a few centimetres long.
Scene step(f32 height, bool shadow = true) {
    Scene scene;
    scene.box(Vec3{0.0F, -0.5F, 0.0F}, Vec3{40.0F, 1.0F, 40.0F})
        .box(Vec3{-1.0F, height * 0.5F, 0.0F}, Vec3{2.0F, height, 2.0F})
        .sun(kSun, 160000.0F, shadow);
    return scene;
}
const Camera kStep = look(Vec3{0.6F, 1.4F, 1.6F}, Vec3{0.1F, 0.0F, 0.0F});

}  // namespace

CY_TEST_CASE("a world without occlusion or contact shadows is drawn as before, byte for byte") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const auto& shade = studio.frame().effects().shade();
    const Picture without = studio.draw(corner(60000.0F), kCorner);
    CY_CHECK(studio.frame().effects().said().empty());
    CY_CHECK(studio.draw(occluded(corner(60000.0F), {.enabled = false}), kCorner) == without);
    CY_CHECK(studio.draw(occluded(corner(60000.0F), {.strength = 0.0F}), kCorner) == without);
    CY_CHECK(studio.draw(touching(corner(60000.0F), {.enabled = false}), kCorner) == without);
    CY_CHECK(studio.draw(touching(corner(60000.0F), {.strength = 0.0F}), kCorner) == without);
    CY_CHECK_FALSE(shade.occlusion_active());
    CY_CHECK_FALSE(shade.contact_active());
    CY_CHECK(studio.draw(touching(occluded(corner(60000.0F))), kCorner) != without);
    CY_CHECK(shade.occlusion_active());
    CY_CHECK(shade.contact_active());
    // Nor does either leave anything behind.
    CY_CHECK(studio.draw(corner(60000.0F), kCorner) == without);
}

CY_TEST_CASE("occlusion darkens the sky's light in a corner, and not the sun's nor an open floor") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const auto lost = [&](f32 lux, Vec3 place, const char* before, const char* after,
                          f32 strength = 2.0F) {
        const Picture without = studio.draw(corner(lux), kCorner, before);
        const Picture with =
            studio.draw(occluded(corner(lux), {.strength = strength}), kCorner, after);
        const f32 was = level_at(without, kCorner, place);
        return (was - level_at(with, kCorner, place)) / was;
    };
    const f32 by_sky = lost(0.0F, kBeside, "corner-sky-off", "corner-sky-on");
    const f32 by_sun = lost(200000.0F, kBeside, "corner-sun-off", "corner-sun-on");
    const f32 open = lost(0.0F, kOpen, nullptr, nullptr);
    CY_CHECK_GT(by_sky, 0.12F);
    CY_CHECK_LT(lost(0.0F, kBeside, nullptr, nullptr, 1.0F), by_sky * 0.8F);
    CY_CHECK_LT(by_sun, by_sky * 0.25F);
    CY_CHECK_LT(open, 0.02F);
}

CY_TEST_CASE("the fog before a corner is as bright with occlusion as without") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // A fog in which almost nothing is seen of the wall, seven metres away.
    const auto lost = [&](const char* visibility, const char* before, const char* after) {
        const auto foggy = [&](Scene scene) {
            return scene.object("Fog").with("VolumetricFog",
                                            {{"bool", "enabled", "true"},
                                             {"float", "visibility_metres", visibility},
                                             {"float", "falloff_height_metres", "200"}});
        };
        const Picture without = studio.draw(foggy(corner(0.0F)), kCorner, before);
        const Picture with =
            studio.draw(foggy(occluded(corner(0.0F), {.strength = 2.0F})), kCorner, after);
        const f32 was = level_at(without, kCorner, kBeside);
        CY_REQUIRE(was > 20.0F);
        return (was - level_at(with, kCorner, kBeside)) / was;
    };
    const f32 thin = lost("2000", "fog-thin-off", "fog-thin-on");
    const f32 thick = lost("6", "fog-thick-off", "fog-thick-on");
    std::printf("occlusion takes %.3f of a corner in thin fog and %.3f in thick\n",
                static_cast<double>(thin), static_cast<double>(thick));
    CY_CHECK_GT(thin, 0.1F);
    CY_CHECK_LT(thick, thin * 0.2F);
}

CY_TEST_CASE("occlusion does not darken again what the global illumination has darkened") {
    ser::World flat(allocator());
    ser::World flat_shaded(allocator());
    ser::World lit(allocator());
    ser::World lit_shaded(allocator());
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const auto by_gi = [](Scene scene) {
        return scene.object("Global Illumination")
            .with("GiSettings", {{"text", "mode", "\"dynamic\""}});
    };
    const Shade wide{.reach = 2.0F, .strength = 3.0F};
    studio.read(corner(0.0F), flat);
    studio.read(occluded(corner(0.0F), wide), flat_shaded);
    studio.read(by_gi(corner(0.0F)), lit);
    studio.read(by_gi(occluded(corner(0.0F), wide)), lit_shaded);
    // Farther from the wall than a cell of the GI is wide.
    constexpr Vec3 kAway{0.0F, 0.0F, -1.5F};
    const auto share = [](const Picture& without, const Picture& with, Vec3 place) {
        const f32 was = level_at(without, kCorner, place);
        CY_REQUIRE(was > 10.0F);
        return (was - level_at(with, kCorner, place)) / was;
    };
    const Picture plain = studio.draw(flat, kCorner);
    const Picture shaded = studio.draw(flat_shaded, kCorner);
    const auto settled = [&](const ser::World& world, const char* name) {
        if (!studio.light_by_gi(&world)) {
            return Picture{};
        }
        for (u32 frame = 0; frame < 48U; ++frame) {
            (void)studio.draw(world, kCorner);
        }
        return studio.draw(world, kCorner, name);
    };
    const Picture bounced = settled(lit, "gi-off");
    if (bounced.empty()) {
        return;
    }
    const Picture both = settled(lit_shaded, "gi-on");
    std::printf(
        "occlusion takes %.3f by the wall and %.3f away from it; under the GI %.3f and %.3f\n",
        static_cast<double>(share(plain, shaded, kBeside)),
        static_cast<double>(share(plain, shaded, kAway)),
        static_cast<double>(share(bounced, both, kBeside)),
        static_cast<double>(share(bounced, both, kAway)));
    CY_CHECK_GT(share(plain, shaded, kAway), 0.05F);
    CY_CHECK_LT(share(bounced, both, kAway), 0.02F);
    CY_CHECK_GT(share(bounced, both, kBeside), 0.03F);
    CY_CHECK_LT(share(bounced, both, kBeside), share(plain, shaded, kBeside));
}

CY_TEST_CASE("a contact shadow is the sun's, as dark as its shadow and no darker") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // Eight centimetres high: sixteen of shadow.
    const Picture mapped = studio.draw(step(0.08F), kStep, "step-off");
    const Picture traced = studio.draw(touching(step(0.08F)), kStep, "step-on");
    const f32 lit = level_at(mapped, kStep, Vec3{0.6F, 0.0F, 0.0F});
    const f32 dark = level_at(mapped, kStep, Vec3{0.05F, 0.0F, 0.0F});
    CY_REQUIRE(lit > dark + 40.0F);
    // In the shadow that the map has already, nothing is taken twice.
    CY_CHECK_NEAR(level_at(traced, kStep, Vec3{0.05F, 0.0F, 0.0F}), dark, 1.5F);
    // The open floor and the top of the step stay as they were.
    for (const Vec3 open :
         {Vec3{0.6F, 0.0F, 0.0F}, Vec3{0.5F, 0.0F, 0.5F}, Vec3{-0.5F, 0.08F, 0.0F}}) {
        CY_CHECK_NEAR(level_at(traced, kStep, open), level_at(mapped, kStep, open), 1.5F);
    }
    // Nothing that was dark is lit by it.
    u32 lighter = 0;
    for (usize at = 0; at < mapped.size(); ++at) {
        lighter += level(traced[at]) > level(mapped[at]) + 1.0F ? 1U : 0U;
    }
    CY_CHECK_EQ(lighter, 0U);
}

CY_TEST_CASE("a contact shadow reaches the foot of what throws it, from wherever it is seen") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // A centimetre and a half high, which the sun's map cannot tell from the floor.
    constexpr f32 kThin = 0.015F;
    constexpr Vec3 kFoot{0.012F, 0.0F, 0.0F};
    for (const f32 aside : {0.0F, 0.013F, 0.027F, 0.04F}) {
        const Camera camera =
            look(Vec3{0.35F + aside, 0.5F, 0.45F}, Vec3{0.02F + aside, 0.0F, 0.0F});
        const bool first = aside == 0.0F;
        const Picture mapped = studio.draw(step(kThin), camera, first ? "foot-off" : nullptr);
        const Picture traced =
            studio.draw(touching(step(kThin)), camera, first ? "foot-on" : nullptr);
        const f32 lit = level_at(traced, camera, Vec3{0.12F, 0.0F, 0.0F});
        CY_CHECK_LT(level_at(traced, camera, kFoot), 0.7F * lit);
        CY_CHECK_LE(level_at(traced, camera, kFoot), level_at(mapped, camera, kFoot) + 1.0F);
    }
}

CY_TEST_CASE("a sun that casts no shadow has no contact shadow") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Picture without = studio.draw(step(0.08F, false), kStep);
    CY_CHECK(studio.draw(touching(step(0.08F, false)), kStep) == without);
    CY_CHECK_FALSE(studio.frame().effects().shade().contact_active());
}
