// SPDX-License-Identifier: MIT
// Whether an eye is in a water, and how much of its picture begins there, without a device.
// `unit.editor_water_settings`.
#include "authored_lakes.h"
#include "under_water.h"
#include "water_body.h"

#include <cy/core/math/transform.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

namespace {

using namespace cy;
using namespace cy::sample::editor_window;

constexpr f32 kFov = 1.0F;
constexpr f32 kWide = 16.0F / 9.0F;
constexpr f32 kNear = 0.1F;

Glass glass_towards(Vec3 forward) {
    return glass_of(look_at(Vec3{}, normalize(forward), Vec3{0.0F, 1.0F, 0.0F}), kFov, kWide,
                    kNear);
}

/// A lake of 20 by 20 metres about the origin, its water at `level` and `depth` deep.
WaterBody lake(f32 level, f32 depth) {
    AuthoredLake lake;
    Transform stands;
    stands.translation = {0.0F, level, 0.0F};
    stands.scale = {20.0F, 1.0F, 20.0F};
    lake_at(stands, lake);
    lake.depth_metres = depth;
    return lake_body(lake);
}

/// What there has to be for the case to go on.
template <class T>
T had(const std::optional<T>& found) {
    CY_REQUIRE(found.has_value());
    return found.value_or(T{});
}

struct Spark {
    f32 position[3];
    f32 color[4];
};

}  // namespace

CY_TEST_CASE("a triangle's surface is known where it is, and nowhere beside it") {
    const Vec3 a{0.0F, 1.0F, 0.0F};
    const Vec3 b{4.0F, 3.0F, 0.0F};
    const Vec3 c{0.0F, 0.0F, 4.0F};
    // Whichever way round it is.
    for (const auto& found :
         {triangle_there(a, b, c, 1.0F, 1.0F), triangle_there(a, c, b, 1.0F, 1.0F)}) {
        const SurfaceThere there = had(found);
        CY_CHECK_NEAR(there.height, 1.25F, 1.0e-5F);
        CY_CHECK_NEAR(there.along_x, 0.5F, 1.0e-5F);
        CY_CHECK_NEAR(there.along_z, -0.25F, 1.0e-5F);
        CY_CHECK_NEAR(there.over({2.0F, 0.0F, 0.0F}), 2.25F, 1.0e-5F);
    }
    CY_CHECK_FALSE(triangle_there(a, b, c, 3.0F, 3.0F).has_value());
    CY_CHECK_FALSE(triangle_there(a, b, c, -0.1F, 1.0F).has_value());
    // On its edge, or it would be a crack.
    CY_CHECK(triangle_there(a, b, c, 2.0F, 2.0F).has_value());
    CY_CHECK(triangle_there(a, b, c, 2.0F, 0.0F).has_value());
    CY_CHECK(triangle_there(a, b, c, 0.0F, 2.0F).has_value());
    CY_CHECK_FALSE(triangle_there(a, b, {8.0F, 5.0F, 0.0F}, 1.0F, 0.0F).has_value());
}

CY_TEST_CASE("the glass is the near plane before the eye, as wide and as high as the picture") {
    const Glass glass = glass_towards({0.0F, 0.0F, -1.0F});
    const f32 up = kNear * std::tan(kFov * 0.5F);
    CY_CHECK_NEAR(glass[0].x, -up * kWide, 1.0e-5F);
    CY_CHECK_NEAR(glass[0].y, -up, 1.0e-5F);
    CY_CHECK_NEAR(glass[3].x, up * kWide, 1.0e-5F);
    CY_CHECK_NEAR(glass[3].y, up, 1.0e-5F);
    for (const Vec3 corner : glass) {
        CY_CHECK_NEAR(corner.z, -kNear, 1.0e-5F);
        CY_CHECK_NEAR(reach_of(glass), length(corner), 1.0e-5F);
    }
    for (const Vec3 corner : glass_towards({1.0F, 0.0F, 0.0F})) {
        CY_CHECK_NEAR(corner.x, kNear, 1.0e-5F);
    }
}

CY_TEST_CASE("a picture is sunk in part for as long as any of it may be over the water") {
    const Glass level = glass_towards({0.0F, 0.0F, -1.0F});
    CY_CHECK(how_sunk({.height = 1.0F}, level) == Sunk::Wholly);
    CY_CHECK(how_sunk({.height = 0.0F}, level) == Sunk::Partly);
    CY_CHECK(how_sunk({.height = -1.0F}, level) == Sunk::Not);
    // Neither is taken for certain where the surface is about at the edge of the glass.
    const f32 up = kNear * std::tan(kFov * 0.5F);
    CY_CHECK(how_sunk({.height = up + 0.01F}, level) == Sunk::Partly);
    CY_CHECK(how_sunk({.height = -up - 0.01F}, level) == Sunk::Partly);
    // Down, the glass is lower than the eye, and up it is higher.
    CY_CHECK(how_sunk({.height = -0.03F}, glass_towards({0.0F, -1.0F, -0.01F})) == Sunk::Wholly);
    CY_CHECK(how_sunk({.height = 0.03F}, glass_towards({0.0F, 1.0F, -0.01F})) == Sunk::Not);
}

