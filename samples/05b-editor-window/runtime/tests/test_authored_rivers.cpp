// SPDX-License-Identifier: MIT
// What an authored world says about its rivers, the course each has, and the water it is drawn
// with, without a device. `unit.editor_water_settings`.
#include <cy_reflect_generated_scene.h>

#include "authored_rivers.h"
#include "water_body.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/scene/serialization/resolve.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace {

using namespace cy;
namespace ser = cy::scene::serialization;
using namespace cy::sample::editor_window;

using Course = std::vector<RiverStation>;

std::vector<AuthoredRiver> rivers_in(const std::string& text) {
    reflect::TypeRegistry types;
    ser::AuthoringSchema schema(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(reflect::register_scene_types(types).has_value());
    CY_REQUIRE(ser::build_authoring_schema(types, schema).has_value());
    ser::World world(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(ser::read_world(text, "rivers.cyworld", world).has_value());
    CY_REQUIRE(ser::resolve_against(world, schema).has_value());
    return read_rivers(world);
}

AuthoredRiver river(std::string_view points) {
    AuthoredRiver river;
    river.points = river_points(points);
    return river;
}

Course course(std::string_view points, const std::vector<AuthoredLake>& lakes = {},
              std::optional<f32> sea_level = {}) {
    return river_course(river(points), lakes, sea_level);
}

/// The station nearest to a place.
const RiverStation& near(const Course& course, f32 x, f32 z) {
    CY_REQUIRE(!course.empty());
    return *std::ranges::min_element(course, {}, [x, z](const RiverStation& station) {
        return std::hypot(station.at.x - x, station.at.z - z);
    });
}

AuthoredLake round_lake(Vec3 centre, f32 radius) {
    AuthoredLake lake;
    lake.ellipse = true;
    lake.centre = centre;
    lake.half_along = lake.half_across = radius;
    return lake;
}

bool falls_all_the_way(const Course& course) {
    return std::ranges::is_sorted(course, std::ranges::greater{},
                                  [](const RiverStation& station) { return station.at.y; });
}

}  // namespace

CY_TEST_CASE("a river's points are read up to the first that is not one") {
    const auto points = river_points("1 2 3 4 0.5 1.5; -10 1e1 30.25 6,7,8 ;5 5 5 1 1");
    CY_REQUIRE_EQ(points.size(), 2U);
    CY_CHECK(points[0].at == (Vec3{1.0F, 2.0F, 3.0F}));
    CY_CHECK_EQ(points[0].width_metres, 4.0F);
    CY_CHECK_EQ(points[0].depth_metres, 0.5F);
    CY_CHECK_EQ(points[0].speed_mps, 1.5F);
    CY_CHECK(points[1].at == (Vec3{-10.0F, 10.0F, 30.25F}));
    CY_CHECK_EQ(points[1].width_metres, 6.0F);

    CY_CHECK(river_points("").empty());
    CY_CHECK(river_points("a b c d e f").empty());
    CY_CHECK(river_points("1 2 nan 4 5 6").empty());
    CY_CHECK(river_points("1 2 3x 4 5 6").empty());
    const auto kept = river_points("1 2 3 0 0 -4");
    CY_REQUIRE_EQ(kept.size(), 1U);
    CY_CHECK((kept[0].width_metres > 0.0F && kept[0].depth_metres > 0.0F));
    CY_CHECK_EQ(kept[0].speed_mps, 0.0F);
    std::string many;
    for (usize index = 0; index < kMostRiverPoints + 5; ++index) {
        many += "1 2 3 4 5 6;";
    }
    CY_CHECK_EQ(river_points(many).size(), kMostRiverPoints);
}

CY_TEST_CASE("the editor's saved river is the one that is read") {
    std::ifstream file(CY_RIVER_WORLD);
    CY_REQUIRE(file.good());
    std::stringstream text;
    text << file.rdbuf();
    const auto rivers = rivers_in(text.str());
    CY_REQUIRE_EQ(rivers.size(), 1U);
    const AuthoredRiver& river = rivers[0];
    CY_REQUIRE_EQ(river.points.size(), 3U);
    // Its object stands at 100 2 200.
    CY_CHECK(river.points[0].at == (Vec3{110.0F, 7.0F, 220.0F}));
    CY_CHECK(river.points[2].at == (Vec3{160.0F, 5.0F, 260.0F}));
    CY_CHECK_EQ(river.points[1].width_metres, 6.5F);
    CY_CHECK_EQ(river.points[1].depth_metres, 0.75F);
    CY_CHECK_EQ(river.points[1].speed_mps, 2.0F);
    CY_CHECK_EQ(river.clarity_metres, 3.0F);
    CY_CHECK_EQ(river.silt, 0.5F);
    CY_CHECK_EQ(river.ripples, 0.75F);
    CY_CHECK_EQ(river.foam, 0.25F);
    CY_CHECK_EQ(river.caustic_strength, 1.5F);
    CY_CHECK(rivers_in("cyworld 1\n").empty());
}

CY_TEST_CASE("a river passes through its points and never runs uphill") {
    const Course bent = course("0 10 0 4 1 1; 40 8 20 6 1 1; 40 9 60 8 1 1; 90 2 60 8 1 1");
    for (const Vec3 at : {Vec3{0, 10, 0}, Vec3{40, 8, 20}, Vec3{40, 8, 60}, Vec3{90, 2, 60}}) {
        CY_CHECK_LT(length(near(bent, at.x, at.z).at - at), 0.05F);
    }
    CY_CHECK(falls_all_the_way(bent));
    CY_CHECK_NEAR(near(bent, 40, 20).left + near(bent, 40, 20).right, 6.0F, 0.6F);
    for (usize index = 1; index < bent.size(); ++index) {
        CY_CHECK_LT(length(bent[index].at - bent[index - 1].at), 2.0F);
        CY_CHECK(bent[index].travelled > bent[index - 1].travelled);
    }
    // Points in one place are no river.
    CY_CHECK(course("1 1 1 4 1 1; 1 0 1 4 1 1").empty());
    // One across a continent has no more stations than one can draw.
    CY_CHECK_LT(course("0 9 0 4 1 1; 90000 0 0 4 1 1").size(), 3000U);
}

CY_TEST_CASE("the inside of a bend is not wider than the bend") {
    const Course hairpin = course("0 1 0 30 1 1; 20 1 0 30 1 1; 24 1 6 30 1 1; 0 1 10 30 1 1");
    for (const RiverStation& station : hairpin) {
        CY_CHECK((station.left > 0.0F && station.right > 0.0F));
        CY_CHECK_LE(std::max(station.left, station.right), 15.001F);
    }
    CY_CHECK(std::ranges::any_of(hairpin, [](const RiverStation& station) {
        return std::min(station.left, station.right) < 10.0F;
    }));
}

CY_TEST_CASE("water runs faster where a river is narrow, shallow or steep") {
    const Course narrow = course("0 5 0 8 1 1; 50 5 0 4 1 1; 100 5 0 8 2 1; 150 5 0 8 1 1");
    const f32 usual = near(narrow, 1, 0).speed;
    CY_CHECK_NEAR(usual, 1.0F, 0.05F);
    CY_CHECK_NEAR(near(narrow, 50, 0).speed, 2.0F, 0.1F);
    CY_CHECK_NEAR(near(narrow, 100, 0).speed, 0.5F, 0.05F);

    const Course steep = course("0 10 0 8 1 1; 50 10 0 8 1 1; 100 5 0 8 1 1; 150 5 0 8 1 1");
    CY_CHECK(near(steep, 75, 0).speed > near(steep, 20, 0).speed * 1.8F);
    CY_CHECK_LE(near(steep, 75, 0).speed, 3.0F);

    // A point's own speed counts besides.
    const Course asked = course("0 5 0 8 1 1; 50 5 0 8 1 3; 100 5 0 8 1 1");
    CY_CHECK_NEAR(near(asked, 50, 0).speed, 3.0F, 0.1F);
    CY_CHECK_NEAR(near(asked, 25, 0).speed, 2.0F, 0.2F);
}

CY_TEST_CASE("a river is white in its rapids and for a little after them") {
    const Course rapids = course(
        "0 20 0 6 0.6 1; 60 19.9 0 6 0.6 1; 90 11 0 6 0.6 1; "
        "160 10.9 0 6 0.6 1");
    CY_CHECK_LT(near(rapids, 30, 0).foam, 0.05F);
    CY_CHECK(near(rapids, 75, 0).foam > 0.6F);
    CY_CHECK(near(rapids, 94, 0).foam > 0.1F);
    CY_CHECK_LT(near(rapids, 140, 0).foam, 0.05F);
}

CY_TEST_CASE("a river becomes the lake that it runs into, and comes out of one") {
    const std::vector<AuthoredLake> lakes = {round_lake({100, 5, 0}, 20)};
    const Course into = course("0 9 0 4 1 1; 80 5 0 4 1 1; 100 5 0 4 1 1", lakes);
    CY_CHECK_EQ(near(into, 40, 0).share, 1.0F);
    CY_CHECK_EQ(into.back().share, 0.0F);
    f32 last = 1.0F;
    for (const RiverStation& station : into) {
        if (station.at.x > 79.0F) {
            CY_CHECK_LE(station.share, last);
            CY_CHECK(last - station.share < 0.5F);
            last = station.share;
        }
        if (station.at.x > 82.0F) {
            // On the lake, by less than one sees.
            CY_CHECK(station.at.y > 5.0F);
            CY_CHECK_LT(station.at.y, 5.03F);
        }
    }

    // Out of it, lower than the lake: as high as that until none of the river is in it.
    const Course out = course("100 4.6 0 8 1 1; 125 4.5 0 8 1 1; 180 1 0 8 1 1", lakes);
    CY_CHECK_EQ(out.front().share, 0.0F);
    CY_CHECK(near(out, 119, 0).at.y > 5.0F);
    CY_CHECK_EQ(near(out, 135, 0).share, 1.0F);
    CY_CHECK(falls_all_the_way(out));
    for (usize index = 1; index < out.size(); ++index) {
        CY_CHECK_LT(out[index - 1].at.y - out[index].at.y, 0.6F);
    }
    CY_CHECK_NEAR(near(out, 125, 0).at.y, 4.5F, 0.35F);

    // Across the edge of one at a slant, too: a bank of it is still in the lake where its middle no
    // longer is.
    AuthoredLake pool = round_lake({0, 5, 0}, 20);
    pool.ellipse = false;
    const Course slant = course("0 4.6 0 8 1 1; 60 4.4 30 8 1 1", {pool});
    CY_CHECK(near(slant, 21.0F, 10.5F).at.y > 5.0F);
    CY_CHECK_LT(near(slant, 36, 18).at.y, 4.6F);

    // Over a lake it is its own.
    const Course over = course("60 15 0 4 1 1; 140 14 0 4 1 1", lakes);
    CY_CHECK_EQ(near(over, 100, 0).share, 1.0F);
}

CY_TEST_CASE("a river becomes the sea where its bed is under it") {
    const char* const points = "0 8 0 6 1 1; 80 0.3 0 6 1 1; 120 -1 0 8 2 1";
    const Course dry = course(points);
    CY_CHECK_NEAR(dry.back().at.y, -1.0F, 0.01F);
    const Course mouth = course(points, {}, 0.0F);
    CY_CHECK_EQ(mouth.back().share, 0.0F);
    CY_CHECK(mouth.back().at.y > 0.0F);
    CY_CHECK_LT(mouth.back().at.y, 0.03F);
    CY_CHECK_EQ(near(mouth, 50, 0).share, 1.0F);
    CY_CHECK(falls_all_the_way(mouth));
}

CY_TEST_CASE("a river that ends on dry land has no edge there") {
    const Course spring = course("0 8 0 6 1 1; 80 5 0 6 1 1");
    CY_CHECK_EQ(spring.front().share, 0.0F);
    CY_CHECK_EQ(spring.back().share, 0.0F);
    CY_CHECK_EQ(near(spring, 40, 0).share, 1.0F);
}

CY_TEST_CASE("a river's mesh lies between its banks and its pattern runs at its water's speed") {
    const AuthoredRiver steep = river("0 10 0 8 1 1; 60 10 0 8 1 1; 90 4 0 4 1 1; 150 4 0 8 1 1");
    const Course along = river_course(steep, {}, {});
    const WaterBody body = river_body(steep, along);
    CY_REQUIRE(!body.triangles.empty());
    CY_REQUIRE_EQ(body.corners.size() % along.size(), 0U);
    const usize across = body.corners.size() / along.size();
    CY_CHECK_EQ(body.triangles.size(), (along.size() - 1) * (across - 1) * 6);
    CY_REQUIRE_EQ(std::ranges::max(body.triangles), body.corners.size() - 1);
    CY_CHECK_NEAR(body.bounds.min.z, -4.0F, 0.01F);
    CY_CHECK_NEAR(body.bounds.max.z, 4.0F, 0.01F);
    CY_CHECK(body.pattern_speed > 0.9F);
    for (usize row = 0; row + 1 < along.size(); ++row) {
        const WaterCorner* here = &body.corners[row * across];
        // No water at the very edge, all of it in the middle.
        CY_CHECK_EQ(here[0].shape[3], 0.0F);
        CY_CHECK_EQ(here[across - 1].shape[3], 0.0F);
        CY_CHECK_EQ(here[across / 2].shape[3], along[row].share);
        // The time in which the pattern goes by from a station to the next is the water's.
        const f32 metres = length(along[row + 1].at - along[row].at);
        const f32 seconds = (here[across].flow[0] - here[0].flow[0]) / body.pattern_speed;
        const f32 speed = 0.5F * (along[row].speed + along[row + 1].speed);
        CY_CHECK_NEAR(seconds * speed, metres, 0.01F * metres);
    }

    // Its ripples stand still in that pattern, so that it is what runs.
    cy::sample::world::WaterView now;
    cy::sample::world::WaterView later;
    later.water_time = 7.0;
    later.seconds = 7.0F;
    const auto first = body_parameters(body, {}, now);
    const auto second = body_parameters(body, {}, later);
    CY_REQUIRE((first.has_value() && second.has_value()));
    CY_CHECK_EQ(first->sea[0], body.pattern_speed);
    for (usize train = 0; train < std::size(first->ripples); ++train) {
        CY_CHECK_EQ(first->ripples[train][2], second->ripples[train][2]);
    }
}
