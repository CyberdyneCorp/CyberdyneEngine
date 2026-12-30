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
