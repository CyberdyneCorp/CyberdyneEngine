// SPDX-License-Identifier: MIT
// Which spots get a shadow map, and what a map covers. `integration.render_pipeline`.
#include <cy/core/math/projection.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/pipeline/spot_shadows.h>
#include <cy/test/test.h>

#include <cmath>

using namespace cy;
using namespace cy::rendering;
using namespace cy::rendering::pipeline;

namespace {

render::LightDescription spot_at(Vec3 at, f32 intensity = 1000.0F) {
    render::LightDescription light;
    light.kind = render::LightKind::Spot;
    light.transform = Transform::from_translation(at);
    light.intensity = intensity;
    light.range = 10.0F;
    light.inner_cone_radians = 0.4F;
    light.outer_cone_radians = 0.5F;
    light.casts_shadow = true;
    return light;
}

/// Looking down -Z from the origin.
Frustum camera() {
    return Frustum::from_view_projection(perspective_reversed_z(1.0F, 1.6F, 0.1F, 200.0F));
}

}  // namespace

CY_TEST_CASE("the brightest spots in the picture get the maps, in the order of the list") {
    render::LightDescription lights[14];
    for (u32 index = 0; index < 14U; ++index) {
        lights[index] =
            spot_at(Vec3{0.0F, 0.0F, -20.0F}, 1000.0F + (100.0F * static_cast<f32>(index)));
    }
    lights[13].transform.translation = Vec3{0.0F, 0.0F, 60.0F};  // behind the camera
    lights[12].kind = render::LightKind::Point;
    lights[11].casts_shadow = false;
    lights[10].mobility = render::LightMobility::Static;
    lights[9].intensity = 0.0F;
    SpotShadow chosen[kMaxSpotShadows];
    // Nine are left, and the first is the dimmest of them.
    CY_REQUIRE_EQ(choose_spot_shadows(lights, Vec3{}, camera(), chosen), kMaxSpotShadows);
    for (u32 index = 0; index < kMaxSpotShadows; ++index) {
        CY_CHECK_EQ(chosen[index].light, index + 1U);
    }
    // Two maps are the two brightest, wherever in the list they stand.
    lights[0].intensity = 90000.0F;
    CY_REQUIRE_EQ(choose_spot_shadows(lights, Vec3{}, camera(), {chosen, 2}), 2U);
    CY_CHECK_EQ(chosen[0].light, 0U);
    CY_CHECK_EQ(chosen[1].light, 8U);
    CY_CHECK_EQ(choose_spot_shadows({}, Vec3{}, camera(), chosen), 0U);
}

CY_TEST_CASE("a spot that casts into the picture and gets no map is said to have none") {
    render::LightDescription lights[5];
    for (u32 index = 0; index < 5U; ++index) {
        lights[index] =
            spot_at(Vec3{0.0F, 0.0F, -20.0F}, 1000.0F + (100.0F * static_cast<f32>(index)));
    }
    lights[1].casts_shadow = false;
    lights[4].transform.translation = Vec3{0.0F, 0.0F, 60.0F};  // behind the camera
    SpotShadow chosen[kMaxSpotShadows];
    Array<u32> without(system_allocator(MemoryDomain::Renderer));
    CY_REQUIRE_EQ(choose_spot_shadows(lights, Vec3{}, camera(), {chosen, 1}), 1U);
    CY_CHECK_EQ(chosen[0].light, 3U);
    CY_REQUIRE(spots_without_map(lights, camera(), {chosen, 1}, without).has_value());
    CY_REQUIRE_EQ(without.size(), 2U);
    CY_CHECK_EQ(without[0], 0U);
    CY_CHECK_EQ(without[1], 2U);
    const u32 count = choose_spot_shadows(lights, Vec3{}, camera(), chosen);
    CY_REQUIRE_EQ(count, 3U);
    CY_REQUIRE(spots_without_map(lights, camera(), {chosen, count}, without).has_value());
    CY_CHECK_EQ(without.size(), 0U);
}

