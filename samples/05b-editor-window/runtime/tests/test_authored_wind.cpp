// SPDX-License-Identifier: MIT
// What an authored world says about its wind, and what that wind does from frame to frame, without
// a device. `unit.editor_wind_settings`.
#include "authored_wind.h"
#include "sea_change.h"
#include "wind_field_preview.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

namespace {

using namespace cy;
namespace ser = cy::scene::serialization;
using namespace cy::sample::editor_window;

constexpr const char* kSchema = R"(cyworld 1
type 1 runtime "Wind"
  field 1 bool "enabled" ""
  field 2 float "direction_degrees" ""
  field 3 float "speed_mps" ""
  field 4 float "gustiness" ""
)";
/// Long enough that nothing carried here wraps.
constexpr f64 kFar = 1.0e9;
constexpr f64 kFrame = 1.0 / 60.0;

AuthoredWindSettings settings_in(const std::string& text) {
    ser::World world(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(ser::read_world(text, "wind.cyworld", world).has_value());
    return read_wind(world);
}
std::string node(int index, const std::string& fields) {
    return "node " + std::to_string(index) + " - \"test\" \"Wind\"\n  component 1\n" + fields;
}
AuthoredWindSettings settings_of(const std::string& fields) {
    return settings_in(kSchema + node(0, fields));
}
AuthoredWindSettings blowing(Vec3 velocity, f32 gustiness = 0.0F) {
    return {.authored = true, .velocity = velocity, .gustiness = gustiness};
}
void check_near(Vec3 a, Vec3 b, f32 within = 1.0e-3F) {
    CY_CHECK_NEAR(a.x, b.x, within);
    CY_CHECK_NEAR(a.y, b.y, within);
    CY_CHECK_NEAR(a.z, b.z, within);
}

water::OceanParams sea(f32 speed, f32 heading) {
    water::OceanParams params;
    params.wind_speed_mps = speed;
    params.wind_direction_degrees = heading;
    return params;
}

}  // namespace

CY_TEST_CASE("a world without a wind has the one every world had") {
    CY_CHECK(settings_in(kSchema) == AuthoredWindSettings{});
    CY_CHECK(settings_of("    field 1 false\n    field 3 20\n") == AuthoredWindSettings{});
    WorldWind wind;
    for (const f64 seconds : {0.0, 1.0, 1000.0}) {
        wind.step(AuthoredWindSettings{}, seconds);
        CY_CHECK(wind.usual());
        CY_CHECK(wind.now() == kWorldWind);
        CY_CHECK(wind.before() == kWorldWind);
        CY_CHECK(wind.aloft(Vec3{8.0F, 0.0F, 2.0F}) == Vec3{8.0F, 0.0F, 2.0F});
    }
}

CY_TEST_CASE("the world the editor saved blows as it was set") {
    std::ifstream file(CY_WIND_WORLD);
    std::stringstream text;
    text << file.rdbuf();
    const AuthoredWindSettings settings = settings_in(text.str());
    CY_CHECK(settings.authored);
    check_near(settings.velocity, Vec3{0.0F, 0.0F, 12.0F});
    CY_CHECK_EQ(settings.gustiness, 0.5F);
}

CY_TEST_CASE("numbers that cannot be a wind are held to what can") {
    CY_CHECK_NEAR(length(settings_of("    field 3 900\n").velocity), 50.0F, 1.0e-3F);
    CY_CHECK_EQ(length(settings_of("    field 3 -4\n").velocity), 0.0F);
    CY_CHECK_EQ(settings_of("    field 4 7\n").gustiness, 1.0F);
    CY_CHECK_EQ(settings_of("    field 4 -7\n").gustiness, 0.0F);
}

CY_TEST_CASE("the first wind that is shown is the world's") {
    std::string text = kSchema + node(0, "    field 2 0\n    field 3 5\n") +
                       node(1, "    field 2 0\n    field 3 9\n");
    ser::World world(system_allocator(MemoryDomain::Gpu));
    CY_REQUIRE(ser::read_world(text, "wind.cyworld", world).has_value());
    CY_CHECK_NEAR(read_wind(world).velocity.x, 5.0F, 1.0e-4F);
    world.nodes()[0].live = false;
    CY_CHECK_NEAR(read_wind(world).velocity.x, 9.0F, 1.0e-4F);
}

