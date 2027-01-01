// SPDX-License-Identifier: MIT
// The sun's maps as tiles of one texture, and what the frame is told of them.
// `integration.render_pipeline`.
#include <cy/rendering/pipeline/shadow_blocks.h>
#include <cy/rendering/pipeline/sun_shadows.h>
#include <cy/test/test.h>

#include "frame_msl.h"

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace cy;
using namespace cy::rendering;
using namespace cy::rendering::pipeline;

namespace {

SunShadowFit fitted(f32 side) {
    CascadeCamera camera;
    camera.position = Vec3{3.0F, 2.0F, 5.0F};
    SunShadowScene scene;
    scene.bounds = Aabb{Vec3{-side, -1.0F, -side}, Vec3{side, side, side}};
    scene.body = scene.bounds;
    scene.farthest_seen = side;
    return fit_sun_shadows(sun_cascade_settings(), camera, Vec3{-0.5F, -0.7F, 0.2F}, scene);
}

}  // namespace

CY_TEST_CASE("the sun's tiles fit their texture and do not overlap") {
    rhi::Rect2D tiles[kMaxSunCascades + 1U];
    for (u32 index = 0; index < kMaxSunCascades; ++index) {
        tiles[index] = sun_cascade_tile(index);
        CY_CHECK_EQ(tiles[index].width, kSunCascadeTile);
        CY_CHECK_EQ(tiles[index].height, kSunCascadeTile);
    }
    tiles[kMaxSunCascades] = sun_world_tile(true);
    for (u32 a = 0; a <= kMaxSunCascades; ++a) {
        const auto first_x = static_cast<u32>(tiles[a].x);
        const auto first_y = static_cast<u32>(tiles[a].y);
        const u32 right = first_x + tiles[a].width;
        const u32 below = first_y + tiles[a].height;
        CY_CHECK_LE(right, kSunAtlasWidth);
        CY_CHECK_LE(below, kSunAtlasHeight);
        for (u32 b = 0; b <= kMaxSunCascades; ++b) {
            const auto left = static_cast<u32>(tiles[b].x);
            const auto top = static_cast<u32>(tiles[b].y);
            const bool apart = right <= left || left + tiles[b].width <= first_x || below <= top ||
                               top + tiles[b].height <= first_y;
            CY_CHECK((a == b || apart));
        }
    }
    // With no cascade there is the world's map alone, and its texture is no larger.
    const rhi::Rect2D alone = sun_world_tile(false);
    CY_CHECK_EQ(alone.x, 0);
    CY_CHECK_EQ(alone.y, 0);
    CY_CHECK_EQ(alone.width, kSunWorldTile);
}

CY_TEST_CASE("the frame is told of the sun's maps, and of one that fills its texture by default") {
    FrameViewData view;
    CY_CHECK_EQ(view.sun_cascade_control[0], 0U);
    const SunShadowFit fit = fitted(300.0F);
    CY_REQUIRE_EQ(fit.cascade_count, kMaxSunCascades);
    write_sun_shadows(122, 3, fit, 0.15F, true, view);
    CY_CHECK_EQ(view.shadow_control[0], 122U);
    CY_CHECK_EQ(view.shadow_control[1], 3U);
    CY_CHECK_EQ(view.shadow_control[2], kSunWorldTile);
    CY_CHECK_EQ(view.shadow_control[3], 1U);
    CY_CHECK_EQ(view.sun_cascade_control[0], kSunShadowTiled | kMaxSunCascades);
    CY_CHECK_EQ(view.sun_cascade_control[2], kSunCascadeTile);
    for (u32 index = 0; index < kMaxSunCascades; ++index) {
        const rhi::Rect2D tile = sun_cascade_tile(index);
        CY_CHECK_EQ(view.sun_cascade_corners[index] & 0xFFFFU, static_cast<u32>(tile.x));
        CY_CHECK_EQ(view.sun_cascade_corners[index] >> 16U, static_cast<u32>(tile.y));
        // The numbers the shader has are the matrix the cascade is drawn with.
        const Vec4 seen{4.0F, -1.0F, -9.0F, 1.0F};
        const Vec4 world = fit.relative_to_clip * seen;
        const Vec4 drawn = sun_cascade_clip(fit.cascades[index], fit.relative_to_clip) * seen;
        const f32* const cascade = view.sun_cascades[index];
        CY_CHECK_NEAR((world.x * cascade[0]) + cascade[1], drawn.x, 1e-4F);
        CY_CHECK_NEAR((world.y * cascade[0]) + cascade[2], drawn.y, 1e-4F);
        CY_CHECK_NEAR(world.z, drawn.z, 1e-6F);
        CY_CHECK_EQ(cascade[3], fit.cascades[index].reach);
    }
    // One frame's cascades are not left for a frame that has none.
    write_sun_shadows(122, 0, fitted(2.0F), 0.15F, true, view);
    CY_CHECK_EQ(view.sun_cascade_control[0], kSunShadowTiled);
}

