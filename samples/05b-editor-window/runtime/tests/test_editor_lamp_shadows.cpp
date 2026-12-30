// SPDX-License-Identifier: MIT
// What a point lamp's shadow maps do to the surfaces of an authored world, and when they are drawn.
// `smoke.editor_spot_shadows`, whose frame and measure they share.
#include "shadow_studio.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace cy;
using namespace cy::sample::shadow_studio;

namespace {

/// Eight blocks in a ring about a lamp.
Scene ring(Lamp lamp) {
    Scene scene(lamp);
    scene.ground();
    for (u32 index = 0; index < 8U; ++index) {
        const f32 turn = static_cast<f32>(index) * math::kPi * 0.25F;
        scene.box(Vec3{2.0F * std::cos(turn), 0.5F, 2.0F * std::sin(turn)}, Vec3{0.4F, 1.0F, 0.4F});
    }
    scene.lantern(Lantern{.at = Vec3{0.0F, 1.5F, 0.0F}, .intensity = 6.0e6F});
    return scene;
}

/// One crate beside a lamp, on its +x side.
Scene crate(Lamp lamp, f32 x, f32 z = 0.0F) {
    Scene scene(lamp);
    scene.ground()
        .box(Vec3{x, 0.4F, z}, Vec3{0.8F, 0.8F, 0.8F})
        .lantern(Lantern{.at = Vec3{0.0F, 1.5F, 0.0F}, .intensity = 6.0e6F});
    return scene;
}

}  // namespace

CY_TEST_CASE("what stands round a lamp throws a shadow away from it, on every side") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Camera camera = look(Vec3{0.0F, 9.0F, 0.0F}, Vec3{});
    const Reached light = reached(studio, ring, camera, "lamp-ring");
    CY_CHECK_GT(light.lit, 20000U);
    for (u32 index = 0; index < 8U; ++index) {
        const auto along = [&](f32 turns, f32 away) {
            const f32 turn = (static_cast<f32>(index) + turns) * math::kPi * 0.25F;
            const Pixel at =
                pixel_of(camera, Vec3{away * std::cos(turn), 0.0F, away * std::sin(turn)});
            return light.at(at.x, at.y);
        };
        CY_CHECK_NEAR(along(0.0F, 2.8F), 0.0F, 0.01F);
        CY_CHECK_NEAR(along(0.5F, 2.8F), 1.0F, 0.01F);
        CY_CHECK_NEAR(along(0.5F, 1.2F), 1.0F, 0.01F);
    }
}

CY_TEST_CASE("a lamp in a bare room lights all of it, along the seams between its faces too") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // Every wall crosses from one face to the next, and the lamp is nearer some than others.
    const auto room = [](Lamp lamp) {
        Scene scene(lamp);
        scene.box(Vec3{0.0F, -0.5F, 0.0F}, Vec3{10.0F, 1.0F, 10.0F})
            .box(Vec3{0.0F, 4.5F, 0.0F}, Vec3{10.0F, 1.0F, 10.0F})
            .box(Vec3{0.0F, 2.0F, -4.5F}, Vec3{10.0F, 4.0F, 1.0F})
            .box(Vec3{-4.5F, 2.0F, 0.0F}, Vec3{1.0F, 4.0F, 10.0F})
            .box(Vec3{4.5F, 2.0F, 0.0F}, Vec3{1.0F, 4.0F, 10.0F})
            .lantern(Lantern{.at = Vec3{0.7F, 1.6F, -0.9F}, .intensity = 8.0e6F});
        return scene;
    };
    constexpr Vec3 kEye{0.0F, 2.0F, 3.5F};
    /// Where two walls meet, each is under the other's filter: this near, metres, it may take some.
    constexpr f32 kCorner = 0.05F;
    // How far from the next wall the place is that a pixel shows.
    const auto from_corner = [&](Vec3 ray) {
        const f32 far_wall = ray.z < 0.0F ? (-4.0F - kEye.z) / ray.z : 1.0e9F;
        const f32 side_wall = 4.0F / std::fabs(ray.x);
        const f32 level = (ray.y > 0.0F ? 4.0F - kEye.y : kEye.y) / std::fabs(ray.y);
        const Vec3 at = kEye + (ray * std::min({far_wall, side_wall, level}));
        f32 away[3] = {4.0F - std::fabs(at.x), std::min(at.y, 4.0F - at.y), at.z + 4.0F};
        std::ranges::sort(away);
        return away[1];
    };
    for (const Vec3 towards :
         {Vec3{0.0F, 2.0F, -4.0F}, Vec3{-4.0F, 0.5F, -2.0F}, Vec3{4.0F, 3.5F, -2.0F}}) {
        const Camera camera = look(kEye, towards);
        const Reached light = reached(studio, room, camera, "lamp-room");
        u32 dark = 0;
        f32 corner = 1.0F;
        for (u32 at = 0; at < light.part.size(); ++at) {
            if (from_corner(ray_through(camera, at % kWidth, at / kWidth)) < kCorner) {
                corner = std::min(corner, light.part[at]);
            } else {
                dark += light.part[at] < 0.95F ? 1U : 0U;
            }
        }
        std::printf("bare room: %u lit, %u dark, least %.3f in a corner\n", light.lit, dark,
                    static_cast<double>(corner));
        CY_CHECK_GT(light.lit, 100000U);
        CY_CHECK_EQ(dark, 0U);
        CY_CHECK_GT(corner, 0.5F);
    }
}