CY_TEST_CASE("a gust comes and goes about the wind's speed and carries as far") {
    f64 sum = 0.0;
    f32 least = 1.0F;
    f32 most = -1.0F;
    constexpr u32 kSteps = 1500;
    for (u32 step = 0; step < kSteps; ++step) {
        const f32 gust = wind_gust(step * 0.73);
        sum += static_cast<f64>(gust);
        least = std::min(least, gust);
        most = std::max(most, gust);
    }
    CY_CHECK_LT(std::abs(sum / kSteps), 0.01);
    CY_CHECK(least < -0.8F);
    CY_CHECK(least >= -1.0F);
    CY_CHECK(most > 0.8F);
    CY_CHECK(most <= 1.0F);

    // How far it has carried is the sum of what it was.
    WorldWind wind;
    const AuthoredWindSettings settings = blowing(Vec3{4.0F, 0.0F, 0.0F}, 1.0F);
    f64 way = 0.0;
    f32 slowest = 4.0F;
    wind.step(settings, 0.0);
    for (u32 step = 1; step <= 600; ++step) {
        wind.step(settings, step * kFrame);
        way += static_cast<f64>(wind.now().x + wind.before().x) * 0.5 * kFrame;
        slowest = std::min(slowest, wind.now().x);
    }
    CY_CHECK_NEAR(static_cast<f64>(wind.carried(1.0F, kFar).x), way, 0.01);
    CY_CHECK(slowest >= 0.0F);
}

CY_TEST_CASE("a wind that has not changed is of the time alone") {
    const AuthoredWindSettings settings = blowing(Vec3{4.0F, 0.0F, -3.0F}, 0.6F);
    WorldWind stepped;
    for (u32 step = 0; step <= 600; ++step) {
        stepped.step(settings, step * kFrame);
    }
    WorldWind once;
    once.step(settings, 600 * kFrame);
    CY_CHECK(once.now() == stepped.now());
    CY_CHECK(once.carried(1.0F, kFar) == stepped.carried(1.0F, kFar));
    // Back to a moment before.
    stepped.step(settings, 1.0);
    once.step(settings, 1.0);
    CY_CHECK(once.now() == stepped.now());
    CY_CHECK(once.carried(0.5F, 64.0) == stepped.carried(0.5F, 64.0));
}

CY_TEST_CASE("nothing a wind carries jumps when another takes over, and it comes in seconds") {
    WorldWind wind;
    const Vec3 layer{8.0F, 0.0F, 2.0F};
    AuthoredWindSettings settings = blowing(kWorldWind);
    f64 seconds = 1000.0;
    wind.step(settings, seconds);
    Vec3 way = wind.carried(1.0F, kFar);
    Vec3 high = wind.aloft(layer) * static_cast<f32>(seconds);
    Vec3 blew = wind.now();
    const Vec3 winds[] = {Vec3{-20.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 9.0F}};
    for (const Vec3 next : winds) {
        settings = blowing(next, 0.5F);
        f32 farthest = 0.0F;
        bool follows = true;
        for (u32 step = 0; step < 900; ++step) {
            seconds += kFrame;
            wind.step(settings, seconds);
            const Vec3 now_high = wind.aloft(layer) * static_cast<f32>(seconds);
            farthest = std::max({farthest, length(wind.carried(1.0F, kFar) - way),
                                 length(now_high - high), length(wind.now() - blew)});
            follows = follows && wind.before() == blew;
            way = wind.carried(1.0F, kFar);
            high = now_high;
            blew = wind.now();
        }
        // A frame of the strongest of them, and what is lost to a float so far from nothing.
        CY_CHECK_LT(farthest, 0.51F);
        CY_CHECK(follows);
        CY_CHECK_FALSE(wind.easing());
        CY_CHECK(wind.steady() == next);
    }
}

CY_TEST_CASE("gusts alone come up and go down over seconds too") {
    for (const f64 start : {20.0, 23.0, 26.0}) {
        WorldWind wind;
        f64 seconds = start;
        const Vec3 blows{20.0F, 0.0F, 0.0F};
        wind.step(blowing(blows, 0.0F), seconds);
        f32 blew = wind.now().x;
        f32 most = 0.0F;
        for (const f32 gustiness : {1.0F, 0.0F}) {
            for (u32 step = 0; step < 400; ++step) {
                seconds += 2.0 * kFrame;
                wind.step(blowing(blows, gustiness), seconds);
                most = std::max(most, std::abs(wind.now().x - blew));
                blew = wind.now().x;
            }
            CY_CHECK_FALSE(wind.easing());
            CY_CHECK_EQ(wind.now().x, 20.0F * (1.0F + (gustiness * wind_gust(seconds))));
        }
        CY_CHECK_LT(most, 1.1F);
    }
}

