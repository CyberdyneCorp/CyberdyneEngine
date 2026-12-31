// SPDX-License-Identifier: MIT
// What an authored world says about its lakes, and the water each is drawn with, without a device.
// `unit.editor_water_settings`.
#include <cy_reflect_generated_scene.h>

#include "authored_lakes.h"
#include "water_body.h"

#include "../../10-world/shaders/water_body_msl.h"
#include "../../10-world/shaders/water_body_scene_msl.h"
#include "../../10-world/shaders/water_under_msl.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/scene/serialization/resolve.h>
#include <cy/test/test.h>

#include <cmath>
#include <fstream>
#include <numbers>
#include <sstream>
#include <string>
#include <string_view>

namespace {

using namespace cy;
namespace ser = cy::scene::serialization;
using namespace cy::sample::editor_window;

constexpr const char* kSchema = R"(cyworld 1
type 1 runtime "Lake"
  field 1 bool "enabled" ""
  field 2 text "shape" ""
  field 3 float "depth_metres" ""
  field 4 float "clarity_metres" ""
  field 5 float "silt" ""
  field 6 float "ripples" ""
  field 7 float "foam" ""
  field 8 float "caustic_strength" ""
type 2 runtime "Transform"
  field 9 vec3 "translation" ""
  field 10 quat "rotation" ""
  field 11 vec3 "scale" ""
)";

/// The engine's own component types, which a world is resolved against to be placed.
struct EngineTypes {
    EngineTypes() : schema(system_allocator(MemoryDomain::Gpu)) {
        CY_REQUIRE(reflect::register_scene_types(types).has_value());
        CY_REQUIRE(ser::build_authoring_schema(types, schema).has_value());
    }
    reflect::TypeRegistry types;
    ser::AuthoringSchema schema;
};

std::vector<AuthoredLake> lakes_in(const std::string& text, bool first_away = false) {
    static const EngineTypes kEngine;
    ser::World world(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(ser::read_world(text, "lakes.cyworld", world).has_value());
    CY_REQUIRE(ser::resolve_against(world, kEngine.schema).has_value());
    if (first_away) {
        world.nodes()[0].absent = true;
    }
    return read_lakes(world);
}
std::string node(int index, const std::string& components) {
    return "node " + std::to_string(index) + " - \"test\" \"Lake\"\n" + components;
}
void check_near(Vec3 a, Vec3 b, f32 within = 1.0e-3F) {
    CY_CHECK_NEAR(a.x, b.x, within);
    CY_CHECK_NEAR(a.y, b.y, within);
    CY_CHECK_NEAR(a.z, b.z, within);
}

cy::sample::world::WaterParams drawn(const AuthoredLake& lake, const water::OceanParams& sea) {
    const auto params = body_parameters(lake_body(lake), sea, {});
    CY_REQUIRE(params.has_value());
    return *params;
}

/// How steep the ripples are, a root of the sum of their squares.
f32 steepness(const cy::sample::world::WaterParams& params) {
    f32 sum = 0.0F;
    for (const f32(&train)[4] : params.ripples) {
        const f32 slope = std::hypot(train[0], train[1]) * train[3];
        sum += slope * slope;
    }
    return std::sqrt(sum);
}

/// As much of the light as `metres` of the water let through, by colour.
Vec3 through(const water::WaterOptics& optics, f32 metres) {
    const Vec3 lost = (optics.absorption + optics.scattering) * metres;
    return {std::exp(-lost.x), std::exp(-lost.y), std::exp(-lost.z)};
}

/// The buffer that the Metal function takes its block `name` from, or -1.
template <class Metal>
int buffer_of(const Metal& code, std::string_view name) {
    const std::string_view msl(std::data(code), std::size(code));
    constexpr std::string_view kBuffer = "[[buffer(";
    const auto block = msl.rfind("constant* " + std::string(name) + "_");
    const auto bound = block == std::string_view::npos ? block : msl.find(kBuffer, block);
    return bound == std::string_view::npos ? -1 : msl[bound + kBuffer.size()] - '0';
}

}  // namespace

