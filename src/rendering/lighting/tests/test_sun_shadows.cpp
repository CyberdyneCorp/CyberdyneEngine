// SPDX-License-Identifier: MIT
// The sun's maps over a world of known size: how fine they are, what they hold, and that they keep
// still. `unit.render_lighting`. The device half is `smoke.editor_sun_shadows`.
#include <cy/core/math/scalar.h>
#include <cy/rendering/lighting/cascades.h>
#include <cy/test/test.h>

#include <cmath>

namespace {

using cy::Aabb;
using cy::f32;
using cy::Mat4;
using cy::u32;
using cy::Vec3;
using cy::Vec4;
using cy::rendering::CascadeCamera;
using cy::rendering::fit_sun_shadows;
using cy::rendering::select_sun_cascade;
using cy::rendering::sun_cascade_clip;
using cy::rendering::SunCascadeSettings;
using cy::rendering::SunShadowFit;
using cy::rendering::SunShadowScene;

const Vec3 kLight = cy::normalize(Vec3{-0.45F, -0.8F, 0.3F});

/// A square of ground `side` metres long about the origin, with things on it as high as `top`, seen
/// as far as `far`.
SunShadowScene ground(f32 side, f32 far, f32 top = 12.0F) {
    SunShadowScene scene;
    scene.bounds =
        Aabb{Vec3{-side * 0.5F, -2.0F, -side * 0.5F}, Vec3{side * 0.5F, top, side * 0.5F}};
    scene.body = scene.bounds;
    scene.farthest_seen = far;
    return scene;
}

CascadeCamera camera_at(Vec3 at, f32 yaw, f32 pitch) {
    CascadeCamera camera;
    camera.position = at;
    camera.forward =
        Vec3{std::sin(yaw) * std::cos(pitch), -std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    camera.right = cy::normalize(cy::cross(camera.forward, Vec3{0.0F, 1.0F, 0.0F}));
    camera.up = cy::cross(camera.right, camera.forward);
    return camera;
}

/// How wide a texel is where a receiver `distance` metres from the eye is looked up.
f32 texel_at(const SunShadowFit& fit, f32 distance) {
    const auto lookup = select_sun_cascade(SunCascadeSettings{}, fit, distance);
    return lookup.index < fit.cascade_count ? fit.cascades[lookup.index].texel_world_size
                                            : fit.texel_world_size;
}

/// Where a place falls in a cascade's map, texels.
Vec3 in_map(const SunShadowFit& fit, u32 cascade, Vec3 world) {
    const Mat4 clip = sun_cascade_clip(fit.cascades[cascade], fit.world_to_clip);
    const Vec4 at = clip * Vec4{world.x, world.y, world.z, 1.0F};
    const auto side = static_cast<f32>(SunCascadeSettings{}.resolution);
    return Vec3{((at.x * 0.5F) + 0.5F) * side, ((at.y * 0.5F) + 0.5F) * side, at.z};
}

}  // namespace

CY_TEST_CASE("a shadow near the camera is as fine in a large world as in a small one") {
    const CascadeCamera camera = camera_at(Vec3{0.0F, 1.7F, 0.0F}, 0.4F, 0.1F);
    const SunShadowFit small = fit_sun_shadows({}, camera, kLight, ground(96.0F, 70.0F));
    const SunShadowFit large = fit_sun_shadows({}, camera, kLight, ground(2000.0F, 1400.0F));
    for (const f32 distance : {2.0F, 7.0F, 12.0F, 25.0F}) {
        CY_CHECK_EQ(texel_at(small, distance), texel_at(large, distance));
        // Two of the picture's rows at 1080, at most, at the camera's 60 degrees.
        CY_CHECK_LT(texel_at(large, distance), cy::math::max(distance, 6.0F) * 0.0024F);
    }
    // One map over that world has texels of about a metre and a half.
    CY_CHECK_GT(large.texel_world_size, 1.2F);
}

CY_TEST_CASE("no place gets a coarser shadow than the world's one map gives it") {
    for (const f32 side : {2.0F, 9.0F, 30.0F, 96.0F, 288.0F, 5000.0F}) {
        const SunShadowFit fit = fit_sun_shadows({}, camera_at(Vec3{0.0F, 3.0F, 0.0F}, 0.0F, 0.3F),
                                                 kLight, ground(side, side));
        // What one map had, before there were cascades: 0.85 of the world's largest side.
        const f32 largest = cy::math::max(side, 14.0F);
        CY_CHECK_LE(fit.texel_world_size, 2.0F * 0.85F * largest / 2048.0F);
        for (u32 index = 0; index < fit.cascade_count; ++index) {
            CY_CHECK_LT(fit.cascades[index].texel_world_size, fit.texel_world_size);
        }
        // A small world is one map, and pays for no other.
        CY_CHECK((side > 9.0F || fit.cascade_count == 0U));
    }
}

CY_TEST_CASE("a cascade holds all that the camera sees within its reach") {
    // At the last of them the picture's corner is one across for one ahead, a whole step of the
    // ball's size: it has nothing to spare there but its margin.
    const f32 whole_step = 2.0F * std::atan(1.0F / std::sqrt(1.0F + (16.0F * 16.0F / 81.0F)));
    for (const f32 fov : {0.5F, 0.9F, 1.4F, whole_step}) {
        // Along the light, seen from above, so that the picture is as wide in the maps as it can
        // be.
        CascadeCamera camera =
            camera_at(Vec3{12.0F, 6.0F, -30.0F}, std::atan2(-0.45F, -0.3F), 0.5F);
        camera.fov_y_radians = fov;
        const SunShadowFit fit = fit_sun_shadows({}, camera, kLight, ground(1200.0F, 900.0F));
        CY_REQUIRE_EQ(fit.cascade_count, 4U);
        CY_CHECK_NEAR(camera.aspect, 16.0F / 9.0F, 1e-4F);
        const f32 corner = std::tan(fov * 0.5F) * std::sqrt(1.0F + (camera.aspect * camera.aspect));
        for (u32 index = 0; index < fit.cascade_count; ++index) {
            // The picture's corner, however the camera is rolled.
            for (u32 step = 0; step < 48; ++step) {
                const f32 roll = static_cast<f32>(step) * cy::math::kPi / 24.0F;
                const Vec3 ray =
                    cy::normalize(camera.forward + camera.right * (corner * std::cos(roll)) +
                                  camera.up * (corner * std::sin(roll)));
                for (const f32 share : {0.0F, 0.5F, 1.0F}) {
                    const Vec3 at = in_map(
                        fit, index, camera.position + ray * (fit.cascades[index].reach * share));
                    // Two texels for the filter, either side.
                    CY_CHECK_GT(cy::math::min(at.x, at.y), 2.0F);
                    CY_CHECK_LT(cy::math::max(at.x, at.y), 1534.0F);
                }
            }
        }
    }
}

CY_TEST_CASE("a cascade's texels stay where they are while the camera moves and turns") {
    const SunShadowScene scene = ground(288.0F, 60.0F);
    const Vec3 post{4.31F, 1.2F, -7.77F};
    const SunShadowFit first =
        fit_sun_shadows({}, camera_at(Vec3{3.0F, 14.0F, 9.0F}, 0.0F, 0.95F), kLight, scene);
    CY_REQUIRE((first.cascade_count >= 2U));
    for (u32 step = 1; step <= 40; ++step) {
        // A slow pan and a turn: a few millimetres and a tenth of a degree a frame.
        const f32 t = static_cast<f32>(step);
        const SunShadowFit fit = fit_sun_shadows(
            {},
            camera_at(Vec3{3.0F + (0.0071F * t), 14.0F, 9.0F - (0.0053F * t)}, 0.0017F * t, 0.95F),
            kLight, scene);
        CY_REQUIRE_EQ(fit.cascade_count, first.cascade_count);
        for (u32 index = 0; index < fit.cascade_count; ++index) {
            CY_CHECK_EQ(fit.cascades[index].texel_world_size,
                        first.cascades[index].texel_world_size);
            // By whole texels, or a shadow's edge would crawl.
            const f32 moved = in_map(fit, index, post).x - in_map(first, index, post).x;
            const f32 risen = in_map(fit, index, post).y - in_map(first, index, post).y;
            CY_CHECK_NEAR(moved, std::round(moved), 0.02F);
            CY_CHECK_NEAR(risen, std::round(risen), 0.02F);
        }
    }
}

CY_TEST_CASE("something that moves at a world's edge does not resize its map") {
    SunShadowScene scene = ground(96.0F, 60.0F);
    const CascadeCamera camera = camera_at(Vec3{0.0F, 14.0F, 9.0F}, 0.0F, 0.95F);
    const SunShadowFit first = fit_sun_shadows({}, camera, kLight, scene);
    for (u32 step = 1; step <= 10; ++step) {
        scene.bounds.max.x += 0.04F;
        const SunShadowFit fit = fit_sun_shadows({}, camera, kLight, scene);
        CY_CHECK_EQ(fit.texel_world_size, first.texel_world_size);
        const Vec4 before = first.world_to_clip * Vec4{5.0F, 1.0F, 5.0F, 1.0F};
        const Vec4 after = fit.world_to_clip * Vec4{5.0F, 1.0F, 5.0F, 1.0F};
        const f32 moved = (after.x - before.x) * 1024.0F;
        CY_CHECK_NEAR(moved, std::round(moved), 0.02F);
    }
}

CY_TEST_CASE("a camera that rises loses no detail at once, near or far") {
    // What a receiver at some share of the picture's depth is drawn with, rung by rung.
    f32 previous = 0.0F;
    SunShadowFit before;
    f32 height = 10.0F;
    // To sixty metres, a hundredth at a time.
    for (u32 step = 0; step < 181; ++step, height *= 1.01F) {
        const CascadeCamera camera = camera_at(Vec3{0.0F, height, 0.0F}, 0.0F, 0.96F);
        // Far enough that four rungs do not reach the far end.
        const SunShadowScene scene = ground(3000.0F, height * 40.0F, 0.0F);
        const SunShadowFit fit = fit_sun_shadows({}, camera, kLight, scene);
        CY_REQUIRE_EQ(fit.cascade_count, 4U);
        // The nearest thing in the picture is in the first map, and more than half a map is used.
        CY_CHECK_LT(height, fit.cascades[0].reach);
        CY_CHECK_GE(height * 2.0F, fit.cascades[0].reach);
        const f32 last = fit.cascades[3].reach;
        if (previous > 0.0F && last > previous) {
            // The rung just gained at the far end is not used yet: what was there is as it was.
            CY_CHECK_LT(fit.last_strength, 0.05F);
            CY_CHECK_EQ(select_sun_cascade({}, fit, last * 0.6F).index, 3U);
            CY_CHECK_GT(select_sun_cascade({}, fit, last * 0.6F).blend, 0.95F);
            // And the one let go of had nothing in it.
            CY_CHECK_LE(before.cascades[0].reach, height);
        }
        previous = last;
        before = fit;
    }
    CY_CHECK_EQ(before.last_strength, 1.0F);
}

CY_TEST_CASE("what comes into the picture changes no shadow in it") {
    for (const f32 height : {1.7F, 20.0F, 47.0F, 140.0F}) {
        const Vec3 eye{5.0F, height, -9.0F};
        const f32 far = height * 1.5F;
        const SunShadowFit before =
            fit_sun_shadows({}, camera_at(eye, 0.3F, 0.9F), kLight, ground(1000.0F, far));
        CY_REQUIRE((before.cascade_count > 0U));
        // Something farther off than all there was, and the camera turned to it.
        for (const f32 farther : {far * 1.1F, far * 3.0F, far * 40.0F}) {
            const SunShadowFit after =
                fit_sun_shadows({}, camera_at(eye, 1.1F, 0.4F), kLight, ground(1000.0F, farther));
            CY_CHECK_EQ(after.cascades[0].reach, before.cascades[0].reach);
            for (u32 step = 0; step <= 50; ++step) {
                const f32 distance = far * static_cast<f32>(step) / 50.0F;
                const auto was = select_sun_cascade({}, before, distance);
                const auto is = select_sun_cascade({}, after, distance);
                CY_CHECK_EQ(is.index, was.index);
                CY_CHECK_EQ(is.blend, was.blend);
                CY_CHECK_EQ(texel_at(after, distance), texel_at(before, distance));
            }
        }
    }
}

CY_TEST_CASE("an empty picture asks for the world's map alone") {
    const CascadeCamera camera = camera_at(Vec3{0.0F, 2.0F, 0.0F}, 0.0F, -1.2F);
    CY_CHECK_EQ(fit_sun_shadows({}, camera, kLight, ground(1000.0F, 0.0F)).cascade_count, 0U);
    CY_CHECK_GT(fit_sun_shadows({}, camera, kLight, ground(1000.0F, 5.0F)).cascade_count, 0U);
}

CY_TEST_CASE("what stands far outside the picture still casts into it") {
    const SunShadowScene scene = ground(400.0F, 250.0F);
    const CascadeCamera camera = camera_at(Vec3{0.0F, 1.7F, 0.0F}, 0.0F, 0.0F);
    const SunShadowFit fit = fit_sun_shadows({}, camera, kLight, scene);
    CY_REQUIRE((fit.cascade_count >= 1U));
    // On the way from a place at the camera's feet to the sun, as high as the world goes.
    const Vec3 lit{0.0F, 0.0F, -3.0F};
    for (const f32 up : {1.0F, 5.0F, 14.0F}) {
        const Vec3 caster = lit - fit.direction * up;
        const Vec3 at = in_map(fit, 0, caster);
        CY_CHECK_NEAR(at.x, in_map(fit, 0, lit).x, 0.05F);
        CY_CHECK_NEAR(at.y, in_map(fit, 0, lit).y, 0.05F);
        CY_CHECK_GT(at.z, in_map(fit, 0, lit).z);
        CY_CHECK_LT(at.z, 1.0F);
        CY_CHECK_GT(at.z, 0.0F);
    }
}

CY_TEST_CASE("the maps agree on a place, from the world and from the camera") {
    const CascadeCamera camera = camera_at(Vec3{812.0F, 30.0F, -455.0F}, 0.7F, 0.9F);
    const SunShadowFit fit = fit_sun_shadows({}, camera, kLight, ground(2000.0F, 90.0F));
    const Vec3 world{820.0F, 1.0F, -470.0F};
    const Vec3 seen = world - camera.position;
    const Vec4 a = fit.world_to_clip * Vec4{world.x, world.y, world.z, 1.0F};
    const Vec4 b = fit.relative_to_clip * Vec4{seen.x, seen.y, seen.z, 1.0F};
    CY_CHECK_NEAR(a.x, b.x, 2e-6F);
    CY_CHECK_NEAR(a.y, b.y, 2e-6F);
    CY_CHECK_NEAR(a.z, b.z, 2e-6F);
}