CY_TEST_CASE("a sun with a size has edges as wide as its finest map can filter, in every map") {
    const SunShadowFit fit = fitted(300.0F);
    FrameViewData view;
    write_sun_shadows(122, 3, fit, 0.15F, true, view);
    CY_CHECK_EQ(view.sun_cascade_blend[2], 0.0F);
    CY_CHECK_EQ(view.sun_cascade_control[3], kNoMaterialTexture);
    render::LightDescription sun;
    sun.kind = render::LightKind::Directional;
    CY_CHECK_EQ(sun_softness(sun), 0.0F);
    sun.source_width = 2.0F;
    CY_CHECK_NEAR(sun_softness(sun), 0.0174551F, 1e-6F);
    sun.source_width = 500.0F;
    const f32 most = sun_softness(sun);
    sun.source_width = kWidestSun;
    CY_CHECK_EQ(most, sun_softness(sun));

    write_sun_shadows(122, 3, fit, 0.15F, true, view, most, 121);
    CY_CHECK_EQ(view.sun_cascade_blend[2], most);
    CY_CHECK_EQ(view.sun_cascade_control[3], 121U);
    // The finest cascade's texel is the smallest, and the edge is in no map wider than the filter.
    const f32 finest = 0.5F / (fit.cascades[0].scale * static_cast<f32>(kSunCascadeTile));
    CY_CHECK_LE(view.sun_cascade_blend[3], finest * kWidestSoftShadow * 1.0001F);
    CY_CHECK_GT(view.sun_cascade_blend[3], 0.0F);
}

// The shader's rule for which map a place reads is `select_sun_cascade`; a caster that is left out
// of a map must be one that no such place asks for.
CY_TEST_CASE("no place that reads a map is in the shadow of a caster that was left out of it") {
    constexpr f32 kBlend = 0.15F;
    SunShadowScene scene;
    scene.bounds = Aabb{Vec3{-150.0F, -1.0F, -150.0F}, Vec3{150.0F, 20.0F, 150.0F}};
    scene.body = scene.bounds;
    scene.farthest_seen = 250.0F;
    SunCascadeSettings settings = sun_cascade_settings();
    settings.blend = kBlend;
    u32 left_out = 0;
    u32 state = 1;
    const auto random = [&state](f32 low, f32 high) {
        state = (state * 1664525U) + 1013904223U;
        return low + ((high - low) * static_cast<f32>(state >> 8U) / 16777216.0F);
    };
    for (const f32 up : {2.0F, 24.0F, 45.0F}) {
        CascadeCamera camera;
        camera.position = Vec3{10.0F, up, 5.0F};
        SunShadowFit fit = fit_sun_shadows(settings, camera, Vec3{-0.5F, -0.7F, 0.2F}, scene);
        CY_REQUIRE(fit.cascade_count > 1U);
        for (const f32 strength : {1.0F, 0.4F}) {
            fit.last_strength = strength;
            const SunShadowReader reader{camera.position, 0.0F, kBlend, false, scene.bounds.min.y};
            for (u32 map = 0; map <= fit.cascade_count; ++map) {
                ShadowCullView view = sun_world_casters(fit, Frustum{});
                leave_out_unseen(view, fit, map, reader);
                CY_CHECK_EQ(map == 0U, view.read_beyond == 0.0F);
                for (u32 one = 0; one < 200U; ++one) {
                    const Vec3 at =
                        camera.position +
                        Vec3{random(-60.0F, 60.0F), random(-20.0F, 10.0F), random(-60.0F, 60.0F)};
                    const Vec3 half{random(0.1F, 2.0F), random(0.1F, 2.0F), random(0.1F, 2.0F)};
                    if (!shadow_is_unread(Aabb{at - half, at + half}, view)) {
                        continue;
                    }
                    ++left_out;
                    // A corner of it, and where its shadow goes until it is under everything.
                    const Vec3 from = at + Vec3{half.x, half.y, -half.z};
                    const f32 whole =
                        std::max(from.y - scene.bounds.min.y, 0.0F) / -fit.direction.y;
                    for (u32 eighth = 0; eighth <= 8U; ++eighth) {
                        const f32 part = static_cast<f32>(eighth) * 0.125F;
                        const Vec3 place = from + (fit.direction * (whole * part));
                        const CascadeLookup lookup =
                            select_sun_cascade(settings, fit, length(place - camera.position));
                        CY_CHECK((lookup.index + (lookup.blend > 0.0F ? 1U : 0U)) < map);
                    }
                }
            }
        }
    }
    CY_CHECK_GT(left_out, 200U);
}