CY_TEST_CASE("a world has the lakes that are shown and enabled, in its order") {
    CY_CHECK(lakes_in("cyworld 1\n").empty());
    CY_CHECK(lakes_in(kSchema).empty());
    const std::string text = kSchema + node(0, "  component 1\n    field 1 true\n    field 4 3\n") +
                             node(1, "  component 1\n    field 1 false\n") +
                             node(2, "  component 2\n    field 9 1 2 3\n") +
                             node(3, "  component 1\n    field 4 5\n");
    const auto lakes = lakes_in(text);
    CY_REQUIRE_EQ(lakes.size(), 2U);
    CY_CHECK_EQ(lakes[0].clarity_metres, 3.0F);
    CY_CHECK_EQ(lakes[1].clarity_metres, 5.0F);
    CY_CHECK(lakes[0].identity != lakes[1].identity);
    const auto left = lakes_in(text, true);
    CY_REQUIRE_EQ(left.size(), 1U);
    CY_CHECK(left[0] == lakes[1]);
}

CY_TEST_CASE("the editor's saved lake is the one that is read") {
    std::ifstream file(CY_LAKE_WORLD);
    CY_REQUIRE(file.good());
    std::stringstream text;
    text << file.rdbuf();
    const auto lakes = lakes_in(text.str());
    CY_REQUIRE_EQ(lakes.size(), 1U);
    const AuthoredLake& lake = lakes[0];
    CY_CHECK(lake.ellipse);
    check_near(lake.centre, {205.0F, 40.0F, 212.0F});
    CY_CHECK_EQ(lake.half_along, 70.0F);
    CY_CHECK_EQ(lake.half_across, 50.0F);
    CY_CHECK_EQ(lake.depth_metres, 25.0F);
    CY_CHECK_EQ(lake.clarity_metres, 6.0F);
    CY_CHECK_EQ(lake.silt, 0.5F);
    CY_CHECK_EQ(lake.ripples, 0.75F);
    CY_CHECK_EQ(lake.foam, 0.25F);
    CY_CHECK_EQ(lake.caustic_strength, 1.5F);
}

CY_TEST_CASE("a lake's numbers are kept to what water can be") {
    const auto lakes = lakes_in(
        kSchema + node(0,
                       "  component 1\n    field 2 \"box\"\n    field 3 -4\n    field 4 0\n"
                       "    field 5 9\n    field 6 -1\n    field 7 7\n    field 8 50\n"
                       "  component 2\n    field 9 1 2 3\n    field 11 -8 1 0\n"));
    CY_REQUIRE_EQ(lakes.size(), 1U);
    const AuthoredLake& lake = lakes[0];
    CY_CHECK_FALSE(lake.ellipse);
    CY_CHECK_EQ(lake.depth_metres, 0.0F);
    CY_CHECK_EQ(lake.clarity_metres, 0.2F);
    CY_CHECK_EQ(lake.silt, 1.0F);
    CY_CHECK_EQ(lake.ripples, 0.0F);
    CY_CHECK_EQ(lake.foam, 1.0F);
    CY_CHECK_EQ(lake.caustic_strength, 2.0F);
    CY_CHECK_EQ(lake.half_along, 4.0F);
    CY_CHECK(lake.half_across > 0.0F);
}

CY_TEST_CASE("a lake turns about the vertical and lies level however its object stands") {
    Transform stands;
    stands.translation = {10.0F, 5.0F, -3.0F};
    stands.scale = {8.0F, 1.0F, 4.0F};
    AuthoredLake lake;
    for (const f32 tilt : {0.0F, 0.6F, 0.5F * std::numbers::pi_v<f32>}) {
        stands.rotation = Quat::from_axis_angle({0.0F, 0.0F, 1.0F}, tilt);
        lake_at(stands, lake);
        check_near(lake.along, {1.0F, 0.0F, 0.0F});
        check_near(lake.across, {0.0F, 0.0F, 1.0F});
    }
    stands.rotation = Quat::from_axis_angle({0.0F, 1.0F, 0.0F}, 0.5F * std::numbers::pi_v<f32>);
    lake_at(stands, lake);
    CY_CHECK(lake_spans(lake, {10.0F, 100.0F, 0.9F}));
    CY_CHECK_FALSE(lake_spans(lake, {13.0F, 5.0F, -3.0F}));
    lake.ellipse = true;
    CY_CHECK(lake_spans(lake, {11.9F, 5.0F, -3.0F}));
    CY_CHECK_FALSE(lake_spans(lake, {11.5F, 5.0F, 0.0F}));
    for (const bool ellipse : {false, true}) {
        lake.ellipse = ellipse;
        const WaterBody body = lake_body(lake);
        check_near(body.bounds.min, {8.0F, 5.0F, -7.0F});
        check_near(body.bounds.max, {12.0F, 5.0F, 1.0F});
        CY_CHECK_EQ(body.level, 5.0F);
        CY_CHECK_EQ(body.triangles.size(), (body.corners.size() - 2) * 3);
    }
}

