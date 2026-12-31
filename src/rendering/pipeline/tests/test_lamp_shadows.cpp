// SPDX-License-Identifier: MIT
// Which point lamps get shadow maps, what a map covers, and which are drawn again.
// `integration.render_pipeline`.
#include <cy/core/math/projection.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/pipeline/lamp_shadows.h>
#include <cy/test/test.h>

#include "frame_msl.h"

#include <cmath>
#include <cstring>
#include <numbers>
#include <vector>

using namespace cy;
using namespace cy::rendering;
using namespace cy::rendering::pipeline;

namespace {

Allocator& allocator() {
    return system_allocator(MemoryDomain::Renderer);
}

render::LightDescription lamp_at(Vec3 at, u64 id, f32 intensity = 1000.0F) {
    render::LightDescription light;
    light.kind = render::LightKind::Point;
    light.transform = Transform::from_translation(at);
    light.intensity = intensity;
    light.range = 10.0F;
    light.source_width = 0.1F;
    light.casts_shadow = true;
    light.stable_id = id;
    return light;
}

/// A picture that has everything about the origin in it.
ShadowMoment moment(f32 seconds = 0.1F) {
    ShadowMoment now;
    now.eye = Vec3{0.0F, 0.0F, 50.0F};
    now.view = Frustum::from_view_projection(perspective_reversed_z(1.5F, 1.6F, 0.1F, 400.0F) *
                                             Mat4::from_translation(Vec3{0.0F, 0.0F, -50.0F}));
    now.seconds = seconds;
    return now;
}

Aabb box_at(Vec3 at, f32 half = 0.25F) {
    return Aabb::from_center_extents(at, Vec3{half, half, half});
}

/// A frame of `maps`, and how many tiles it draws.
usize drawn(LampShadowMaps& maps, Span<const render::LightDescription> lights,
            Span<const Aabb> changed = {}, Span<const Aabb> restless = {},
            const ShadowMoment& now = moment()) {
    CY_REQUIRE(maps.plan(lights, {}, changed, restless, now).has_value());
    CY_CHECK_EQ(maps.casters().size(), maps.tiles().size());
    CY_CHECK_EQ(maps.clips().size(), maps.tiles().size());
    return maps.tiles().size();
}

}  // namespace

CY_TEST_CASE("every tile of the lamps' atlas is inside it and none covers another") {
    for (const u32 lamps : {1U, 4U, 5U, 12U, 13U, 32U}) {
        const u32 cells = lamp_cells_for(lamps);
        CY_CHECK(cells >= lamps);
        std::vector<rhi::Rect2D> tiles;
        tiles.reserve(kMaxSpotShadows + (usize{cells} * kLampShadowFaces));
        for (u32 spot = 0; spot < kMaxSpotShadows; ++spot) {
            tiles.push_back(spot_shadow_tile(spot));
        }
        for (u32 cell = 0; cell < cells; ++cell) {
            for (u32 face = 0; face < kLampShadowFaces; ++face) {
                tiles.push_back(lamp_tile(lamp_cell(cell), face));
            }
        }
        bool apart = true;
        for (usize a = 0; a < tiles.size(); ++a) {
            const rhi::Rect2D& tile = tiles[a];
            CY_CHECK((tile.x >= 0 &&
                      tile.x + static_cast<i32>(tile.width) <= static_cast<i32>(kLampAtlasWidth)));
            CY_CHECK((tile.y >= 0 && tile.y + static_cast<i32>(tile.height) <=
                                         static_cast<i32>(lamp_atlas_height(cells))));
            for (usize b = 0; b < a; ++b) {
                const rhi::Rect2D& other = tiles[b];
                apart = apart && (tile.x >= other.x + static_cast<i32>(other.width) ||
                                  other.x >= tile.x + static_cast<i32>(tile.width) ||
                                  tile.y >= other.y + static_cast<i32>(other.height) ||
                                  other.y >= tile.y + static_cast<i32>(tile.height));
            }
        }
        CY_CHECK(apart);
    }
    CY_CHECK_EQ(lamp_cells_for(0), 0U);
}

