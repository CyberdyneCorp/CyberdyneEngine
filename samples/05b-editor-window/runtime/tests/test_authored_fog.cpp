// SPDX-License-Identifier: MIT
// What an authored world says about its fog, read without a device. `unit.editor_fog_settings`.
#include "authored_fog.h"
#include "authored_wind.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/resolve.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <cmath>
#include <fstream>
#include <sstream>
#include <string>

namespace {

using namespace cy;
namespace fog = cy::rendering::fog;
namespace ser = cy::scene::serialization;
using namespace cy::sample::editor_window;

constexpr const char* kSchema = R"(cyworld 1
type 1 runtime "VolumetricFog"
  field 1 bool "enabled" ""
  field 2 float "visibility_metres" ""
  field 3 float "falloff_height_metres" ""
  field 4 float "albedo.r" ""
  field 5 float "anisotropy" ""
  field 6 float "max_distance_metres" ""
  field 7 text "quality" ""
  field 15 float "noise_strength" ""
  field 16 float "noise_scale_metres" ""
  field 17 float "noise_speed" ""
type 2 runtime "FogVolume"
  field 8 bool "enabled" ""
  field 9 text "shape" ""
  field 10 float "visibility_metres" ""
  field 11 float "edge_metres" ""
  field 18 float "noise_strength" ""
  field 19 float "noise_scale_metres" ""
  field 20 float "noise_speed" ""
type 3 runtime "Transform"
  field 12 quat "rotation" ""
  field 13 vec3 "translation" ""
  field 14 vec3 "scale" ""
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

AuthoredFogSettings settings_in(const std::string& text) {
    static const EngineTypes kEngine;
    ser::World world(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(ser::read_world(text, "fog.cyworld", world).has_value());
    CY_REQUIRE(ser::resolve_against(world, kEngine.schema).has_value());
    return read_fog(world);
}

AuthoredFogSettings settings_of(const std::string& nodes) {
    return settings_in(std::string(kSchema) + nodes);
}

std::string volume_node(u32 ordinal, const char* shape, const std::string& at,
                        const char* scale = "2 4 6", const char* rotation = "0 0 0 1") {
    return "node " + std::to_string(ordinal) + " - \"test\" \"Mist\"\n  component 2\n    field 8 " +
           "true\n    field 9 \"" + shape + "\"\n    field 10 10\n    field 11 0.5\n" +
           "  component 3\n    field 12 " + rotation + "\n    field 13 " + at + "\n    field 14 " +
           scale + "\n";
}

void check_near(Vec3 a, Vec3 b) {
    CY_CHECK_NEAR(length(a - b), 0.0F, 1.0e-4F);
}

}  // namespace

CY_TEST_CASE("a world that says nothing of fog has none") {
    CY_CHECK(!settings_of("node 0 - \"test\" \"Empty\"\n").present());
}

CY_TEST_CASE("the fog object's numbers reach the medium, held to what the medium can be") {
    const AuthoredFogSettings said = settings_of(R"(node 0 - "test" "Fog"
  component 1
    field 1 true
    field 2 100
    field 3 25
    field 4 7
    field 5 -3
    field 6 800
    field 7 "high"
)");
    CY_CHECK(said.present());
    CY_CHECK_EQ(said.height.extinction, fog::extinction_for_visibility(100.0F));
    CY_CHECK_EQ(said.height.scale_height, 25.0F);
    CY_CHECK_EQ(said.height.albedo.x, 1.0F);
    CY_CHECK_EQ(said.height.anisotropy, -0.95F);
    CY_CHECK_EQ(said.max_distance, 800.0F);
    CY_CHECK(said.quality == rendering::QualityLevel::High);
    // What the file leaves out has a value of its own.
    CY_CHECK_EQ(said.height.albedo.y, 0.95F);
}

CY_TEST_CASE(
    "fog that is off takes the local volumes with it, and a second fog does not stand in") {
    const std::string off = "node 0 - \"test\" \"Fog\"\n  component 1\n    field 1 false\n";
    const std::string on = "node 1 - \"test\" \"Fog\"\n  component 1\n    field 1 true\n";
    const std::string on_first = "node 0" + on.substr(6);
    CY_CHECK(!settings_of(off + on + volume_node(2, "box", "0 0 0")).present());
    CY_CHECK(settings_of(on_first + volume_node(1, "box", "0 0 0")).present());
}

CY_TEST_CASE("local volumes need no fog object, and stand in clear air") {
    const AuthoredFogSettings said = settings_of(volume_node(0, "sphere", "1 2 3"));
    CY_CHECK(said.present());
    CY_CHECK_EQ(said.height.extinction, 0.0F);
    CY_REQUIRE_EQ(said.volumes.size(), 1U);
    const fog::FogVolume& volume = said.volumes[0].volume;
    CY_CHECK(volume.shape == fog::FogVolumeShape::Sphere);
    CY_CHECK_EQ(volume.edge, 0.5F);
    check_near(volume.centre, Vec3{1.0F, 2.0F, 3.0F});
    check_near(volume.size, Vec3{1.0F, 2.0F, 3.0F});
}

CY_TEST_CASE("every shape fills the box its object's scale is, wherever the object is turned") {
    // A quarter turn about z: the box's own y points along the world's -x.
    const char* const turned = "0 0 0.70710678 0.70710678";
    for (const char* const shape : {"box", "sphere", "cylinder", "cone"}) {
        const AuthoredFogSettings said =
            settings_of(volume_node(0, shape, "10 0 0", "4 4 4", turned));
        CY_REQUIRE_EQ(said.volumes.size(), 1U);
        fog::FogVolume volume = said.volumes[0].volume;
        volume.edge = 0.0F;
        CY_CHECK_EQ(fog::fog_volume_coverage(volume, Vec3{10.0F, 0.0F, 0.0F}), 1.0F);
        CY_CHECK_EQ(fog::fog_volume_coverage(volume, Vec3{12.1F, 0.0F, 0.0F}), 0.0F);
        CY_CHECK_EQ(fog::fog_volume_coverage(volume, Vec3{7.9F, 0.0F, 0.0F}), 0.0F);
    }
    // The cone's wide end is where its own -y went, which is the world's +x.
    const AuthoredFogSettings cone = settings_of(volume_node(0, "cone", "10 0 0", "4 4 4", turned));
    fog::FogVolume volume = cone.volumes[0].volume;
    volume.edge = 0.0F;
    CY_CHECK_EQ(fog::fog_volume_coverage(volume, Vec3{11.8F, 1.7F, 0.0F}), 1.0F);
    CY_CHECK_EQ(fog::fog_volume_coverage(volume, Vec3{8.2F, 1.7F, 0.0F}), 0.0F);
}

CY_TEST_CASE("of more volumes than a frame takes, the nearest in view are taken") {
    std::string nodes;
    for (u32 index = 0; index < 20; ++index) {
        nodes +=
            volume_node(index, "sphere",
                        "0 0 " + std::to_string(-200 + (static_cast<i32>(index) * 10)), "2 2 2");
    }
    // Behind the eye, and so not one of them.
    nodes += volume_node(20, "sphere", "0 0 20", "2 2 2");
    const AuthoredFogSettings said = settings_of(nodes);
    fog::FogMedium medium;
    const u32 left_out =
        choose_fog_volumes(said, Vec3{0.0F, 0.0F, 5.0F}, Vec3{0.0F, 0.0F, -1.0F}, medium);
    CY_CHECK_EQ(medium.volume_count, fog::kMaxFogVolumes);
    CY_CHECK_EQ(left_out, 20U - fog::kMaxFogVolumes);
    CY_CHECK_NEAR(medium.volumes[0].centre.z, -10.0F, 1.0e-4F);
    CY_CHECK_NEAR(medium.volumes[fog::kMaxFogVolumes - 1U].centre.z, -160.0F, 1.0e-4F);
}

CY_TEST_CASE("two fogs are told apart by their numbers, and one from itself is not") {
    const auto numbers = [](const std::string& nodes) {
        std::vector<f32> out;
        settings_of(nodes).append_to(out);
        return out;
    };
    CY_CHECK(numbers(volume_node(0, "box", "0 0 0")) == numbers(volume_node(0, "box", "0 0 0")));
    CY_CHECK(numbers(volume_node(0, "box", "0 0 0")) != numbers(volume_node(0, "box", "0 1 0")));
    CY_CHECK(numbers(volume_node(0, "box", "0 0 0")) != numbers(volume_node(0, "cone", "0 0 0")));
}

CY_TEST_CASE("mist is authored on the fog and on a volume, and is off where nothing asks for it") {
    const std::string fog_node = "node 0 - \"test\" \"Fog\"\n  component 1\n    field 1 true\n";
    const AuthoredFogSettings even = settings_of(fog_node + volume_node(1, "box", "0 0 0"));
    CY_CHECK_EQ(even.height.noise.strength, 0.0F);
    CY_REQUIRE_EQ(even.volumes.size(), 1U);
    CY_CHECK_EQ(even.volumes[0].volume.noise.strength, 0.0F);
    CY_CHECK_EQ(even.noise_speed, 1.0F);
    const AuthoredFogSettings mist = settings_of(
        fog_node + "    field 15 7\n    field 16 20\n    field 17 0.5\n" +
        "node 1 - \"test\" \"Mist\"\n  component 2\n    field 8 true\n    field 18 0.4\n" +
        "    field 19 0\n    field 20 -1\n");
    CY_CHECK_EQ(mist.height.noise.strength, 1.0F);
    CY_CHECK_EQ(mist.height.noise.scale, 20.0F);
    CY_CHECK_EQ(mist.noise_speed, 0.5F);
    CY_REQUIRE_EQ(mist.volumes.size(), 1U);
    CY_CHECK_EQ(mist.volumes[0].volume.noise.strength, 0.4F);
    CY_CHECK_EQ(mist.volumes[0].volume.noise.scale, 0.25F);
    CY_CHECK_EQ(mist.volumes[0].noise_speed, -1.0F);
}

CY_TEST_CASE("the world's wind carries each mist at its own speed, and that is no edit") {
    AuthoredFogSettings mist = settings_of(
        "node 0 - \"test\" \"Fog\"\n  component 1\n    field 1 true\n    field 15 1\n"
        "    field 17 0.5\nnode 1 - \"test\" \"Mist\"\n  component 2\n    field 8 true\n"
        "    field 18 1\n    field 20 2\n");
    std::vector<f32> before;
    mist.append_to(before);
    drift_fog(mist, 4.0);
    check_near(mist.height.noise.drift, kWorldWind * 2.0F);
    CY_REQUIRE_EQ(mist.volumes.size(), 1U);
    check_near(mist.volumes[0].volume.noise.drift, kWorldWind * 8.0F);
    std::vector<f32> after;
    mist.append_to(after);
    CY_CHECK(before == after);
    // Of the time alone: the same moment is the same place.
    drift_fog(mist, 100.0);
    drift_fog(mist, 4.0);
    check_near(mist.height.noise.drift, kWorldWind * 2.0F);
    // A wind the world has set carries them as far as it has blown.
    WorldWind set;
    set.step({.authored = true, .velocity = Vec3{0.0F, 0.0F, -8.0F}}, 4.0);
    drift_fog(mist, 4.0, set);
    check_near(mist.height.noise.drift, Vec3{0.0F, 0.0F, -16.0F});
    check_near(mist.volumes[0].volume.noise.drift, Vec3{0.0F, 0.0F, -64.0F});
    // And a change of any of the three is an edit.
    AuthoredFogSettings changed = mist;
    f32* const fields[] = {&changed.noise_speed, &changed.volumes[0].volume.noise.scale,
                           &changed.volumes[0].volume.noise.strength};
    for (f32* const field : fields) {
        const f32 kept = *field;
        *field *= 0.5F;
        std::vector<f32> numbers;
        changed.append_to(numbers);
        CY_CHECK(numbers != before);
        *field = kept;
    }
}

CY_TEST_CASE("the world the editor saves is the fog it was told to make") {
    // Written by cy-editor-interface's fog_objects test, byte for byte.
    std::ifstream file(CY_FOG_WORLD, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    const AuthoredFogSettings said = settings_in(text.str());
    CY_CHECK_EQ(said.height.extinction, fog::extinction_for_visibility(150.0F));
    CY_CHECK_EQ(said.height.base_height, -2.0F);
    CY_CHECK_EQ(said.height.scale_height, 12.0F);
    CY_CHECK_EQ(said.height.albedo.z, 1.0F);
    CY_CHECK_EQ(said.height.anisotropy, 0.75F);
    CY_CHECK_EQ(said.max_distance, 300.0F);
    CY_CHECK(said.quality == rendering::QualityLevel::High);
    CY_CHECK_EQ(said.height.noise.strength, 0.75F);
    CY_CHECK_EQ(said.height.noise.scale, 16.0F);
    CY_CHECK_EQ(said.noise_speed, 0.5F);
    CY_REQUIRE_EQ(said.volumes.size(), 1U);
    CY_CHECK_EQ(said.volumes[0].volume.noise.strength, 0.5F);
    CY_CHECK_EQ(said.volumes[0].volume.noise.scale, 2.0F);
    CY_CHECK_EQ(said.volumes[0].noise_speed, 1.0F);
    const fog::FogVolume& cone = said.volumes[0].volume;
    CY_CHECK(cone.shape == fog::FogVolumeShape::Cone);
    CY_CHECK_EQ(cone.edge, 0.25F);
    CY_CHECK_EQ(cone.emission.y, 50.0F);
    check_near(cone.centre, Vec3{3.0F, 0.0F, -5.0F});
    CY_CHECK_NEAR(cone.size.x, 3.0F, 1.0e-4F);
    CY_CHECK_NEAR(cone.size.y, 8.0F, 1.0e-4F);
}

CY_TEST_CASE("a volume's outline is on its surface") {
    for (const char* const shape : {"box", "sphere", "cylinder", "cone"}) {
        const AuthoredFogSettings said =
            settings_of(volume_node(0, shape, "10 0 0", "4 6 4", "0 0.38268343 0 0.92387953"));
        fog::FogVolume volume = said.volumes[0].volume;
        volume.edge = 0.0F;
        std::vector<Vec3> ends;
        outline_fog_volume(volume, ends);
        CY_CHECK(ends.size() >= 24U);
        CY_CHECK_EQ(ends.size() % 2U, 0U);
        const Vec3 middle =
            volume.centre + (shape == std::string("cone") ? Vec3{0.0F, 0.5F, 0.0F} : Vec3{});
        for (const Vec3 end : ends) {
            CY_CHECK_EQ(fog::fog_volume_coverage(volume, middle + ((end - middle) * 0.98F)), 1.0F);
            CY_CHECK_EQ(fog::fog_volume_coverage(volume, middle + ((end - middle) * 1.02F)), 0.0F);
        }
    }
}