CY_TEST_CASE("one sees as far through a lake as it says, and silt turns it from blue to green") {
    for (const f32 clarity : {0.5F, 8.0F, 40.0F}) {
        for (const f32 silt : {0.0F, 0.5F, 1.0F}) {
            CY_CHECK_NEAR(through(inland_optics(clarity, silt), clarity).y, 0.05F, 1.0e-4F);
        }
    }
    const Vec3 clear = through(inland_optics(8.0F, 0.0F), 4.0F);
    const Vec3 silty = through(inland_optics(8.0F, 1.0F), 4.0F);
    // Red goes first in either, and blue does only where there is silt.
    CY_CHECK_LT(clear.x, clear.y);
    CY_CHECK_LT(clear.y, clear.z);
    CY_CHECK_LT(silty.z, silty.y);
}

CY_TEST_CASE("a lake has the wind's ripples, more on more water, and none in still air") {
    AuthoredLake lake;
    const water::OceanParams usual = inland_sea({}, 40.0F);
    const f32 breeze = steepness(drawn(lake, usual));
    CY_CHECK(breeze > 0.01F);
    CY_CHECK_LT(breeze, 0.5F);

    AuthoredWindSettings wind;
    wind.authored = true;
    wind.speed_mps = 0.0F;
    CY_CHECK_LT(steepness(drawn(lake, inland_sea(wind, 40.0F))), 1.0e-3F);
    wind.speed_mps = 14.0F;
    CY_CHECK(steepness(drawn(lake, inland_sea(wind, 40.0F))) > breeze * 1.2F);

    lake.ripples = 0.0F;
    CY_CHECK_EQ(steepness(drawn(lake, usual)), 0.0F);
    lake.ripples = 0.5F;
    CY_CHECK_NEAR(steepness(drawn(lake, usual)), breeze * 0.5F, breeze * 0.01F);
}

CY_TEST_CASE("no ripple of a lake stands out of the others") {
    const cy::sample::world::WaterParams params = drawn({}, inland_sea({}, 40.0F));
    f32 steepest = 0.0F;
    for (const f32(&train)[4] : params.ripples) {
        steepest = std::fmax(steepest, std::hypot(train[0], train[1]) * train[3]);
    }
    // In the spectrum's own it has 0.32, and a lake is a lattice.
    CY_CHECK_LT(steepest / steepness(params), 0.27F);
}

CY_TEST_CASE("the waters' shaders have on Metal the buffers that the engine binds them at") {
    using namespace cy::sample::world;
    // A set is one buffer, by its number, and what is pushed comes after the last.
    CY_CHECK_EQ(buffer_of(kLakeFragmentMsl, "cloudShadow"), 0);
    CY_CHECK_EQ(buffer_of(kLakeFragmentMsl, "water"), 1);
    CY_CHECK_EQ(buffer_of(kLakeFragmentMsl, "push"), 2);
    CY_CHECK_EQ(buffer_of(kRiverFragmentMsl, "cloudShadow"), 0);
    CY_CHECK_EQ(buffer_of(kRiverFragmentMsl, "water"), 1);
    CY_CHECK_EQ(buffer_of(kRiverFragmentMsl, "push"), 2);
    CY_CHECK_EQ(buffer_of(kMediumFragmentMsl, "cloudShadow"), 0);
    CY_CHECK_EQ(buffer_of(kMediumFragmentMsl, "water"), 1);
    CY_CHECK_EQ(buffer_of(kMediumFragmentMsl, "push"), 2);
    CY_CHECK_EQ(buffer_of(kUndersideFragmentMsl, "cloudShadow"), 0);
    CY_CHECK_EQ(buffer_of(kUndersideFragmentMsl, "water"), 1);
    CY_CHECK_EQ(buffer_of(kUndersideFragmentMsl, "push"), 2);
    CY_CHECK_EQ(buffer_of(kUndersideVertexMsl, "push"), 2);
    CY_CHECK_EQ(buffer_of(kBodyVertexMsl, "push"), 2);
    CY_CHECK_EQ(buffer_of(kCopyFragmentMsl, "scene"), 0);
    CY_CHECK_EQ(buffer_of(kUnmovedFragmentMsl, "scene"), 0);
}