CY_TEST_CASE("a world that loses its wind has again what one without has") {
    CY_CHECK(Vec2(kMaterialWind.x, kMaterialWind.z) == WindFieldPreview::kPreviewWind);
    WorldWind wind;
    f64 seconds = 5.0;
    wind.step(AuthoredWindSettings{}, seconds);
    CY_CHECK(wind.for_materials() == kMaterialWind);
    Vec3 blew = wind.for_materials();
    // The usual wind itself among them: to materials that is a change.
    for (const AuthoredWindSettings& next :
         {blowing(Vec3{0.0F, 0.0F, 12.0F}, 0.5F), AuthoredWindSettings{}, blowing(kWorldWind),
          AuthoredWindSettings{}}) {
        f32 most = 0.0F;
        for (u32 step = 0; step < 400; ++step) {
            seconds += 2.0 * kFrame;
            wind.step(next, seconds);
            most = std::max(most, length(wind.for_materials() - blew));
            blew = wind.for_materials();
        }
        CY_CHECK_LT(most, 0.4F);
        CY_CHECK(wind.for_materials() == (next.authored ? next.velocity : kMaterialWind));
        CY_CHECK_FALSE(wind.easing());
    }
    CY_CHECK(wind.now() == kWorldWind);
    CY_CHECK(wind.steady() == kWorldWind);
    // What it had carried stays carried, until the time goes back.
    CY_CHECK_FALSE(wind.usual());
    wind.step(AuthoredWindSettings{}, 1.0);
    WorldWind never;
    never.step(AuthoredWindSettings{}, 1.0);
    CY_CHECK(wind.usual());
    CY_CHECK(wind.carried(1.0F, kFar) == never.carried(1.0F, kFar));
}

CY_TEST_CASE("in still air nothing moves") {
    WorldWind wind;
    for (const f64 seconds : {0.0, 1.0, 77.0}) {
        wind.step(blowing(Vec3{}, 1.0F), seconds);
        CY_CHECK(wind.now() == Vec3{});
        CY_CHECK(wind.carried(1.0F, 64.0) == Vec3{});
        if (seconds > 0.0) {
            CY_CHECK_EQ(length(wind.aloft(Vec3{8.0F, 0.0F, 2.0F})), 0.0F);
        }
    }
    WindFieldPreview field(system_allocator(MemoryDomain::World));
    CY_REQUIRE(field.initialize(cy::world::WorldVec3d{}, Vec2{}).has_value());
    CY_CHECK(field.prevailing() == Vec2{});
    const auto sampled = field.store().sample_deterministic(field.field(), cy::world::WorldVec3d{});
    CY_REQUIRE(sampled.resolved);
    CY_CHECK_LT(std::hypot(sampled.value.x(), sampled.value.z()), 0.01F);
}

CY_TEST_CASE("clouds turn with the wind below them and keep their own speeds") {
    const Vec3 low{8.0F, 0.0F, 2.0F};
    const Vec3 high{22.0F, 0.0F, 5.0F};
    WorldWind wind;
    wind.step(blowing(kWorldWind), 50.0);
    check_near(wind.aloft(low), low);
    // A quarter turn, four times as strong: twice as fast up there.
    WorldWind turned;
    turned.step(blowing(Vec3{-kWorldWind.z, 0.0F, kWorldWind.x} * 4.0F), 50.0);
    check_near(turned.aloft(low), Vec3{-4.0F, 0.0F, 16.0F});
    check_near(turned.aloft(high), Vec3{-10.0F, 0.0F, 44.0F}, 0.01F);
}

CY_TEST_CASE("the sea takes the world's wind for its own") {
    water::OceanParams params = sea(9.0F, 10.0F);
    params.swell_height_metres = 2.0F;
    blow_over(settings_of("    field 2 270\n    field 3 6\n"), params);
    CY_CHECK_EQ(params.wind_speed_mps, 6.0F);
    CY_CHECK_EQ(params.wind_direction_degrees, 270.0F);
    CY_CHECK_EQ(params.swell_height_metres, 2.0F);
    blow_over(settings_of("    field 3 0\n"), params);
    CY_CHECK(params.wind_speed_mps > 0.0F);
    const auto still = water::build_ocean_model(params, 7);
    CY_REQUIRE(still.has_value());
    params.swell_height_metres = 0.0F;
    water::OceanReport report;
    CY_REQUIRE(water::build_ocean_model(params, 7, report).has_value());
    CY_CHECK_LT(report.significant_height_metres, 0.01F);
}

