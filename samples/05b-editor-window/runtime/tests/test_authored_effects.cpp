// SPDX-License-Identifier: MIT
// What an authored world says of its effects, read without a device. `unit.editor_effect_settings`.
#include "authored_effects.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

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
)";

template <class Read>
auto read_text(const std::string& text, const Read& read) {
    ser::World world(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(ser::read_world(text, "effects.cyworld", world).has_value());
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