CY_TEST_CASE("a lamp's six faces see every direction, and each a little of the next") {
    const Vec3 lamp{3.0F, 2.0F, -1.0F};
    for (u32 step = 0; step < 400U; ++step) {
        const f32 height = -1.0F + (2.0F * (static_cast<f32>(step) + 0.5F) / 400.0F);
        const f32 turn = static_cast<f32>(step) * 2.39996F;
        const f32 across = std::sqrt(1.0F - (height * height));
        const Vec3 place =
            lamp + (Vec3{across * std::cos(turn), height, across * std::sin(turn)} * 4.0F);
        u32 seen = 0;
        for (u32 face = 0; face < kLampShadowFaces; ++face) {
            const Vec4 clip =
                lamp_face_clip(lamp, 10.0F, face) * Vec4{place.x, place.y, place.z, 1.0F};
            if (clip.w > 0.0F && std::fabs(clip.x) <= clip.w && std::fabs(clip.y) <= clip.w) {
                ++seen;
                CY_CHECK((clip.z > 0.0F && clip.z < clip.w));
            }
        }
        CY_CHECK(seen >= 1U);
    }
    // Reversed: the near plane is 1 and the lamp's range 0.
    const Mat4 face = lamp_face_clip(Vec3{}, 10.0F, 0);
    const Vec4 near_by = face * Vec4{kLampShadowNear, 0.0F, 0.0F, 1.0F};
    const Vec4 far_off = face * Vec4{10.0F, 0.0F, 0.0F, 1.0F};
    CY_CHECK(std::fabs((near_by.z / near_by.w) - 1.0F) < 1e-4F);
    CY_CHECK(std::fabs(far_off.z / far_off.w) < 1e-5F);
}

CY_TEST_CASE("a point light casts when it says so and has a size") {
    render::LightDescription light = lamp_at(Vec3{}, 1);
    CY_CHECK(casts_lamp_shadow(light));
    light.source_width = 0.0F;
    CY_CHECK_FALSE(casts_lamp_shadow(light));
    light = lamp_at(Vec3{}, 1);
    light.casts_shadow = false;
    CY_CHECK_FALSE(casts_lamp_shadow(light));
    light = lamp_at(Vec3{}, 1);
    light.kind = render::LightKind::Spot;
    CY_CHECK_FALSE(casts_lamp_shadow(light));
}

CY_TEST_CASE("a map that nothing has changed in is not drawn again") {
    LampShadowMaps maps(allocator());
    maps.set_cells(4);
    render::LightDescription lights[2] = {lamp_at(Vec3{-20.0F, 0.0F, 0.0F}, 1),
                                          lamp_at(Vec3{20.0F, 0.0F, 0.0F}, 2)};
    CY_CHECK_EQ(drawn(maps, lights), 12U);
    CY_CHECK_EQ(drawn(maps, lights), 0U);
    // Another place to look from changes no map.
    ShadowMoment aside = moment();
    aside.eye = Vec3{3.0F, 1.0F, 48.0F};
    CY_CHECK_EQ(drawn(maps, lights, {}, {}, aside), 0U);
    // Something beside the first lamp, on its +x side and nowhere else.
    const Aabb beside = box_at(Vec3{-16.0F, 0.0F, 0.0F});
    CY_CHECK_EQ(drawn(maps, lights, {&beside, 1}), 1U);
    CY_CHECK_EQ(maps.tiles()[0].x, lamp_tile(lamp_cell(maps.lamps()[0].cell), 0).x);
    // Out of the reach of both.
    const Aabb away = box_at(Vec3{0.0F, 0.0F, 30.0F});
    CY_CHECK_EQ(drawn(maps, lights, {&away, 1}), 0U);
    // A lamp that moved has all six again, and the other none.
    lights[1].transform.translation.y = 0.5F;
    CY_CHECK_EQ(drawn(maps, lights), 6U);
    maps.forget();
    CY_CHECK_EQ(drawn(maps, lights), 12U);
}

