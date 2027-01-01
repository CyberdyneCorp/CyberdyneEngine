// SPDX-License-Identifier: MIT
// The edge of a shadow of a light that has a size, against what rays to every part of that light
// say. `smoke.editor_spot_shadows`, whose frame and measure these share.
#include "shadow_studio.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace cy;
using namespace cy::sample::shadow_studio;

namespace {

struct Box {
    Vec3 middle;
    Vec3 size;
};
/// One that stands on the ground, and one that hangs over it.
constexpr Box kBoxes[] = {{Vec3{-1.3F, 0.4F, 0.0F}, Vec3{0.6F, 0.8F, 0.6F}},
                          {Vec3{1.0F, 1.6F, 0.0F}, Vec3{0.9F, 0.1F, 1.4F}}};

/// The part of `towards` along one axis that is inside a box, narrowed.
void clip_axis(f32 from, f32 towards, f32 middle, f32 size, f32& enter, f32& leave) {
    if (std::fabs(towards) < 1e-9F) {
        leave = std::fabs(from - middle) <= size * 0.5F ? leave : -1.0F;
        return;
    }
    const f32 a = (middle - (size * 0.5F) - from) / towards;
    const f32 b = (middle + (size * 0.5F) - from) / towards;
    enter = std::max(enter, std::min(a, b));
    leave = std::min(leave, std::max(a, b));
}

bool blocked(Vec3 from, Vec3 towards, f32 reach) {
    return std::ranges::any_of(kBoxes, [&](const Box& box) {
        f32 enter = 1e-3F;
        f32 leave = reach;
        clip_axis(from.x, towards.x, box.middle.x, box.size.x, enter, leave);
        clip_axis(from.y, towards.y, box.middle.y, box.size.y, enter, leave);
        clip_axis(from.z, towards.z, box.middle.z, box.size.z, enter, leave);
        return enter < leave;
    });
}

/// How much of a round light a place of the ground sees: `towards` its middle, whose length is how
/// far it is, and `radius` its own.
f32 traced(Vec3 from, Vec3 towards, f32 radius) {
    constexpr u32 kRays = 256;
    const Vec3 axis = normalize(towards);
    const Vec3 across = normalize(cross(axis, Vec3{0.3F, 0.1F, 0.9F}));
    const Vec3 up = cross(across, axis);
    const auto opens = [&](u32 ray) {
        const f32 out =
            radius * std::sqrt((static_cast<f32>(ray) + 0.5F) / static_cast<f32>(kRays));
        const f32 turn = static_cast<f32>(ray) * 2.39996F;
        const Vec3 to = towards + (across * (out * std::cos(turn))) + (up * (out * std::sin(turn)));
        return blocked(from, to, 1.0F) ? 0U : 1U;
    };
    // Most places see all of the light or none of it, and an eighth of the rays say so.
    constexpr u32 kEvery = 8;
    u32 open = 0;
    for (u32 ray = kEvery - 1U; ray < kRays; ray += kEvery) {
        open += opens(ray);
    }
    if (open == 0 || open == kRays / kEvery) {
        return open == 0 ? 0.0F : 1.0F;
    }
    open = 0;
    for (u32 ray = 0; ray < kRays; ++ray) {
        open += opens(ray);
    }
    return static_cast<f32>(open) / static_cast<f32>(kRays);
}

enum class Kind : u8 { Sun, Spot, Lantern };
constexpr Vec3 kSunTowards{0.35F, -1.0F, 0.25F};
constexpr Vec3 kLampAt{0.0F, 4.0F, -1.0F};

Scene edges(Kind kind, f32 size, Lamp lamp, f32 bright = 1.0F) {
    Scene scene(lamp);
    scene.ground();
    for (const Box& box : kBoxes) {
        scene.box(box.middle, box.size);
    }
    if (kind == Kind::Sun) {
        scene.sun(Sun{.towards = kSunTowards, .size = size, .intensity = 1.0e5F * bright});
    } else if (kind == Kind::Spot) {
        scene.spot(Spot{.at = kLampAt,
                        .towards = Vec3{0.0F, -1.0F, 0.1F},
                        .outer = 0.8F,
                        .intensity = 1.6e7F * bright,
                        .size = size});
    } else {
        scene.lantern(Lantern{.at = kLampAt, .size = size, .intensity = 2.0e7F * bright});
    }
    return scene;
}

/// How much of the light reaches each pixel. A picture is not in proportion to its light, so each
/// pixel is held against itself under a part of that light with nothing in its way.
Reached measured(Studio& studio, Kind kind, f32 size, const Camera& camera,
                 const char* name = nullptr) {
    constexpr u32 kSteps = 5;
    Picture under[kSteps + 1U];
    for (u32 step = 0; step <= kSteps; ++step) {
        const f32 part = static_cast<f32>(step) / static_cast<f32>(kSteps);
        under[step] = studio.draw(edges(kind, size, Lamp::Through, part * part), camera);
    }
    const Picture casting = studio.draw(edges(kind, size, Lamp::Casting), camera, name);
    Reached result;
    for (usize at = 0; at < casting.size(); ++at) {
        const f32 seen = luma(casting[at]);
        f32 root = 0.0F;
        for (u32 step = 0; step < kSteps; ++step) {
            const f32 low = luma(under[step][at]);
            const f32 high = luma(under[step + 1U][at]);
            if (seen > low && high > low) {
                root = (static_cast<f32>(step) + std::min((seen - low) / (high - low), 1.0F)) /
                       static_cast<f32>(kSteps);
            }
        }
        result.part.push_back(root * root);
        result.whole.push_back(luma(under[kSteps][at]) - luma(under[0][at]));
    }
    return result;
}

struct Miss {
    u32 pixels = 0;
    f32 mean = 0.0F;
    f32 most = 0.0F;
};

/// How far the picture is from the rays, over the ground the light half reaches.
Miss against_rays(const Reached& light, const Camera& camera, Kind kind, f32 size) {
    Miss error;
    for (u32 y = 0; y < kHeight; ++y) {
        for (u32 x = 0; x < kWidth; ++x) {
            const Vec3 at =
                on_ground(camera, static_cast<f32>(x) + 0.5F, static_cast<f32>(y) + 0.5F);
            const Vec3 eye{static_cast<f32>(camera.position[0]),
                           static_cast<f32>(camera.position[1]),
                           static_cast<f32>(camera.position[2])};
            if (light.whole[(static_cast<usize>(y) * kWidth) + x] < 40.0F ||
                blocked(at, eye - at, 1.0F)) {
                continue;
            }
            const bool sun = kind == Kind::Sun;
            const Vec3 towards = sun ? normalize(kSunTowards) * -50.0F : kLampAt - at;
            const f32 radius = sun ? 50.0F * std::tan(size * math::kPi / 360.0F) : size * 0.5F;
            const f32 want = traced(at, towards, radius);
            if (want > 0.02F && want < 0.98F) {
                const f32 off = std::fabs(light.at(x, y) - want);
                ++error.pixels;
                error.mean += off;
                error.most = std::max(error.most, off);
            }
        }
    }
    error.mean /= static_cast<f32>(std::max(error.pixels, 1U));
    return error;
}

/// What the four pixels about a place of the picture say of it.
f32 between_pixels(const Reached& light, Vec2 place) {
    const f32 x = place.x - 0.5F;
    const f32 y = place.y - 0.5F;
    const auto left = static_cast<u32>(x);
    const auto top = static_cast<u32>(y);
    const f32 right = x - static_cast<f32>(left);
    const f32 low = y - static_cast<f32>(top);
    const f32 above = (light.at(left, top) * (1.0F - right)) + (light.at(left + 1U, top) * right);
    const f32 below =
        (light.at(left, top + 1U) * (1.0F - right)) + (light.at(left + 1U, top + 1U) * right);
    return (above * (1.0F - low)) + (below * low);
}

const Camera kAbove = look(Vec3{0.3F, 5.0F, 2.5F}, Vec3{0.3F, 0.0F, 0.2F});

}  // namespace