CY_TEST_CASE(
    "a wave beside the eye that does not cover the glass leaves the picture sunk in part") {
    const Glass glass = glass_towards({0.0F, 0.0F, -1.0F});
    SurfaceNear about;
    CY_CHECK(how_sunk(about, glass) == Sunk::Not);
    keep_near({-1.0F, 1.0F, -0.05F}, {1.0F, 1.0F, -0.05F}, {0.0F, 1.0F, 2.0F}, 0.2F, about);
    CY_CHECK(how_sunk(about, glass) == Sunk::Wholly);
    SurfaceNear steep = about;
    keep_near({-1.0F, 1.0F, -0.05F}, {1.0F, 1.0F, -0.05F}, {0.0F, -60.0F, -2.0F}, 0.2F, steep);
    CY_CHECK(how_sunk(steep, glass) == Sunk::Partly);
    // However many there are of them, as about the middle of a round lake.
    for (usize more = 0; more < 2 * kMostNear; ++more) {
        keep_near({-1.0F, 1.0F, -0.05F}, {1.0F, 1.0F, -0.05F}, {0.0F, 1.0F, 2.0F}, 0.2F, about);
    }
    CY_CHECK(how_sunk(about, glass) == Sunk::Wholly);
    keep_near({-1.0F, 1.0F, -0.05F}, {1.0F, 1.0F, -0.05F}, {0.0F, -60.0F, -2.0F}, 0.2F, about);
    CY_CHECK(how_sunk(about, glass) == Sunk::Partly);
}

CY_TEST_CASE("an eye is in the water that it is under, no deeper than that is") {
    const std::vector<WaterBody> one{lake(5.0F, 3.0F)};
    const Glass glass = glass_towards({0.0F, 0.0F, -1.0F});
    const WaterAround in = had(water_around(one, {1.0F, 3.5F, 2.0F}, glass));
    CY_CHECK(in.sunk == Sunk::Wholly);
    CY_CHECK_NEAR(in.surface.height, 1.5F, 1.0e-4F);
    CY_CHECK_FALSE(in.about.empty());
    CY_CHECK_FALSE(water_around(one, {1.0F, 5.5F, 2.0F}, glass).has_value());
    CY_CHECK_FALSE(water_around(one, {1.0F, 1.9F, 2.0F}, glass).has_value());
    CY_CHECK_FALSE(water_around(one, {11.0F, 3.5F, 2.0F}, glass).has_value());
    const WaterAround half = had(water_around(one, {1.0F, 5.01F, 2.0F}, glass));
    CY_CHECK(half.sunk == Sunk::Partly);
}

CY_TEST_CASE("of the waters over an eye it is in the highest") {
    const Glass glass = glass_towards({0.0F, 0.0F, -1.0F});
    for (const bool first : {false, true}) {
        std::vector<WaterBody> two{lake(first ? 5.0F : 4.0F, 9.0F),
                                   lake(first ? 4.0F : 5.0F, 9.0F)};
        const WaterAround in = had(water_around(two, {0.5F, 1.0F, 0.5F}, glass));
        CY_CHECK_EQ(in.body, first ? 0U : 1U);
    }
}

CY_TEST_CASE("an eye goes little by little from a river into the lake that it becomes") {
    AuthoredLake clear;
    clear.ellipse = true;
    clear.centre = {100.0F, 5.0F, 0.0F};
    clear.half_along = clear.half_across = 40.0F;
    clear.clarity_metres = 30.0F;
    AuthoredRiver murky;
    murky.clarity_metres = 0.5F;
    murky.points = river_points("50 6 0 4 1 1; 62 5 0 4 1 1; 76 5 0 4 1 1");
    const std::vector<RiverStation> course = river_course(murky, {clear}, {});
    const std::vector<WaterBody> both{lake_body(clear), river_body(murky, course)};
    const Glass glass = glass_towards({1.0F, 0.0F, 0.0F});

    // From where the river comes into the lake, its loss of light goes down to the lake's.
    f32 lost = both[1].optics.absorption.y;
    f32 most = 0.0F;
    bool left = false;
    for (int step = 0; step < 28; ++step) {
        const f32 x = 61.0F + (static_cast<f32>(step) * 0.5F);
        const WaterAround in = had(water_around(both, {x, 4.0F, 0.0F}, glass));
        CY_CHECK_LE(in.optics.absorption.y, lost + 1.0e-5F);
        most = std::max(most, lost - in.optics.absorption.y);
        lost = in.optics.absorption.y;
        // Once in the lake it stays in it.
        CY_CHECK((in.body == 0U || !left));
        left = in.body == 0U;
    }
    CY_CHECK(left);
    CY_CHECK_LT(most, both[1].optics.absorption.y * 0.1F);
    // Where nothing of the river is left it is the lake alone, across all of its bed.
    for (const f32 z : {0.0F, 1.9F, 2.1F}) {
        const WaterAround in = had(water_around(both, {72.0F, 4.0F, z}, glass));
        CY_CHECK_EQ(in.body, 0U);
        CY_CHECK_FALSE(in.mixed);
        CY_CHECK(in.optics.absorption == both[0].optics.absorption);
    }
    // And by itself it is no water there.
    CY_CHECK_FALSE(water_around({both[1]}, {72.0F, 4.0F, 0.0F}, glass).has_value());
    CY_CHECK_EQ(share_at(both[1], {57.0F, 0.0F, 0.0F}), 1.0F);
}

