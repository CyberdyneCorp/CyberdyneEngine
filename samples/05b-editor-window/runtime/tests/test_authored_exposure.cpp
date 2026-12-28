// SPDX-License-Identifier: MIT
// What an authored world says about its exposure, read without a device, and how long an automatic
// one adapts for. `unit.editor_exposure_settings`.
#include "authored_exposure.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <cmath>
#include <fstream>
#include <sstream>
#include <string>

namespace {

using namespace cy;
namespace ser = cy::scene::serialization;
using namespace cy::sample::editor_window;

constexpr const char* kSchema = R"(cyworld 1
type 1 runtime "Exposure"
  field 1 bool "enabled" ""
  field 2 text "mode" ""
  field 3 float "ev100" ""
  field 4 float "min_ev100" ""
  field 5 float "max_ev100" ""
  field 6 float "sky_stops" ""
  field 7 float "darkening_per_second" ""
)";

AuthoredExposureSettings settings_in(const std::string& text) {
    ser::World world(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(ser::read_world(text, "exposure.cyworld", world).has_value());
    return read_exposure(world);
}
AuthoredExposureSettings settings_of(const std::string& fields) {
    return settings_in(std::string(kSchema) + "node 0 - \"test\" \"Exposure\"\n  component 1\n" +
                       fields);
}

}  // namespace

CY_TEST_CASE("a world without an exposure keeps the daylight one, to the bit") {
    for (const AuthoredExposureSettings& settings :
         {settings_in(kSchema),
          settings_of("    field 1 false\n    field 3 4\n    field 6 -9\n")}) {
        CY_CHECK(!settings.authored);
        CY_CHECK_EQ(settings.stops(), -16.0F);
        CY_CHECK_EQ(settings.sky_scale(), 1.0F);
        CY_CHECK_EQ(settings.studio_scale(), 1.0F);
    }
}

CY_TEST_CASE("the world the editor saved is read as it was set") {
    std::ifstream file(CY_EXPOSURE_WORLD);
    std::stringstream text;
    text << file.rdbuf();
    const AuthoredExposureSettings settings = settings_in(text.str());
    CY_CHECK(settings.authored);
    CY_CHECK(settings.automatic);
    CY_CHECK_EQ(settings.ev100, 4.5F);
    CY_CHECK_EQ(settings.metering.min_ev, 2.0F);
    CY_CHECK_EQ(settings.metering.max_ev, 12.0F);
    CY_CHECK_EQ(settings.metering.speed_brightening, 4.0F);
    CY_CHECK_EQ(settings.metering.speed_darkening, 0.5F);
    CY_CHECK_EQ(settings.sky_stops, -12.0F);
    // A brighter picture is a lower exposure value, whatever was metered.
    for (const f32 metered : {-6.0F, 5.0F, 20.0F}) {
        CY_CHECK_EQ(settings.metering.compensation.at(metered), -0.75F);
    }
}

CY_TEST_CASE("an exposure value is stops, and the sky's its own") {
    const AuthoredExposureSettings settings = settings_of("    field 3 4\n    field 6 -12\n");
    CY_CHECK(!settings.automatic);
    CY_CHECK_NEAR(std::exp2(settings.stops()), 1.0F / (1.2F * 16.0F), 1.0e-5F);
    CY_CHECK_NEAR(settings.sky_scale(), 1.0F / 4096.0F, 1.0e-9F);
    CY_CHECK_NEAR(settings.studio_scale() * std::exp2(settings.stops()), std::exp2(-16.0F),
                  1.0e-9F);
}

CY_TEST_CASE("numbers that cannot be are held to what can") {
    const AuthoredExposureSettings wild = settings_of(
        "    field 3 900\n    field 4 14\n    field 5 2\n    field 6 5\n    field 7 0\n");
    CY_CHECK_EQ(wild.ev100, 24.0F);
    CY_CHECK_GT(wild.metering.max_ev, wild.metering.min_ev);
    CY_CHECK_EQ(wild.sky_stops, 0.0F);
    // Never quite still, or a camera cut would show the last view's exposure for good.
    CY_CHECK_GT(wild.metering.speed_darkening, 0.0F);
    CY_CHECK_GT(wild.metering.speed_darkening * ExposureClock::kWhole, 100.0F);
}

CY_TEST_CASE("an exposure adapts by the frames' clock, and whole where the view is another") {
    ExposureClock clock;
    CY_CHECK_EQ(clock.step({1, Vec3{}, 5.0F}), ExposureClock::kWhole);
    CY_CHECK_NEAR(clock.step({1, Vec3{}, 5.25F}), 0.25F, 1.0e-6F);
    CY_CHECK_EQ(clock.step({1, Vec3{}, 5.25F}), 0.0F);
    // Time that was set back.
    CY_CHECK_EQ(clock.step({1, Vec3{}, 1.0F}), 0.0F);
    CY_CHECK_NEAR(clock.step({1, Vec3{3.0F, 0.0F, 0.0F}, 1.5F}), 0.5F, 1.0e-6F);
    CY_CHECK_EQ(clock.step({1, Vec3{30.0F, 0.0F, 0.0F}, 2.0F}), ExposureClock::kWhole);
    CY_CHECK_EQ(clock.step({2, Vec3{30.0F, 0.0F, 0.0F}, 2.5F}), ExposureClock::kWhole);
    clock.restart();
    CY_CHECK_EQ(clock.step({2, Vec3{30.0F, 0.0F, 0.0F}, 3.0F}), ExposureClock::kWhole);
}