CY_TEST_CASE("the frame is told of the maps that were drawn, and of none by default") {
    FrameViewData view;
    CY_CHECK_EQ(view.spot_shadow_control[0], kNoMaterialTexture);
    CY_CHECK_EQ(view.spot_shadow_control[1], 0U);
    SpotShadow chosen[2] = {spot_shadow_of(spot_at(Vec3{1.0F, 7.0F, -5.0F}), 0, Vec3{}),
                            spot_shadow_of(spot_at(Vec3{-3.0F, 2.0F, -9.0F}), 4, Vec3{})};
    write_spot_shadows(122, chosen, view);
    CY_CHECK_EQ(view.spot_shadow_control[0], 122U);
    CY_CHECK_EQ(view.spot_shadow_control[1], 2U);
    // Rows, as the shader takes them: the last is the distance along the lamp's axis.
    const f32* const w = &view.spot_shadow_to_clip[1][12];
    CY_CHECK_NEAR((w[0] * -3.0F) + (w[1] * 2.0F) + (w[2] * -15.0F) + w[3], 6.0F, 1e-3F);
    // A size is told only with the blocks the filter of one needs.
    chosen[1].size = 0.4F;
    write_spot_shadows(122, chosen, view);
    CY_CHECK_EQ(view.spot_shadow_sizes[1], 0.0F);
    write_spot_shadows(122, chosen, view, 120);
    CY_CHECK_EQ(view.spot_shadow_sizes[1], 0.4F);
    CY_CHECK_EQ(view.spot_shadow_control[2], 120U);
    // With no map drawn the slot is not named, for what is bound there then may be anything.
    write_spot_shadows(122, {}, view);
    CY_CHECK_EQ(view.spot_shadow_control[0], kNoMaterialTexture);
    CY_CHECK_EQ(view.spot_shadow_control[1], 0U);
}

CY_TEST_CASE("a spot's map holds its cone, near the lamp the largest depth") {
    const Vec3 eye{100.0F, 5.0F, -40.0F};
    const SpotShadow shadow = spot_shadow_of(spot_at(Vec3{101.0F, 7.0F, -45.0F}), 3, eye);
    CY_CHECK_EQ(shadow.light, 3U);
    const auto place = [&](Vec3 from_lamp) {
        const Vec3 world = Vec3{101.0F, 7.0F, -45.0F} + from_lamp;
        const Vec4 clip = shadow.world_to_clip * Vec4{world.x, world.y, world.z, 1.0F};
        const Vec3 seen = world - eye;
        const Vec4 relative = shadow.relative_to_clip * Vec4{seen.x, seen.y, seen.z, 1.0F};
        CY_CHECK_NEAR(clip.x / clip.w, relative.x / relative.w, 1e-3F);
        CY_CHECK_NEAR(clip.z / clip.w, relative.z / relative.w, 1e-3F);
        return Vec3{relative.x / relative.w, relative.y / relative.w, relative.z / relative.w};
    };
    const f32 edge = 5.0F * std::tan(0.5F);
    CY_CHECK_NEAR(place(Vec3{0.0F, 0.0F, -5.0F}).x, 0.0F, 1e-4F);
    CY_CHECK_LT(std::fabs(place(Vec3{edge, 0.0F, -5.0F}).x), 1.0F);
    CY_CHECK_GT(std::fabs(place(Vec3{edge, 0.0F, -5.0F}).x), 0.9F);
    CY_CHECK_GT(place(Vec3{0.0F, 0.0F, -1.0F}).z, place(Vec3{0.0F, 0.0F, -9.0F}).z);
    // Mirrored, so that the shadow pipelines keep the faces the lamp lights: a triangle turned to
    // it that they would drop has its corners the other way round in the map.
    const Vec3 a = place(Vec3{0.0F, 0.0F, -5.0F});
    const Vec3 b = place(Vec3{1.0F, 0.0F, -5.0F}) - a;
    const Vec3 c = place(Vec3{0.0F, 1.0F, -5.0F}) - a;
    CY_CHECK_LT((b.x * c.y) - (b.y * c.x), 0.0F);
    // Straight down has an up of its own, and the widest spot a map of 170 degrees.
    render::LightDescription down = spot_at(Vec3{});
    down.transform.rotation = Quat{-0.70710678F, 0.0F, 0.0F, 0.70710678F};
    down.outer_cone_radians = 1.5607963F;
    const Vec4 below =
        spot_shadow_of(down, 0, Vec3{}).world_to_clip * Vec4{0.0F, -4.0F, 0.0F, 1.0F};
    CY_CHECK_NEAR(below.w, 4.0F, 1e-3F);
    CY_CHECK_NEAR(below.x, 0.0F, 1e-3F);
}

CY_TEST_CASE("the atlas' tiles fill it and do not overlap") {
    for (u32 a = 0; a < kMaxSpotShadows; ++a) {
        const rhi::Rect2D tile = spot_shadow_tile(a);
        CY_CHECK_LE(static_cast<u32>(tile.x) + tile.width, kSpotShadowAtlasWidth);
        CY_CHECK_LE(static_cast<u32>(tile.y) + tile.height, kSpotShadowAtlasHeight);
        for (u32 b = a + 1U; b < kMaxSpotShadows; ++b) {
            const rhi::Rect2D other = spot_shadow_tile(b);
            CY_CHECK((tile.x != other.x || tile.y != other.y));
        }
    }
}
