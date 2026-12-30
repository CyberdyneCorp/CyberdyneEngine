// SPDX-License-Identifier: MIT
// What an authored world says about its bloom, read without a device. `unit.editor_bloom_settings`.
#include "authored_bloom.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <fstream>
#include <sstream>
#include <string>

namespace {

using namespace cy;
namespace ser = cy::scene::serialization;
using namespace cy::sample::editor_window;

constexpr const char* kSchema = R"(cyworld 1
type 1 runtime "Bloom"
  field 1 bool "enabled" ""
  field 2 float "intensity" ""
  field 3 float "threshold_stops" ""
  field 4 float "scatter" ""
)";

AuthoredBloomSettings settings_in(const std::string& text) {
    ser::World world(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(ser::read_world(text, "bloom.cyworld", world).has_value());
    return read_bloom(world);
}
AuthoredBloomSettings settings_of(const std::string& fields) {
    return settings_in(std::string(kSchema) + "node 0 - \"test\" \"Bloom\"\n  component 1\n" +
                       fields);
}

}  // namespace

CY_TEST_CASE("a world without a bloom, or with one that does nothing, has none") {
    CY_CHECK(!settings_in(kSchema).authored);
    CY_CHECK(!settings_of("    field 1 false\n    field 2 0.5\n").authored);
    CY_CHECK(!settings_of("    field 2 0\n").authored);
    CY_CHECK(settings_of("").authored);
}

CY_TEST_CASE("the world the editor saved is read as it was set") {
    std::ifstream file(CY_BLOOM_WORLD);
    std::stringstream text;
    text << file.rdbuf();
    const AuthoredBloomSettings settings = settings_in(text.str());
    CY_CHECK(settings.authored);
    CY_CHECK_EQ(settings.intensity, 0.25F);
    CY_CHECK_EQ(settings.threshold_stops, 1.5F);
    CY_CHECK_EQ(settings.scatter, 0.5F);
}

CY_TEST_CASE("numbers that cannot be are held to what can") {
    const AuthoredBloomSettings high =
        settings_of("    field 2 9\n    field 3 90\n    field 4 7\n");
    CY_CHECK_EQ(high.intensity, 1.0F);
    CY_CHECK_EQ(high.threshold_stops, 8.0F);
    CY_CHECK_EQ(high.scatter, 1.0F);
    const AuthoredBloomSettings low =
        settings_of("    field 2 -1\n    field 3 -90\n    field 4 -1\n");
    CY_CHECK(!low.authored);
    CY_CHECK_EQ(low.threshold_stops, -8.0F);
    CY_CHECK_EQ(low.scatter, 0.0F);
}

CY_TEST_CASE("the threshold is stops above the white of the exposure a picture is drawn at") {
    const AuthoredBloomSettings settings = settings_of("    field 3 1\n");
    CY_CHECK_EQ(settings.chain(-16.0F, 1080).threshold, 131072.0F);
    CY_CHECK_EQ(settings.chain(-4.0F, 1080).threshold, 32.0F);
    CY_CHECK_EQ(settings.chain(-4.0F, 1080).intensity, settings.intensity);
    CY_CHECK_EQ(settings.chain(-4.0F, 1080).scatter, settings.scatter);
}

CY_TEST_CASE("the widest level is about as many rows of any picture") {
    CY_CHECK_EQ(bloom_levels_for(1), 1U);
    CY_CHECK_EQ(bloom_levels_for(33), 1U);
    CY_CHECK_EQ(bloom_levels_for(360), 5U);
    CY_CHECK_EQ(bloom_levels_for(720), 6U);
    CY_CHECK_EQ(bloom_levels_for(1080), 6U);
    CY_CHECK_EQ(bloom_levels_for(2160), 7U);
    CY_CHECK_EQ(bloom_levels_for(100000), rendering::kMaxBloomLevels);
}
