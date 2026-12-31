// SPDX-License-Identifier: MIT
// What an authored world says of its effects, read without a device. `unit.editor_effect_settings`.
#include "authored_effects.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/resolve.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace cy;
using namespace cy::sample::effects;
namespace ser = cy::scene::serialization;

constexpr const char* kSchema = R"(cyworld 1
type 1 runtime "AmbientOcclusion"
  field 1 bool "enabled" ""
  field 2 float "radius" ""
  field 3 float "strength" ""
type 2 runtime "ContactShadows"
  field 4 bool "enabled" ""
  field 5 float "length" ""
  field 6 float "strength" ""
type 3 runtime "Transform"
  field 7 quat "rotation" ""
  field 8 vec3 "translation" ""
  field 9 vec3 "scale" ""
type 4 runtime "Decal"
  field 10 bool "enabled" ""
  field 11 float "opacity" ""
  field 12 float "fade_angle" ""
  field 13 float "distance_metres" ""
  field 14 int "order" ""
  field 15 bool "on_characters" ""
type 5 runtime "ColourGrading"
  field 16 bool "enabled" ""
  field 17 float "warmth" ""
  field 18 float "contrast" ""
  field 19 float "gamma.g" ""
  field 20 text "look" ""
  field 21 float "vignette" ""
  field 22 float "grain" ""
type 6 runtime "Upscaling"
  field 23 bool "enabled" ""
  field 24 float "scale" ""
  field 25 float "sharpness" ""
)";