CY_TEST_CASE("a wall five centimetres thick holds a lamp's light, down to its foot") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const auto wall = [](Lamp lamp) {
        Scene scene(lamp);
        scene.ground()
            .box(Vec3{0.0F, 2.0F, 0.0F}, Vec3{30.0F, 4.0F, 0.05F})
            .lantern(Lantern{.at = Vec3{0.3F, 1.0F, -1.5F}, .intensity = 6.0e6F});
        return scene;
    };
    const Camera camera = look(Vec3{0.0F, 2.5F, 4.0F}, Vec3{0.0F, 0.0F, 0.8F});
    const Reached light = reached(studio, wall, camera, "lamp-wall");
    u32 lit = 0;
    u32 through = 0;
    for (u32 y = 0; y < kHeight; ++y) {
        for (u32 x = 0; x < kWidth; ++x) {
            const Vec3 at =
                on_ground(camera, static_cast<f32>(x) + 0.5F, static_cast<f32>(y) + 0.5F);
            if (at.z > 0.03F && light.whole[(static_cast<usize>(y) * kWidth) + x] > kEnoughLight) {
                ++lit;
                through += light.at(x, y) > 0.02F ? 1U : 0U;
            }
        }
    }
    std::printf("behind the wall: %u pixels, %u with light\n", lit, through);
    CY_CHECK_GT(lit, 20000U);
    CY_CHECK_EQ(through, 0U);
}

CY_TEST_CASE("a lamp's maps are kept, and what moves has only its own drawn again") {
    Studio studio;
    Studio afresh;
    if (!studio.usable()) {
        return;
    }
    const Camera camera = look(Vec3{0.0F, 4.0F, 6.0F}, Vec3{});
    const auto drawn = [&](const Scene& scene, const Camera& from) {
        (void)studio.draw(scene, from);
        return studio.frame().lamp_shadows().tiles_drawn();
    };
    CY_CHECK_EQ(drawn(crate(Lamp::Casting, 2.0F), camera), 6U);
    CY_CHECK_EQ(drawn(crate(Lamp::Casting, 2.0F), camera), 0U);
    CY_CHECK_EQ(drawn(crate(Lamp::Casting, 2.0F), look(Vec3{1.0F, 3.0F, 6.0F}, Vec3{})), 0U);
    // From one side of the lamp to the other: +x, -x, and down, which sees its foot on both.
    const u32 across = drawn(crate(Lamp::Casting, -2.0F), camera);
    std::printf("a crate that crosses has %u of 6 tiles drawn\n", across);
    CY_CHECK_GE(across, 2U);
    CY_CHECK_LE(across, 3U);
    // The kept maps give the picture that new ones do.
    CY_CHECK(studio.draw(crate(Lamp::Casting, -2.0F), camera) ==
             afresh.draw(crate(Lamp::Casting, -2.0F), camera));
    CY_CHECK(studio.draw(crate(Lamp::Casting, 2.0F, 1.0F), camera) ==
             afresh.draw(crate(Lamp::Casting, 2.0F, 1.0F), camera));
}

CY_TEST_CASE("a point light with no size shines as it did, and has no map and no pass") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Camera camera = look(Vec3{0.0F, 4.0F, 6.0F}, Vec3{});
    const auto old_world = [](Lamp lamp) {
        Scene scene(lamp);
        scene.ground()
            .box(Vec3{2.0F, 0.4F, 0.0F}, Vec3{0.8F, 0.8F, 0.8F})
            .lantern(Lantern{.at = Vec3{0.0F, 1.5F, 0.0F}, .size = 0.0F, .intensity = 6.0e6F});
        return scene;
    };
    const Picture before = studio.draw(old_world(Lamp::Casting), camera);
    CY_CHECK_FALSE(studio.frame().lamp_shadows().active());
    CY_CHECK_EQ(studio.frame().lamp_shadows().bytes(), 0U);
    CY_CHECK_EQ(studio.frame().lamp_shadows().tiles_drawn(), 0U);
    CY_CHECK(studio.draw(old_world(Lamp::Through), camera) == before);
    // And again after a world that had one.
    CY_CHECK(studio.draw(crate(Lamp::Casting, 2.0F), camera) != before);
    CY_CHECK(studio.draw(old_world(Lamp::Casting), camera) == before);
}