CY_TEST_CASE("a sea changes over seconds, one change after the other, and nothing else waits") {
    SeaChange change;
    change.step(sea(5.0F, 0.0F), 10.0);
    CY_CHECK_FALSE(change.changing());
    f32 share = 0.0F;
    f64 seconds = 10.0;
    water::OceanParams wanted = sea(15.0F, 90.0F);
    for (u32 step = 0; step < 60; ++step) {
        seconds += kFrame;
        wanted.sea_level = seconds;
        change.step(wanted, seconds);
        CY_REQUIRE(change.changing());
        CY_REQUIRE(change.share() > share);
        CY_REQUIRE(change.share() - share < 0.01F);
        CY_CHECK_EQ(change.from().sea_level, seconds);
        share = change.share();
    }
    CY_CHECK_EQ(change.from().wind_speed_mps, 5.0F);
    CY_CHECK_EQ(change.to().wind_speed_mps, 15.0F);
    // Asked for another on the way: this one comes first.
    for (u32 step = 0; step < 600; ++step) {
        seconds += kFrame;
        change.step(sea(2.0F, 90.0F), seconds);
        const bool first = change.to().wind_speed_mps == 15.0F;
        CY_CHECK_EQ(change.from().wind_speed_mps,
                    first ? 5.0F : (change.changing() ? 15.0F : change.from().wind_speed_mps));
    }
    CY_CHECK_FALSE(change.changing());
    CY_CHECK_EQ(change.to().wind_speed_mps, 2.0F);
    // A picture of one moment, asked for again with another wind, has it at once.
    change.step(sea(20.0F, 90.0F), seconds);
    CY_CHECK_FALSE(change.changing());
    CY_CHECK_EQ(change.to().wind_speed_mps, 20.0F);
}

CY_TEST_CASE("an edit of a sea with a wind of its own is there at once") {
    SeaChange change;
    change.step(sea(5.0F, 0.0F), 10.0, true);
    change.step(sea(15.0F, 40.0F), 10.1, true);
    CY_CHECK_FALSE(change.changing());
    CY_CHECK_EQ(change.to().wind_speed_mps, 15.0F);
    // The world's wind comes up, and when it is gone the sea's own does.
    change.step(sea(3.0F, 0.0F), 10.2, false);
    CY_CHECK(change.changing());
    CY_CHECK_EQ(change.from().wind_speed_mps, 15.0F);
    change.step(sea(3.0F, 0.0F), 20.0, false);
    CY_CHECK_FALSE(change.changing());
    change.step(sea(15.0F, 40.0F), 20.1, true);
    CY_CHECK(change.changing());
    change.step(sea(15.0F, 40.0F), 20.2, true);
    CY_CHECK(change.changing());
    change.step(sea(8.0F, 40.0F), 20.3, true);
    CY_CHECK_FALSE(change.changing());
    CY_CHECK_EQ(change.to().wind_speed_mps, 8.0F);
}

CY_TEST_CASE("ripples change one by one, each while there is none of it") {
    f32 most_missing = 0.0F;
    constexpr u32 kSteps = 200;
    f32 at_change = 0.0F;
    f32 fastest = 0.0F;
    for (u32 step = 0; step < kSteps; ++step) {
        f32 there = 0.0F;
        for (u32 index = 0; index < cy::sample::world::kVisualRippleTrains; ++index) {
            const RippleShare one = ripple_share(index, static_cast<f32>(step) / kSteps);
            const RippleShare next = ripple_share(index, static_cast<f32>(step + 1) / kSteps);
            if (one.next != next.next) {
                at_change = std::max(at_change, one.amount);
            }
            fastest = std::max(fastest, std::abs(one.amount - next.amount));
            there += one.amount;
        }
        most_missing =
            std::max(most_missing, 1.0F - (there / cy::sample::world::kVisualRippleTrains));
    }
    CY_CHECK_LT(at_change, 0.04F);
    CY_CHECK_LT(fastest, 0.04F);
    CY_CHECK_LT(most_missing, 0.35F);
    for (u32 index = 0; index < cy::sample::world::kVisualRippleTrains; ++index) {
        CY_CHECK_FALSE(ripple_share(index, 0.0F).next);
        CY_CHECK_EQ(ripple_share(index, 0.0F).amount, 1.0F);
        CY_CHECK(ripple_share(index, 1.0F).next);
        CY_CHECK_NEAR(ripple_share(index, 1.0F).amount, 1.0F, 1.0e-5F);
    }
}

CY_TEST_CASE("two seas are mixed from the one to the other") {
    cy::sample::world::WaterParams from;
    cy::sample::world::WaterParams to;
    from.sea[0] = 1.0F;
    to.sea[0] = 3.0F;
    for (u32 index = 0; index < cy::sample::world::kVisualRippleTrains; ++index) {
        from.ripples[index][3] = 1.0F;
        to.ripples[index][3] = 2.0F;
    }
    const auto same = [](const cy::sample::world::WaterParams& a,
                         const cy::sample::world::WaterParams& b) {
        for (u32 index = 0; index < cy::sample::world::kVisualRippleTrains; ++index) {
            if (std::abs(a.ripples[index][3] - b.ripples[index][3]) > 1.0e-4F) {
                return false;
            }
        }
        return a.sea[0] == b.sea[0];
    };
    CY_CHECK(same(mix_seas(from, to, 0.0F), from));
    CY_CHECK(same(mix_seas(from, to, 1.0F), to));
    CY_CHECK_NEAR(mix_seas(from, to, 0.5F).sea[0], 2.0F, 1.0e-5F);
}