CY_TEST_CASE("a shadow's edge is as soft as a light of its size makes it") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    struct Case {
        Kind kind;
        f32 size;
        const char* name;
    };
    for (const Case& light :
         {Case{Kind::Sun, 6.0F, "soft-sun"}, Case{Kind::Spot, 0.3F, "soft-spot"},
          Case{Kind::Lantern, 0.3F, "soft-lantern"}}) {
        const Miss soft = against_rays(measured(studio, light.kind, light.size, kAbove, light.name),
                                       kAbove, light.kind, light.size);
        std::printf("%s: %u pixels in the edges, %.3f off, %.3f at most\n", light.name, soft.pixels,
                    static_cast<double>(soft.mean), static_cast<double>(soft.most));
        CY_CHECK_GT(soft.pixels, 1500U);
        // A lamp's map is held two texels off a surface, and its edges with it.
        CY_CHECK_LT(soft.mean, light.kind == Kind::Sun ? 0.03F : 0.075F);
        if (light.kind == Kind::Lantern) {
            continue;  // one without a size has no shadow
        }
        const Miss sharp = against_rays(measured(studio, light.kind, 0.0F, kAbove), kAbove,
                                        light.kind, light.size);
        std::printf("%s without its size: %.3f off\n", light.name, static_cast<double>(sharp.mean));
        CY_CHECK_GT(sharp.mean, soft.mean * 2.0F);
    }
}