CY_TEST_CASE("what is smaller than a texel or a pixel throws no shadow, and what is larger does") {
    const SunShadowFit fit = fitted(300.0F);
    const SunShadowReader reader{Vec3{0.0F, 30.0F, 0.0F}, 1000.0F, 0.15F, false, 0.0F};
    ShadowCullView world = sun_world_casters(fit, Frustum{});
    leave_out_unseen(world, fit, fit.cascade_count, reader);
    ShadowCullView near = world;
    leave_out_unseen(near, fit, 0, reader);
    const auto cube = [](Vec3 at, f32 across) {
        // Of a box, the diagonal is what is measured.
        const Vec3 half = Vec3{1.0F, 1.0F, 1.0F} * (across * 0.28867F);
        return Aabb{at - half, at + half};
    };
    const Vec3 ground{0.0F, 0.0F, 0.0F};
    // Thirty metres away a pixel is three centimetres.
    CY_CHECK(shadow_is_tiny(cube(ground, 0.02F), near));
    CY_CHECK(!shadow_is_tiny(cube(ground, 0.05F), near));
    CY_CHECK(shadow_is_tiny(cube(ground, fit.texel_world_size * 0.9F), world));
    CY_CHECK(!shadow_is_tiny(cube(ground, fit.texel_world_size * 1.2F), world));
    // One far up whose shadow passes the camera is measured where it passes.
    const Vec3 above = reader.eye - (fit.direction * 60.0F);
    CY_CHECK(!shadow_is_tiny(cube(above, 0.04F), near));
}

CY_TEST_CASE("the maps of a sun with a size move by whole blocks of them") {
    SunShadowScene scene;
    scene.bounds = Aabb{Vec3{-150.0F, -1.0F, -150.0F}, Vec3{150.0F, 10.0F, 150.0F}};
    scene.body = scene.bounds;
    scene.farthest_seen = 200.0F;
    const auto fit_at = [&](f32 along) {
        CascadeCamera camera;
        camera.position = Vec3{along, 5.0F, 0.3F * along};
        camera.forward = normalize(Vec3{0.0F, -0.4F, -1.0F});
        return fit_sun_shadows(sun_cascade_settings(true), camera, Vec3{-0.5F, -0.7F, 0.2F}, scene);
    };
    const SunShadowFit first = fit_at(0.0F);
    CY_REQUIRE(first.cascade_count > 0U);
    const Vec4 post{4.0F, 1.0F, -9.0F, 1.0F};
    for (u32 step = 1; step < 40U; ++step) {
        const SunShadowFit fit = fit_at(0.37F * static_cast<f32>(step));
        const auto texel = [&](const SunShadowFit& from) {
            const Vec4 world = from.world_to_clip * post;
            const SunCascade& cascade = from.cascades[0];
            return ((world.x * cascade.scale) + cascade.offset_x) * 0.5F *
                   static_cast<f32>(kSunCascadeTile);
        };
        const f32 blocks = (texel(fit) - texel(first)) / static_cast<f32>(kShadowBlock);
        CY_CHECK_NEAR(blocks, std::round(blocks), 0.01F);
    }
}

CY_TEST_CASE("the blocks of a shadow map read it from where the RHI binds it, on Metal too") {
    CY_CHECK(std::strstr(kFrameShadowBlocksMsl,
                         "ShadowBlocksSet_default_0 constant* "
                         "blocksSet_1 [[buffer(0)]]") != nullptr);
    CY_CHECK(std::strstr(kFrameShadowBlocksMsl, "[[buffer(1)]]") == nullptr);
}