CY_TEST_CASE(
    "a map that is out of the picture when something changes in it is drawn when it is in") {
    LampShadowMaps maps(allocator());
    maps.set_cells(4);
    const render::LightDescription light = lamp_at(Vec3{}, 1);
    CY_CHECK_EQ(drawn(maps, {&light, 1}), 6U);
    ShadowMoment elsewhere = moment();
    elsewhere.view =
        Frustum::from_view_projection(perspective_reversed_z(1.0F, 1.6F, 0.1F, 400.0F) *
                                      Mat4::from_translation(Vec3{0.0F, 0.0F, 300.0F}));
    const Aabb beside = box_at(Vec3{4.0F, 0.0F, 0.0F});
    CY_CHECK_EQ(drawn(maps, {&light, 1}, {&beside, 1}, {}, elsewhere), 0U);
    CY_CHECK_EQ(drawn(maps, {&light, 1}), 1U);
    CY_CHECK_EQ(drawn(maps, {&light, 1}), 0U);
}

CY_TEST_CASE("a lamp that was out while something moved has its maps drawn again") {
    LampShadowMaps maps(allocator());
    maps.set_cells(4);
    render::LightDescription light = lamp_at(Vec3{}, 1);
    CY_CHECK_EQ(drawn(maps, {&light, 1}), 6U);
    light.intensity = 0.0F;
    const Aabb beside = box_at(Vec3{4.0F, 0.0F, 0.0F});
    CY_CHECK_EQ(drawn(maps, {&light, 1}, {&beside, 1}), 0U);
    light.intensity = 1000.0F;
    CY_CHECK_EQ(drawn(maps, {&light, 1}), 6U);
}

CY_TEST_CASE("what moves by itself has its maps drawn in turns, and every one gets its turn") {
    LampShadowMaps maps(allocator());
    maps.set_cells(12);
    std::vector<render::LightDescription> lights;
    std::vector<Aabb> plants;
    for (u32 index = 0; index < 5U; ++index) {
        const Vec3 at{(static_cast<f32>(index) * 25.0F) - 50.0F, 0.0F, 0.0F};
        lights.push_back(lamp_at(at, index + 1U));
        // One on each of four sides of every lamp: twenty tiles.
        for (const Vec3 side : {Vec3{4.0F, 0.0F, 0.0F}, Vec3{-4.0F, 0.0F, 0.0F},
                                Vec3{0.0F, 4.0F, 0.0F}, Vec3{0.0F, 0.0F, 4.0F}}) {
            plants.push_back(box_at(at + side));
        }
    }
    const Span<const render::LightDescription> all{lights.data(), lights.size()};
    const Span<const Aabb> wind{plants.data(), plants.size()};
    CY_CHECK_EQ(drawn(maps, all, {}, wind), 30U);
    std::vector<u32> turns(kMaxLocalShadowViews, 0U);
    for (u32 frame = 0; frame < 5U; ++frame) {
        CY_CHECK_EQ(drawn(maps, all, {}, wind), static_cast<usize>(LampShadowMaps::kRestlessTiles));
        for (const rhi::Rect2D& tile : maps.tiles()) {
            for (u32 view = 0; view < maps.cells() * kLampShadowFaces; ++view) {
                const rhi::Rect2D mine = lamp_tile(lamp_cell(view / 6U), view % 6U);
                turns[view] += mine.x == tile.x && mine.y == tile.y ? 1U : 0U;
            }
        }
    }
    u32 with_turns = 0;
    for (const u32 count : turns) {
        with_turns += count == 2U ? 1U : 0U;
        CY_CHECK((count == 0U || count == 2U));
    }
    CY_CHECK_EQ(with_turns, 20U);
}