CY_TEST_CASE("a soft edge stands still while the camera moves") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const auto at_places = [&](Vec3 step) {
        const Camera camera = look(Vec3{0.3F, 5.0F, 2.5F} + step, Vec3{0.3F, 0.0F, 0.2F} + step);
        const Reached light = measured(studio, Kind::Sun, 6.0F, camera);
        std::vector<f32> seen;
        for (u32 index = 0; index < 400U; ++index) {
            const u32 row = index / 20U;
            const Vec3 place{0.6F + (0.06F * static_cast<f32>(index % 20U)), 0.0F,
                             0.6F + (0.04F * static_cast<f32>(row))};
            seen.push_back(between_pixels(light, place_of(camera, place)));
        }
        return seen;
    };
    const std::vector<f32> first = at_places(Vec3{});
    CY_CHECK_LT(*std::ranges::min_element(first), 0.05F);
    CY_CHECK_GT(*std::ranges::max_element(first), 0.95F);
    f32 most = 0.0F;
    for (const f32 step : {0.013F, 0.21F, 1.07F}) {
        const std::vector<f32> later = at_places(Vec3{step, 0.0F, step * 0.5F});
        for (usize index = 0; index < first.size(); ++index) {
            most = std::max(most, std::fabs(first[index] - later[index]));
        }
    }
    std::printf("a soft edge moves by %.3f of the light at most\n", static_cast<double>(most));
    CY_CHECK_LT(most, 0.04F);
}

CY_TEST_CASE("temporal smoothing leaves a soft edge as it is while the camera passes") {
    Studio smoothed(CY_TEST_PROJECT, true);
    Studio plain;
    if (!plain.usable()) {
        return;
    }
    const auto from = [](f32 aside) {
        return look(Vec3{0.3F + aside, 5.0F, 2.5F}, Vec3{0.3F + aside, 0.0F, 0.2F});
    };
    const Scene scene = edges(Kind::Sun, 6.0F, Lamp::Casting);
    constexpr u32 kFrames = 24;
    Picture passing;
    for (u32 frame = 0; frame <= kFrames; ++frame) {
        passing = smoothed.draw(scene, from(0.02F * (static_cast<f32>(frame) - kFrames)));
    }
    const Picture still = plain.draw(scene, from(0.0F));
    i32 most = 0;
    i32 darkest = 255;
    i32 lightest = 0;
    for (u32 index = 0; index < 400U; ++index) {
        const u32 row = index / 20U;
        const Vec3 place{0.6F + (0.06F * static_cast<f32>(index % 20U)), 0.0F,
                         0.6F + (0.04F * static_cast<f32>(row))};
        const Pixel pixel = pixel_of(from(0.0F), place);
        const usize at = (static_cast<usize>(pixel.y) * kWidth) + pixel.x;
        const i32 level = static_cast<i32>(still[at] & 0xFFU);
        most = std::max(most, std::abs(static_cast<i32>(passing[at] & 0xFFU) - level));
        darkest = std::min(darkest, level);
        lightest = std::max(lightest, level);
    }
    std::printf("smoothed while passing: a soft edge is %d levels off, of %d\n", most,
                lightest - darkest);
    CY_CHECK_GT(lightest - darkest, 40);
    CY_CHECK_LE(most, 6);
}