CY_TEST_CASE("only the triangles about the eye are kept, and no more than there is room for") {
    SurfaceNear about;
    keep_near({-1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, -1.0F}, {0.0F, 0.0F, 2.0F}, 0.1F, about);
    CY_CHECK_EQ(about.corners.size(), 3U);
    CY_CHECK(about.there.has_value());
    keep_near({5.0F, 0.0F, 5.0F}, {6.0F, 0.0F, 5.0F}, {5.0F, 0.0F, 6.0F}, 0.1F, about);
    CY_CHECK_EQ(about.corners.size(), 3U);
    for (usize more = 0; more < 2 * kMostNear; ++more) {
        keep_near({-1.0F, 9.0F, -1.0F}, {1.0F, 9.0F, -1.0F}, {0.0F, 9.0F, 2.0F}, 0.1F, about);
    }
    CY_CHECK_EQ(about.corners.size(), kMostNear * 3);
    CY_CHECK_NEAR(had(about.there).height, 0.0F, 1.0e-5F);
}

CY_TEST_CASE("less comes through more water, and of what is over it no more is lost than in it") {
    const water::WaterOptics optics = inland_optics(8.0F, 0.0F);
    const SurfaceThere surface{.height = 2.0F};
    const Vec3 close = seen_through_water(optics, surface, surface, {0.0F, 0.0F, -2.0F});
    const Vec3 distant = seen_through_water(optics, surface, surface, {0.0F, 0.0F, -8.0F});
    CY_CHECK_NEAR(distant.y, 0.05F, 1.0e-4F);  // As far as one sees.
    CY_CHECK_LT(distant.y, close.y);
    CY_CHECK_LT(distant.x, distant.z);  // Red goes first.
    const Vec3 up = seen_through_water(optics, surface, surface, {0.0F, 2.0F, 0.0F});
    const Vec3 over = seen_through_water(optics, surface, surface, {0.0F, 50.0F, 0.0F});
    CY_CHECK_NEAR(over.y, up.y, 1.0e-4F);
    CY_CHECK_EQ(seen_through_water(optics, {.height = -1.0F}, surface, {0.0F, -5.0F, 0.0F}).y,
                1.0F);
    const Vec3 loss = loss_with_depth(optics);
    CY_CHECK(loss.x > loss.y);
    CY_CHECK_LT(loss.y, (optics.absorption + optics.scattering).y);
}

CY_TEST_CASE("particles in the water lose colour and cover less, and those by the eye do not") {
    InWater in;
    in.optics = inland_optics(8.0F, 0.0F);
    in.surface.height = 5.0F;
    in.beyond = in.surface;
    std::vector<Spark> sparks{{{0.0F, 0.0F, 0.0F}, {2.0F, 2.0F, 2.0F, 0.5F}},
                              {{0.0F, 0.0F, -4.0F}, {2.0F, 2.0F, 2.0F, 0.5F}}};
    sink_particles(in, Span<Spark>(sparks.data(), sparks.size()));
    CY_CHECK_EQ(sparks[0].color[0], 2.0F);
    CY_CHECK_EQ(sparks[0].color[3], 0.5F);
    const Vec3 left = seen_through_water(in.optics, in.surface, in.beyond, {0.0F, 0.0F, -4.0F});
    // What the blend adds is the colour by the cover.
    CY_CHECK_NEAR(sparks[1].color[0] * sparks[1].color[3], left.x, 1.0e-4F);
    CY_CHECK_NEAR(sparks[1].color[2] * sparks[1].color[3], left.z, 1.0e-4F);
    CY_CHECK_LT(sparks[1].color[3], 0.5F);
}

CY_TEST_CASE("a particle is in the sea by the sea's level and the eye by its waves") {
    InWater in;
    in.ocean = true;
    in.optics = inland_optics(8.0F, 0.0F);
    const auto shown = [&in](Vec3 at) {
        Spark spark{{at.x, at.y, at.z}, {1.0F, 1.0F, 1.0F, 1.0F}};
        sink_particles(in, Span<Spark>(&spark, 1));
        return spark.color[3];
    };
    // In a trough under the sea's level one is dry.
    in.beyond.height = 1.0F;
    in.surface.height = -0.2F;
    CY_CHECK_EQ(shown({0.0F, 0.0F, -9.0F}), 1.0F);
    // In a crest over it one is not, and what flies over the level is seen through that crest.
    in.beyond.height = -1.0F;
    in.surface = {.height = 0.5F, .along_x = 0.3F, .along_z = -0.3F};
    CY_CHECK_LT(shown({0.0F, -3.0F, -9.0F}), 0.5F);
    CY_CHECK(shown({0.0F, 2.0F, -9.0F}) > shown({0.0F, -3.0F, -9.0F}) * 2.0F);
}