CY_TEST_CASE("with more lamps than maps the ones that matter have them, and keep them") {
    LampShadowMaps maps(allocator());
    maps.set_cells(4);
    std::vector<render::LightDescription> lights;
    lights.reserve(6);
    for (u32 index = 0; index < 6U; ++index) {
        lights.push_back(lamp_at(Vec3{static_cast<f32>(index), 0.0F, 0.0F}, index + 1U,
                                 index < 4U ? 5000.0F : 1000.0F));
    }
    const Span<const render::LightDescription> all{lights.data(), lights.size()};
    (void)drawn(maps, all);
    CY_REQUIRE_EQ(maps.lamps().size(), 4U);
    for (u32 index = 0; index < 4U; ++index) {
        CY_CHECK_EQ(maps.lamps()[index].light, index);
        CY_CHECK_EQ(maps.lamps()[index].strength, 1.0F);
    }
    Array<u32> without(allocator());
    CY_REQUIRE(lamps_without_map(all, moment().view, maps.lamps(), without).has_value());
    CY_REQUIRE_EQ(without.size(), 2U);
    CY_CHECK_EQ(without[0], 4U);

    // A little more than one that has a map does not put it out, however long it lasts.
    lights[5].intensity = 5500.0F;
    for (u32 frame = 0; frame < 20U; ++frame) {
        CY_CHECK_EQ(drawn(maps, all), 0U);
        CY_CHECK_EQ(maps.lamps()[3].light, 3U);
    }
    // Much more does, and no shadow goes or comes at once.
    lights[5].intensity = 50000.0F;
    f32 before = 1.0F;
    bool changed_hands = false;
    for (u32 frame = 0; frame < 20U; ++frame) {
        (void)drawn(maps, all);
        CY_REQUIRE_EQ(maps.lamps().size(), 4U);
        f32 least = 1.0F;
        for (const LampShadow& lamp : maps.lamps()) {
            least = std::fmin(least, lamp.strength);
            changed_hands = changed_hands || lamp.light == 5U;
        }
        CY_CHECK(std::fabs(least - before) < 0.21F);
        before = least;
    }
    CY_CHECK(changed_hands);
    CY_CHECK_EQ(before, 1.0F);
    // Across a cut nothing fades.
    lights[4].intensity = 90000.0F;
    ShadowMoment cut = moment();
    cut.cut = true;
    (void)drawn(maps, all, {}, {}, cut);
    bool there = false;
    for (const LampShadow& lamp : maps.lamps()) {
        there = there || (lamp.light == 4U && lamp.strength == 1.0F);
    }
    CY_CHECK(there);
}

CY_TEST_CASE("a lamp that is added puts out no other while there is room, however bright it is") {
    LampShadowMaps maps(allocator());
    std::vector<render::LightDescription> lights;
    for (u32 index = 0; index < 13U; ++index) {
        lights.push_back(lamp_at(Vec3{static_cast<f32>(index), 0.0F, 0.0F}, index + 1U,
                                 1000.0F * static_cast<f32>(1U << index)));
        const Span<const render::LightDescription> all{lights.data(), lights.size()};
        // The fifth and the thirteenth have the atlas made again, larger, and a cut comes with
        // some.
        maps.set_cells(lamp_cells_for(index + 1U));
        ShadowMoment now = moment();
        now.cut = index % 3U == 0U;
        (void)drawn(maps, all, {}, {}, now);
        CY_CHECK_EQ(maps.lamps().size(), all.size());
        for (const LampShadow& lamp : maps.lamps()) {
            CY_CHECK_EQ(lamp.strength, 1.0F);
        }
    }
}