template <class Read>
auto read_text(const std::string& text, const Read& read) {
    ser::World world(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(ser::read_world(text, "effects.cyworld", world).has_value());
    reflect::TypeRegistry registry;
    CY_REQUIRE(reflect::register_scene_types(registry).has_value());
    ser::AuthoringSchema schema(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(ser::build_authoring_schema(registry, schema).has_value());
    CY_REQUIRE(ser::resolve_against(world, schema).has_value());
    return read(world);
}
/// What `read` finds in a world with one component of these fields.
template <class Read>
auto read_one(u32 component, const std::string& fields, const Read& read) {
    return read_text(std::string(kSchema) + "node 0 - \"test\" \"Effect\"\n  component " +
                         std::to_string(component) + "\n" + fields,
                     read);
}
std::string saved_world() {
    std::ifstream file(CY_EFFECTS_WORLD);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

}  // namespace

CY_TEST_CASE("a world without an effect, or with one that does nothing, has none") {
    CY_CHECK_FALSE(read_text(kSchema, read_occlusion).authored);
    CY_CHECK_FALSE(read_one(1, "    field 1 false\n", read_occlusion).authored);
    CY_CHECK_FALSE(read_one(1, "    field 3 0\n", read_occlusion).authored);
    CY_CHECK(read_one(1, "", read_occlusion).authored);
    CY_CHECK_FALSE(read_text(kSchema, read_contact).authored);
    CY_CHECK_FALSE(read_one(2, "    field 4 false\n", read_contact).authored);
    CY_CHECK_FALSE(read_one(2, "    field 6 0\n", read_contact).authored);
    CY_CHECK(read_one(2, "", read_contact).authored);
}

CY_TEST_CASE("the world the editor saved is read as it was set") {
    const AuthoredOcclusionSettings occlusion = read_text(saved_world(), read_occlusion);
    CY_CHECK(occlusion.authored);
    CY_CHECK_EQ(occlusion.radius, 0.75F);
    CY_CHECK_EQ(occlusion.strength, 1.5F);
    const AuthoredContactSettings contact = read_text(saved_world(), read_contact);
    CY_CHECK(contact.authored);
    CY_CHECK_EQ(contact.length, 0.25F);
    CY_CHECK_EQ(contact.strength, 0.5F);
}

CY_TEST_CASE("a decal is the box of its object, painted along its own down") {
    // The saved one lies on the ground: two metres by two, half a metre above it and below.
    const auto saved = read_text(saved_world(), read_decals);
    CY_REQUIRE_EQ(saved.size(), 1U);
    CY_CHECK(saved[0].shown);
    CY_CHECK(saved[0].image.is_nil());
    CY_CHECK_EQ(saved[0].paint.albedo.x, 0.5F);
    CY_CHECK_EQ(saved[0].paint.albedo.y, 0.25F);
    CY_CHECK_EQ(saved[0].paint.albedo.z, 0.125F);
    CY_CHECK_EQ(saved[0].paint.roughness, 0.5F);
    CY_CHECK_EQ(saved[0].placed.weights.albedo, 0.75F);
    CY_CHECK_NEAR(saved[0].placed.fade_angle_radians, 0.7854F, 1.0e-3F);
    CY_CHECK_EQ(saved[0].placed.fade_start, 45.0F);
    CY_CHECK_EQ(saved[0].placed.fade_end, 60.0F);
    CY_CHECK_EQ(saved[0].placed.channels, kDecalReceiver);
    CY_CHECK_EQ(saved[0].placed.half_extent.x, 1.0F);
    CY_CHECK_EQ(saved[0].placed.half_extent.y, 1.0F);
    CY_CHECK_EQ(saved[0].placed.half_extent.z, 0.5F);
    CY_CHECK_EQ(saved[0].placed.axis_z.y, 1.0F);
    CY_CHECK_EQ(saved[0].placed.axis_y.z, 1.0F);

    std::vector<Vec3> ends;
    outline_decal(saved[0], ends);
    CY_CHECK_EQ(ends.size(), 30U);
    f32 top = 0.0F;
    f32 side = 0.0F;
    for (const Vec3& end : ends) {
        top = math::max(top, end.y);
        side = math::max(side, end.x);
    }
    CY_CHECK_EQ(top, 0.5F);
    CY_CHECK_EQ(side, 1.0F);
}

CY_TEST_CASE("a decal that is off is still a look for a game, and one below another is placed") {
    const std::string world = std::string(kSchema) + R"(node 0 - "test" "Parent"
  component 3
    field 7 0 0 0 1
    field 8 10 0 0
    field 9 2 2 2
node 1 0 "test" "Off"
  component 3
    field 7 0 0 0 1
    field 8 1 0 0
    field 9 1 1 3
  component 4
    field 10 false
node 2 - "test" "Clear"
  component 4
    field 11 0
node 3 - "test" "On"
  component 4
    field 12 500
    field 13 0
    field 14 -7
    field 15 true
)";
    const auto decals = read_text(world, read_decals);
    CY_REQUIRE_EQ(decals.size(), 3U);
    CY_CHECK_FALSE(decals[0].shown);
    CY_CHECK_EQ(decals[0].placed.center.x, 12.0F);
    CY_CHECK_EQ(decals[0].placed.half_extent.y, 3.0F);
    CY_CHECK_FALSE(decals[1].shown);
    CY_CHECK(decals[2].shown);
    CY_CHECK_EQ(decals[2].placed.sort_order, -7);
    CY_CHECK_EQ(decals[2].placed.channels, rendering::kAllChannels);
    CY_CHECK_NEAR(decals[2].placed.fade_angle_radians, 1.5533F, 1.0e-3F);
    CY_CHECK_EQ(decals[2].placed.fade_end, 1.0F);
}

CY_TEST_CASE("numbers that cannot be are held to what can") {
    const AuthoredOcclusionSettings wide =
        read_one(1, "    field 2 900\n    field 3 90\n", read_occlusion);
    CY_CHECK_EQ(wide.radius, 10.0F);
    CY_CHECK_EQ(wide.strength, 4.0F);
    CY_CHECK_EQ(read_one(1, "    field 2 -1\n", read_occlusion).radius, 0.05F);
    const AuthoredContactSettings far =
        read_one(2, "    field 5 50\n    field 6 5\n", read_contact);
    CY_CHECK_EQ(far.length, 2.0F);
    CY_CHECK_EQ(far.strength, 1.0F);
    CY_CHECK_EQ(read_one(2, "    field 5 0\n", read_contact).length, 0.01F);
}

CY_TEST_CASE("a contact shadow goes out with the distance and spares a leaf lit from behind") {
    AuthoredContactSettings settings;
    settings.length = 0.5F;
    settings.strength = 0.25F;
    const auto trace = settings.trace();
    CY_CHECK_EQ(trace.length, 0.5F);
    CY_CHECK_EQ(trace.strength, 0.25F);
    CY_CHECK_GT(trace.distance_fade, 0.0F);
    CY_CHECK(trace.skip_seen_from_behind);
}

CY_TEST_CASE("under GI occlusion looks no farther than a cell of it, which it cannot see into") {
    AuthoredOcclusionSettings settings;
    settings.radius = 2.0F;
    CY_CHECK_EQ(settings.radius_under_gi(0.0F), 2.0F);
    CY_CHECK_EQ(settings.radius_under_gi(0.25F), 0.25F);
    settings.radius = 0.1F;
    CY_CHECK_EQ(settings.radius_under_gi(0.25F), 0.1F);
}

CY_TEST_CASE("an effect takes the highest free slot below the frame's own, or none") {
    using rendering::pipeline::kMaterialTextureSlots;
    using rendering::pipeline::MaterialTextureSlot;
    std::vector<MaterialTextureSlot> table(kMaterialTextureSlots);
    constexpr rhi::BindlessIndex kFirst = kMaterialTextureSlots - kNamedFrameSlots - 1U;
    table[0].slot = kFirst;
    FrameSlots slots(Span<MaterialTextureSlot>(table.data(), table.size()), 1);
    CY_CHECK_EQ(slots.put({}), kFirst - 1U);
    CY_CHECK_EQ(slots.put({}), kFirst - 2U);
    CY_CHECK_EQ(slots.bound(), 3U);
    FrameSlots full(Span<MaterialTextureSlot>(table.data(), 3), 3);
    CY_CHECK_EQ(full.put({}), rendering::pipeline::kNoMaterialTexture);
}

CY_TEST_CASE("a world's colours are read as they were set, and held to what can be") {
    const AuthoredGradeSettings saved = read_text(saved_world(), read_grade);
    CY_CHECK(saved.grades());
    CY_CHECK_EQ(saved.controls.temperature, 6500.0F * 0.75F);
    CY_CHECK_EQ(saved.controls.tint, -0.125F);
    CY_CHECK_EQ(saved.controls.contrast, 1.25F);
    CY_CHECK_EQ(saved.controls.saturation, 0.75F);
    CY_CHECK_EQ(saved.controls.lift.z, 0.0625F);
    CY_CHECK_EQ(saved.controls.gamma.y, 1.5F);
    CY_CHECK_EQ(saved.controls.gain.x, 1.125F);
    CY_CHECK_EQ(saved.film.vignette, 0.5F);
    CY_CHECK_EQ(saved.film.vignette_start, 0.25F);
    CY_CHECK_EQ(saved.film.grain, 0.08F);

    for (const char* nothing : {"", "    field 16 false\n    field 17 1\n    field 22 1\n"}) {
        const AuthoredGradeSettings none = read_one(5, nothing, read_grade);
        CY_CHECK_FALSE(none.grades());
        CY_CHECK_FALSE(none.has_film());
    }
    const AuthoredGradeSettings wide = read_one(
        5, "    field 17 9\n    field 18 -1\n    field 19 0\n    field 21 7\n    field 22 7\n",
        read_grade);
    CY_CHECK_EQ(wide.controls.temperature, 0.0F);
    CY_CHECK_EQ(wide.controls.contrast, 0.0F);
    CY_CHECK_EQ(wide.controls.gamma.y, 0.2F);
    CY_CHECK_EQ(wide.film.vignette, 1.0F);
    CY_CHECK_EQ(wide.film.grain, 0.16F);
}

CY_TEST_CASE("a look is a file inside the project") {
    CY_CHECK(is_look_path("looks/day.cygrade"));
    CY_CHECK(is_look_path("day.cube"));
    for (const char* path :
         {"", "/looks/day.cube", "../day.cube", "looks/../../day.cube", "C:/day.cube", "day.png"}) {
        CY_CHECK_FALSE(is_look_path(path));
    }
}

CY_TEST_CASE("the table that a look names is a file inside the project too") {
    CY_CHECK_EQ(table_of_look("looks/day.cygrade", "cold.cube"), std::string("looks/cold.cube"));
    CY_CHECK_EQ(table_of_look("looks/day.cygrade", "../cold.cube"), std::string("cold.cube"));
    CY_CHECK_EQ(table_of_look("day.cygrade", "tables/cold.cube"), std::string("tables/cold.cube"));
    for (const char* cube : {"../../cold.cube", "/cold.cube", "C:/cold.cube", "..\\cold.cube"}) {
        CY_CHECK_EQ(table_of_look("looks/day.cygrade", cube), std::string());
    }
}

CY_TEST_CASE("an image that is no asset's identity is not read as no image") {
    const std::string schema =
        std::string(kSchema) + "type 7 runtime \"Decal\"\n" + "  field 26 text \"image\" \"\"\n";
    const auto image = [&schema](const std::string& value) {
        const auto decals = read_text(schema + "node 0 - \"test\" \"Decal\"\n  component 7\n" +
                                          "    field 26 \"" + value + "\"\n",
                                      read_decals);
        CY_REQUIRE_EQ(decals.size(), 1U);
        return decals[0];
    };
    CY_CHECK_FALSE(image("").image_unknown);
    CY_CHECK_FALSE(image("00112233445566778899aabbccddeeff").image_unknown);
    CY_CHECK(image("images/poster.png").image_unknown);
    CY_CHECK(image("images/poster.png").image.is_nil());
}

CY_TEST_CASE("the table of a world's colours is baked when they change and not in each frame") {
    AuthoredGrade grade(system_allocator(MemoryDomain::Gpu));
    const auto show = [&grade](const std::string& fields) {
        read_one(5, fields, [&grade](const ser::World& world) {
            grade.read(world);
            return 0;
        });
        CY_REQUIRE(grade.prepare("no-such-project").has_value());
    };
    show("");
    CY_CHECK_FALSE(grade.wanted());
    CY_CHECK_EQ(grade.revision(), 0U);
    show("    field 21 0.5\n");
    CY_CHECK(grade.wanted());
    CY_CHECK_FALSE(grade.graded());
    CY_CHECK_EQ(grade.revision(), 0U);
    // A look that is not there is said, once read, and leaves the picture as it was.
    show("    field 20 \"looks/day.cygrade\"\n");
    CY_CHECK_FALSE(grade.wanted());
    CY_CHECK(grade.problem() != nullptr);
    show("");
    CY_CHECK(grade.problem() == nullptr);
}

CY_TEST_CASE("the grain is another 24 times a second, and the same at the same moment") {
    AuthoredGrade grade(system_allocator(MemoryDomain::Gpu));
    CY_CHECK_EQ(grade.film_at(0.0F).picture, 0U);
    CY_CHECK_EQ(grade.film_at(0.04F).picture, 0U);
    CY_CHECK_EQ(grade.film_at(0.05F).picture, 1U);
    CY_CHECK_EQ(grade.film_at(10.0F).picture, 240U);
    CY_CHECK_EQ(grade.film_at(-5.0F).picture, 0U);
}

CY_TEST_CASE("a world's upscaling is read as it was set, and a player's choice goes before it") {
    const AuthoredUpscaleSettings saved = read_text(saved_world(), read_upscale);
    CY_CHECK_EQ(saved.scale, 0.625F);
    CY_CHECK_EQ(saved.sharpness, 0.75F);
    CY_CHECK_EQ(read_text(kSchema, read_upscale).scale, 1.0F);
    CY_CHECK_EQ(read_one(6, "    field 23 false\n    field 24 0.5\n", read_upscale).scale, 1.0F);
    const auto wide = read_one(6, "    field 24 0.1\n    field 25 9\n", read_upscale);
    CY_CHECK_EQ(wide.scale, kLeastScale);
    CY_CHECK_EQ(wide.sharpness, 1.0F);

    CY_CHECK(chosen(saved, {}) == saved);
    CY_CHECK(chosen(saved, {.scale = 1.0F, .sharpness = {}}) ==
             AuthoredUpscaleSettings{.scale = 1.0F, .sharpness = 0.75F});
    CY_CHECK(chosen(saved, {.scale = 0.0F, .sharpness = 0.0F}) ==
             AuthoredUpscaleSettings{.scale = kLeastScale, .sharpness = 0.0F});
}

CY_TEST_CASE("a camera's focus and shutter are read for a view through it") {
    const auto lens = [](std::optional<u64> camera) {
        return [camera](const ser::World& world) { return read_lens(world, camera); };
    };
    const AuthoredLensSettings saved = read_text(saved_world(), lens(0));
    CY_CHECK(saved.focus ==
             AuthoredFocusSettings{.authored = true, .distance = 7.5F, .blur = 1.5F});
    CY_CHECK(saved.motion ==
             AuthoredMotionSettings{.authored = true, .amount = 0.25F, .camera = 0.5F});
    // The view a world is edited in is no camera's, and neither is one that it does not have.
    for (const std::optional<u64> none : {std::optional<u64>{}, std::optional<u64>{77}}) {
        const AuthoredLensSettings without = read_text(saved_world(), lens(none));
        CY_CHECK_FALSE(without.focus.authored);
        CY_CHECK_FALSE(without.motion.authored);
    }
    CY_CHECK_FALSE(read_text(kSchema, lens(0)).focus.authored);
}

CY_TEST_CASE("the lens blurs what is infinitely far by the share of the picture it was given") {
    for (const f32 distance : {0.1F, 5.0F, 10000.0F}) {
        const AuthoredFocusSettings focus{.authored = true, .distance = distance, .blur = 1.5F};
        const rendering::depth_of_field::DofSettings made = focus.lens();
        // A diameter, as a share of the height.
        CY_CHECK_NEAR(rendering::circle_of_confusion(made.lens, 1.0e9F), 0.03F, 0.0005F);
        CY_CHECK_NEAR(rendering::circle_of_confusion(made.lens, distance), 0.0F, 0.0005F);
        CY_CHECK_GT(made.max_radius_fraction, 0.015F);
    }
}