CY_TEST_CASE("a soft edge is as wide in one map of the sun as in the next, with no line between") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // A beam eighty metres long and three up, from under the camera into the distance.
    constexpr Vec3 kDown{0.6F, -1.0F, 0.0F};
    const auto beam = [&](Lamp lamp) {
        Scene scene(lamp);
        scene.box(Vec3{0.0F, -0.5F, -30.0F}, Vec3{30.0F, 1.0F, 100.0F})
            .box(Vec3{-1.0F, 3.0F, -35.0F}, Vec3{1.4F, 0.1F, 80.0F})
            .sun(Sun{.towards = kDown, .size = 3.0F, .intensity = 6.0e4F});
        return scene;
    };
    const Camera camera = look(Vec3{1.5F, 1.6F, 5.0F}, Vec3{1.5F, 0.6F, -2.0F});
    const Reached light = reached(studio, beam, camera, "soft-cascades");
    CY_REQUIRE(studio.frame().sun_shadow_bytes() > 0U);
    // Along lines on the ground that run with the edge, from its dark side to its light one.
    f32 most = 0.0F;
    f32 between = 0.0F;
    for (u32 line = 0; line < 7U; ++line) {
        const f32 x = 1.35F + (0.05F * static_cast<f32>(line));
        f32 before = -1.0F;
        for (u32 step = 0; step < 56U; ++step) {
            const f32 part = between_pixels(
                light, place_of(camera, Vec3{x, 0.0F, 1.0F - (0.25F * static_cast<f32>(step))}));
            most = before < 0.0F ? most : std::max(most, std::fabs(part - before));
            between += part > 0.1F && part < 0.9F ? 1.0F : 0.0F;
            before = part;
        }
    }
    std::printf("along a soft edge the light changes by %.3f in 25 cm at most, in %.0f places\n",
                static_cast<double>(most), static_cast<double>(between));
    CY_CHECK_GT(between, 150.0F);
    CY_CHECK_LT(most, 0.06F);
}

CY_TEST_CASE("a sun and a spot without a size are drawn as they were, and pay for nothing") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Picture sun = studio.draw(edges(Kind::Sun, 0.0F, Lamp::Casting), kAbove);
    const u64 bytes = studio.frame().sun_shadow_bytes();
    const Picture spot = studio.draw(edges(Kind::Spot, 0.0F, Lamp::Casting), kAbove);
    CY_CHECK_FALSE(studio.frame().lamp_shadows().active());
    CY_CHECK(studio.draw(edges(Kind::Sun, 6.0F, Lamp::Casting), kAbove) != sun);
    CY_CHECK_GT(studio.frame().sun_shadow_bytes(), bytes);
    CY_CHECK(studio.draw(edges(Kind::Spot, 0.3F, Lamp::Casting), kAbove) != spot);
    CY_CHECK(studio.draw(edges(Kind::Sun, 0.0F, Lamp::Casting), kAbove) == sun);
    CY_CHECK(studio.draw(edges(Kind::Spot, 0.0F, Lamp::Casting), kAbove) == spot);
}