CY_TEST_CASE("no shadow comes or goes at once while the camera passes more lamps than have maps") {
    LampShadowMaps maps(allocator());
    maps.set_cells(kMaxLampShadows);
    // Two rows along a street.
    std::vector<render::LightDescription> lights;
    lights.reserve(80);
    for (u32 index = 0; index < 80U; ++index) {
        const u32 along = index / 2U;
        lights.push_back(
            lamp_at(Vec3{static_cast<f32>(along) * 4.0F, 0.0F, index % 2U == 0U ? -3.0F : 3.0F},
                    index + 1U));
    }
    const Span<const render::LightDescription> all{lights.data(), lights.size()};
    constexpr f32 kStep = 1.0F / 30.0F;
    const auto seen = [](const ShadowMoment& now, const render::LightDescription& light) {
        return now.view.intersects(Sphere{light.transform.translation, light.range});
    };
    std::vector<f32> before;
    ShadowMoment last;
    f32 most = 0.0F;
    u32 changes = 0;
    // Down the street and back at 9 m/s, looking along it.
    for (u32 frame = 0; frame < 900U; ++frame) {
        const f32 gone = 0.3F * static_cast<f32>(frame < 450U ? frame : 900U - frame);
        ShadowMoment now;
        now.eye = Vec3{gone, 2.0F, 0.0F};
        now.view = Frustum::from_view_projection(
            perspective_reversed_z(1.0F, 1.6F, 0.1F, 400.0F) *
            look_at(now.eye, now.eye + Vec3{1.0F, -0.1F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}));
        now.seconds = kStep;
        (void)drawn(maps, all, {}, {}, now);
        std::vector<f32> strengths(lights.size(), 0.0F);
        for (const LampShadow& lamp : maps.lamps()) {
            strengths[lamp.light] = lamp.strength;
        }
        for (usize index = 0; frame > 0U && index < lights.size(); ++index) {
            if (seen(now, lights[index]) && seen(last, lights[index])) {
                const f32 step = std::fabs(strengths[index] - before[index]);
                most = std::fmax(most, step);
                changes += step > 0.0F ? 1U : 0U;
            }
        }
        before = strengths;
        last = now;
    }
    // Half a second from none to all of it.
    CY_CHECK_GT(changes, 100U);
    CY_CHECK_LT(most, (kStep / 0.5F) + 1e-3F);
}

CY_TEST_CASE("a lamp has a larger map when the camera is by it, and none trades back and forth") {
    LampShadowMaps maps(allocator());
    maps.set_cells(12);
    // Twelve in a row, ten metres apart: eight have the larger maps.
    std::vector<render::LightDescription> lights;
    lights.reserve(12);
    for (u32 index = 0; index < 12U; ++index) {
        lights.push_back(lamp_at(Vec3{static_cast<f32>(index) * 10.0F, 0.0F, 0.0F}, index + 1U));
    }
    const Span<const render::LightDescription> all{lights.data(), lights.size()};
    const auto large = [&](f32 x) {
        ShadowMoment now;
        now.eye = Vec3{x, 0.0F, 6.0F};
        now.view = Frustum::from_view_projection(perspective_reversed_z(2.8F, 1.6F, 0.1F, 400.0F) *
                                                 Mat4::from_translation(Vec3{-x, 0.0F, -6.0F}));
        now.seconds = 1.0F / 60.0F;
        (void)drawn(maps, all, {}, {}, now);
        u32 which = 0;
        for (const LampShadow& lamp : maps.lamps()) {
            CY_CHECK_EQ(lamp.strength, 1.0F);
            which |= lamp.cell < kLargeLampCells ? 1U << lamp.light : 0U;
        }
        return which;
    };
    u32 near_first = 0;
    u32 near_last = 0;
    for (u32 frame = 0; frame < 20U; ++frame) {
        near_first = large(0.0F);
    }
    CY_CHECK_EQ(near_first & 0xFU, 0xFU);
    for (u32 frame = 0; frame < 20U; ++frame) {
        near_last = large(110.0F);
    }
    CY_CHECK_EQ(near_last & 0xF00U, 0xF00U);
    // A metre to one side and to the other of where two matter alike.
    u32 before = large(50.0F);
    for (u32 frame = 0; frame < 20U; ++frame) {
        before = large(50.0F);
    }
    u32 trades = 0;
    for (u32 frame = 0; frame < 60U; ++frame) {
        const f32 aside = (frame / 5U) % 2U == 0U ? 1.0F : -1.0F;
        const u32 now = large(50.0F + aside);
        trades += now != before ? 1U : 0U;
        before = now;
    }
    // Once, for the first move settles what is nearly even.
    CY_CHECK_LE(trades, 1U);
}