CY_TEST_CASE("a spot's shadow is the same beside a lamp's, and is kept with it") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Camera camera = look(Vec3{0.0F, 3.0F, 7.0F}, Vec3{0.0F, 0.0F, 0.0F});
    // The lamp is far enough away to light nothing that is seen.
    const auto scene = [](f32 size) {
        Scene built(Lamp::Casting);
        built.ground()
            .box(Vec3{-1.0F, 2.0F, 0.0F}, Vec3{2.0F, 0.1F, 4.0F})
            .spot(Spot{})
            .lantern(Lantern{.at = Vec3{0.0F, 2.0F, 28.0F}, .size = size, .range = 5.0F});
        return built;
    };
    const Picture alone = studio.draw(scene(0.0F), camera, "spot-alone");
    CY_CHECK(studio.draw(scene(0.1F), camera, "spot-beside") == alone);
    CY_CHECK_GE(studio.frame().lamp_shadows().tiles_drawn(), 1U);
    CY_CHECK(studio.draw(scene(0.1F), camera) == alone);
    CY_CHECK_EQ(studio.frame().lamp_shadows().tiles_drawn(), 0U);
}

CY_TEST_CASE("a lamp's smaller map gives very nearly the shadow of its larger one") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Camera camera = look(Vec3{0.0F, 6.0F, 3.0F}, Vec3{});
    // Eight more lamps under the ground, whose light reaches nothing: dimmer than this one or
    // brighter, and with the larger maps then.
    const auto beside = [&](f32 bright, u32& cell, const char* name) {
        Scene scene(Lamp::Casting);
        scene.ground()
            .box(Vec3{0.0F, 0.5F, 0.0F}, Vec3{1.0F, 1.0F, 1.0F})
            .box(Vec3{0.0F, 1.5F, 1.2F}, Vec3{3.0F, 0.05F, 0.05F})
            .lantern(Lantern{.at = Vec3{1.6F, 2.5F, 0.6F}, .intensity = 1.5e7F, .range = 9.0F});
        for (u32 index = 0; index < 8U; ++index) {
            scene.lantern(Lantern{.name = "Below " + std::to_string(index),
                                  .at = Vec3{static_cast<f32>(index) - 3.5F, -5.0F, 0.0F},
                                  .intensity = 1.5e7F * bright,
                                  .range = 3.0F});
        }
        Picture picture = studio.draw(scene, camera, name);
        // The frame lists its lights as the world does.
        for (const rendering::pipeline::LampShadow& lamp : studio.frame().lamp_shadows().lamps()) {
            cell = lamp.light == 0U ? lamp.cell : cell;
        }
        return picture;
    };
    u32 large = 99;
    u32 small = 0;
    const Picture fine = beside(0.01F, large, "map-512");
    const Picture coarse = beside(1000.0F, small, "map-256");
    CY_CHECK_LT(large, 8U);
    CY_CHECK_GE(small, 8U);
    f64 sum = 0.0;
    u32 seen = 0;
    for (usize at = 0; at < fine.size(); ++at) {
        const i32 off =
            std::abs(static_cast<i32>(fine[at] & 0xFFU) - static_cast<i32>(coarse[at] & 0xFFU));
        sum += off;
        seen += off > 16 ? 1U : 0U;
    }
    const f64 mean = sum / static_cast<f64>(fine.size());
    std::printf(
        "a map of 256 for one of 512: %.3f levels off on average, %u pixels by more than 16\n",
        mean, seen);
    CY_CHECK_GT(sum, 0.0);
    CY_CHECK_LT(mean, 0.5);
    CY_CHECK_LT(seen, 200U);
}

CY_TEST_CASE("thirty-two lamps have maps, and one more is named and lights without a shadow") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Camera camera = look(Vec3{0.0F, 30.0F, 0.5F}, Vec3{});
    Scene scene(Lamp::Casting);
    scene.ground();
    for (u32 index = 0; index < 33U; ++index) {
        const u32 row = index / 8U;
        const Vec3 at{(static_cast<f32>(index % 8U) - 3.5F) * 2.0F, 1.5F,
                      (static_cast<f32>(row) - 2.0F) * 2.0F};
        // The fifth is the dimmest.
        scene.lantern(Lantern{.name = "Lantern " + std::to_string(index),
                              .at = at,
                              .intensity = index == 5U ? 1.0e4F : 1.0e6F,
                              .range = 6.0F});
    }
    (void)studio.draw(scene, camera, "lamp-many");
    CY_CHECK_EQ(studio.frame().lamp_shadows().lamps().size(), 32U);
    const auto unshadowed = studio.frame().unshadowed_spots();
    CY_REQUIRE_EQ(unshadowed.size(), 1U);
    CY_CHECK_EQ(unshadowed[0].object, std::string("Lantern 5"));
    CY_CHECK(unshadowed[0].lamp);
}