CY_TEST_CASE("what changed is where a thing was and where it is, and nothing for the rest") {
    CasterWatch watch(allocator());
    const auto frame = [&watch](std::initializer_list<Caster> casters) {
        watch.begin();
        for (const Caster& caster : casters) {
            CY_REQUIRE(watch.add(caster).has_value());
        }
        CY_REQUIRE(watch.finish().has_value());
        return watch.changed().size();
    };
    const Caster wall{1, 10, box_at(Vec3{}), false};
    const Caster crate{2, 20, box_at(Vec3{5.0F, 0.0F, 0.0F}), false};
    const Caster moved{2, 21, box_at(Vec3{6.0F, 0.0F, 0.0F}), false};
    const Caster plant{3, 30, box_at(Vec3{9.0F, 0.0F, 0.0F}), true};
    CY_CHECK_EQ(frame({wall, crate, plant}), 3U);
    CY_CHECK_EQ(frame({wall, crate, plant}), 0U);
    CY_CHECK_EQ(watch.restless().size(), 1U);
    // Another order is not another thing.
    CY_CHECK_EQ(frame({plant, crate, wall}), 0U);
    CY_CHECK_EQ(frame({plant, moved, wall}), 2U);
    CY_CHECK_EQ(frame({plant, wall}), 1U);
    CY_CHECK_EQ(watch.changed()[0].center().x, 6.0F);
    CY_CHECK_EQ(frame({plant, wall, wall}), 1U);
    CY_CHECK_EQ(frame({}), 3U);
}

CY_TEST_CASE("a lamp draws nothing smaller than a texel of its map, wherever the camera is") {
    SpatialIndex index(allocator());
    // Six metres from the lamp, where a texel of its face is a centimetre and more: a post, and a
    // pebble a millimetre across. And the same pebble right by the lamp.
    const struct {
        Vec3 at;
        f32 half = 0.0F;
    } things[] = {{Vec3{0.0F, -6.0F, 0.0F}, 0.25F},
                  {Vec3{0.5F, -6.0F, 0.0F}, 0.0005F},
                  {Vec3{0.0F, -0.1F, 0.0F}, 0.0005F}};
    for (u32 which = 0; which < 3U; ++which) {
        SpatialEntry entry;
        entry.bounds = box_at(things[which].at, things[which].half);
        entry.stable_id = which + 1U;
        entry.radius = things[which].half * std::numbers::sqrt3_v<f32>;
        CY_REQUIRE(index.insert(entry).has_value());
    }
    const auto cast = [&](const ShadowCullView& view) {
        Array<VisibleInstance> casters(allocator());
        ShadowCullStatistics statistics;
        CY_REQUIRE(cull_shadow_casters(index, view, casters, statistics).has_value());
        u32 mask = 0;
        for (const VisibleInstance& caster : casters) {
            mask |= 1U << caster.stable_id;
        }
        return mask;
    };
    const render::LightDescription lights[] = {lamp_at(Vec3{}, 1)};
    for (const f32 away : {50.0F, 9.0F}) {
        LampShadowMaps maps(allocator());
        maps.set_cells(1);
        ShadowMoment now = moment();
        now.eye.z = away;
        CY_REQUIRE_NE(drawn(maps, {lights, 1}, {}, {}, now), 0U);
        u32 all = 0;
        for (const ShadowCullView& view : maps.casters()) {
            all |= cast(view);
        }
        CY_CHECK_EQ(all, (1U << 1U) | (1U << 3U));
    }
    // A spot leaves out the same.
    render::LightDescription spot = lights[0];
    spot.kind = render::LightKind::Spot;
    spot.transform.rotation = Quat{-0.70710678F, 0.0F, 0.0F, 0.70710678F};
    spot.outer_cone_radians = 0.6F;
    CY_CHECK_EQ(cast(spot_shadow_casters(spot_shadow_of(spot, 0, Vec3{}))),
                (1U << 1U) | (1U << 3U));
}

CY_TEST_CASE("clearing a tile binds nothing, on Metal either") {
    // The pipeline is made with no sets and no push constants, and has no fragment stage.
    CY_CHECK(std::strstr(kFrameResolveVertexMsl, "[[vertex]]") != nullptr);
    CY_CHECK(std::strstr(kFrameResolveVertexMsl, "[[buffer(") == nullptr);
    CY_CHECK(std::strstr(kFrameResolveVertexMsl, "[[texture(") == nullptr);
}
