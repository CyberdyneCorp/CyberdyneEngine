// SPDX-License-Identifier: MIT
#include <cy_reflect_generated_scene.h>
#include "authored_frame.h"
#include "golden.h"
#include "motion_pixels.h"
#include "scene_vfx_runtime.h"
#include "transaction_bytes.h"
#include "water_bodies.h"

#include <cy/backends/rhi/backend.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/scene/serialization/resolve.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/test/test.h>
#include <cy_features.h>

#if defined(CY_RENDERER_METAL)
#    include <cy/backends/rhi-metal/backend.h>
#elif defined(CY_RENDERER_VULKAN)
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace cy;
namespace ser = cy::scene::serialization;

using namespace cy::sample::editor_window;
using Pixels = std::vector<u32>;
constexpr u32 kWidth = 640;
constexpr u32 kHeight = 360;
constexpr auto kPath = "samples/05b-editor-window/runtime/tests/ocean.cyworld";

void edit(WorldView& view, u64 field, f32 before, f32 after) {
    Bytes transaction;
    transaction.header(view.world().document(), 1);
    transaction.byte(6);  // SetField
    transaction.identity(view.world().nodes()[2].full_identity);
    transaction.number(3, 8);
    transaction.number(field, 8);
    for (f32 value : {before, after}) {
        transaction.byte(3);  // Float
        transaction.real(value);
    }
    ser::TransactionReport report;
    CY_REQUIRE(view.apply(transaction.span(), report));
    CY_REQUIRE_EQ(report.applied, 1U);
}

cy::sample::first_light::Camera from_the_pier() {
    cy::sample::first_light::Camera camera;
    camera.position[0] = 0.0;
    camera.position[1] = 3.2;
    camera.position[2] = 8.0;
    camera.forward = normalize(Vec3{0.0F, -0.26F, -1.0F});
    camera.up = {0, 1, 0};
    camera.fov_y_radians = 0.9F;
    return camera;
}

/// Level, before the pillar and so many metres over the middle of its world.
cy::sample::first_light::Camera level_at(f64 height) {
    cy::sample::first_light::Camera camera = from_the_pier();
    camera.position[1] = height;
    camera.forward = {0.0F, 0.0F, -1.0F};
    return camera;
}

Pixels capture(AuthoredFrame& frame, const ser::World& world, const char* label, f32 seconds = 3.0F,
               const cy::sample::first_light::Camera& camera = from_the_pier(),
               const vfx::SimulationWorld* sparks = nullptr) {
    const auto rendered = frame.render(world, camera, true, nullptr, seconds, sparks);
    if (!rendered) {
        std::fprintf(stderr, "ocean %s: %s\n", label, rendered.error().message);
    }
    CY_REQUIRE(rendered.has_value());
    const auto pixels = frame.pixels();
    CY_REQUIRE_EQ(pixels.size(), usize{kWidth} * kHeight);
    if (const char* output = std::getenv("CY_EDITOR_OCEAN_CAPTURE"); output != nullptr) {
        render_test::Image image(world.allocator());
        image.width = kWidth;
        image.height = kHeight;
        CY_REQUIRE(image.texels.append(pixels));
        const auto file = std::string(output) + "-" + label + ".png";
        CY_CHECK(render_test::write_png(file.c_str(), image).has_value());
    }
    return {pixels.begin(), pixels.end()};
}

usize changed(const Pixels& a, const Pixels& b) {
    usize count = 0;
    for (usize i = 0; i < a.size(); ++i) {
        if ((a[i] & 0xffffffU) != (b[i] & 0xffffffU)) {
            ++count;
        }
    }
    return count;
}

void check_reopen(AuthoredFrame& frame, const ser::World& world, const reflect::TypeRegistry& types,
                  const Pixels& edited) {
    auto& alloc = world.allocator();
    Array<char> saved(alloc);
    CY_REQUIRE(ser::write_world(world, saved));
    WorldView restored(alloc);
    CY_REQUIRE(restored.open(CY_TEST_PROJECT, kPath, types));
    CY_REQUIRE(restored.sync({saved.data(), saved.size()}));
    const auto& reopened = restored.world();
    CY_CHECK_EQ(changed(edited, capture(frame, reopened, "reopened")), 0U);
    CY_CHECK(changed(edited, capture(frame, reopened, "later", 4.0F)) > edited.size() / 20);
}

void compare(AuthoredFrame& frame, Allocator& alloc) {
    reflect::TypeRegistry types;
    CY_REQUIRE(reflect::register_scene_types(types));
    WorldView view(alloc);
    CY_REQUIRE(view.open(CY_TEST_PROJECT, kPath, types));
    auto& world = view.world();
    auto& enabled = world.nodes()[2].find(3)->find(6)->value.integer;
    enabled = 0;
    const auto dry = capture(frame, world, "disabled");
    enabled = 1;
    const auto clear = capture(frame, world, "clear");
    edit(view, 7, 1.0F, 0.5F);
    edit(view, 8, 1.0F, 4.0F);
    const auto edited = capture(frame, world, "edited");
    const auto wet = changed(dry, clear);
    const auto optical = changed(clear, edited);
    std::printf("ocean RGB changed: %zu enabled, %zu optics\n", wet, optical);
    CY_CHECK(wet > clear.size() / 4);
    CY_CHECK(optical > clear.size() / 20);
    constexpr usize centre = ((kHeight / 2) * kWidth) + (kWidth / 2);
    CY_CHECK_EQ(edited[centre], dry[centre]);  // The protruding pillar occludes the water.
    check_reopen(frame, world, types, edited);
    edit(view, 9, 0.0F, -4.0F);
    CY_CHECK(changed(edited, capture(frame, world, "lowered")) > clear.size() / 4);
    enabled = 0;
    CY_CHECK_EQ(changed(dry, capture(frame, world, "off")), 0U);
    world.nodes()[2].live = false;
    CY_CHECK_EQ(changed(dry, capture(frame, world, "removed")), 0U);
}

void read_ocean_only(ser::World& ocean) {
    CY_REQUIRE(ser::read_world(R"(cyworld 1
type 1 runtime "Ocean"
  field 1 bool "enabled" ""
node 0 - "test" "Ocean"
  component 1
    field 1 true
)",
                               kPath, ocean));
}

void ocean_only(AuthoredFrame& frame, Allocator& alloc) {
    ser::World ocean(alloc);
    read_ocean_only(ocean);
    const auto current = capture(frame, ocean, "ocean");
    CY_CHECK(changed(current, capture(frame, ocean, "ocean-later", 4.0F)) > current.size() / 20);
}

/// Of a colour channel, over the lower half of the picture.
f64 mean_difference(const Pixels& a, const Pixels& b) {
    const usize half = a.size() / 2;
    u64 sum = 0;
    for (usize i = half; i < a.size(); ++i) {
        for (u32 shift = 0; shift < 24; shift += 8) {
            sum += static_cast<u64>(std::abs(static_cast<i32>((a[i] >> shift) & 0xffU) -
                                             static_cast<i32>((b[i] >> shift) & 0xffU)));
        }
    }
    return static_cast<f64>(sum) / (static_cast<f64>(half) * 3.0);
}

void read_windy_ocean(ser::World& ocean, f32 speed, f32 heading) {
    const std::string text = R"(cyworld 1
type 1 runtime "Ocean"
  field 1 bool "enabled" ""
type 2 runtime "Wind"
  field 2 float "speed_mps" ""
  field 3 float "direction_degrees" ""
node 0 - "test" "Ocean"
  component 1
    field 1 true
node 1 - "test" "Wind"
  component 2
    field 2 )" + std::to_string(speed) +
                             "\n    field 3 " + std::to_string(heading) + "\n";
    CY_REQUIRE(ser::read_world(text, kPath, ocean));
}

/// The sea has the wind it had where the world's is the same, and comes to another a little a
/// frame.
void a_new_wind_comes_up(AuthoredFrame& frame, Allocator& alloc) {
    ser::World ocean(alloc);
    read_ocean_only(ocean);
    ser::World same(alloc);
    // What an `Ocean` that says nothing has.
    read_windy_ocean(same, 9.5F, 20.0F);
    const auto before = capture(frame, ocean, "own-wind");
    CY_CHECK_EQ(changed(before, capture(frame, same, "same-wind")), 0U);

    ser::World calm(alloc);
    read_windy_ocean(calm, 0.0F, 0.0F);
    const auto flat = capture(frame, calm, "calm");
    CY_CHECK(changed(before, flat) > flat.size() / 4);
    // Back in time, where there is no change to wait for.
    constexpr f32 kFrom = 1.0F;
    Pixels last = capture(frame, same, "blowing", kFrom);
    f64 ordinary = 0.0;
    f64 changing = 0.0;
    constexpr u32 kEach = 60;
    constexpr f32 kStep = 1.0F / 30.0F;
    for (u32 step = 1; step <= kEach + 130; ++step) {
        const f32 seconds = kFrom + (static_cast<f32>(step) * kStep);
        const bool turned = step > kEach;
        CY_REQUIRE(frame.render(turned ? calm : same, from_the_pier(), true, nullptr, seconds));
        const auto shown = frame.pixels();
        Pixels now{shown.begin(), shown.end()};
        f64& most = turned ? changing : ordinary;
        most = std::max(most, mean_difference(last, now));
        last = std::move(now);
    }
    std::printf("a frame changes %.2f/255 in a wind, %.2f at most as it drops\n", ordinary,
                changing);
    CY_CHECK_LT(changing, ordinary * 1.5);
    CY_CHECK_LT(mean_difference(last, capture(frame, calm, "calmed",
                                              kFrom + (static_cast<f32>(kEach + 130) * kStep))),
                0.01);
}

constexpr const char* kPierAnd = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
  field 5 vec3 "tint" ""
type 3 runtime "Ocean"
  field 6 bool "enabled" ""
  field 9 float "sea_level_metres" ""
  field 19 bool "underwater_view" ""
type 4 runtime "Lake"
  field 10 bool "enabled" ""
  field 11 float "foam" ""
  field 13 float "clarity_metres" ""
type 5 runtime "Wind"
  field 12 float "speed_mps" ""
type 6 runtime "River"
  field 14 bool "enabled" ""
  field 15 text "points" ""
type 7 runtime "LightSource"
  field 16 int "kind" ""
  field 17 float "intensity" ""
  field 18 bool "casts_shadow" ""
node 0 - "test" "Bed"
  component 1
    field 1 0 0 0 1
    field 2 0 -2 0
    field 3 1 1 1
  component 2
    field 4 "content/beauty/meshes/ground.cyprim"
    field 5 1 0.8 0.45
node 1 - "test" "Pier"
  component 1
    field 1 0 0 0 1
    field 2 0 -2 0
    field 3 1.5 1.2 1.5
  component 2
    field 4 "content/beauty/meshes/pillar.cyprim"
    field 5 1 0.55 0.22
)";

/// The pier's bed and pillar, and `more` than them.
Pixels pier_and(AuthoredFrame& frame, Allocator& alloc, const std::string& more, const char* label,
                f32 seconds = 3.0F, const cy::sample::first_light::Camera& camera = from_the_pier(),
                const vfx::SimulationWorld* sparks = nullptr) {
    reflect::TypeRegistry types;
    CY_REQUIRE(reflect::register_scene_types(types));
    ser::AuthoringSchema schema(alloc);
    CY_REQUIRE(ser::build_authoring_schema(types, schema));
    ser::World world(alloc);
    CY_REQUIRE(ser::read_world(kPierAnd + more, kPath, world));
    CY_REQUIRE(ser::resolve_against(world, schema));
    return capture(frame, world, label, seconds, camera, sparks);
}

std::string lake(int index, const char* at, const char* fields = "    field 10 true\n") {
    return "node " + std::to_string(index) + " - \"test\" \"Lake\"\n  component 1\n    field 2 " +
           at + "\n    field 3 5 1 5\n  component 4\n" + fields;
}

/// Lakes at their own heights, over the ground and under it, by themselves and with an ocean.
void lakes_are_drawn(AuthoredFrame& frame, Allocator& alloc) {
    const auto dry = pier_and(frame, alloc, "", "lake-none");
    CY_CHECK_EQ(
        changed(dry, pier_and(frame, alloc, lake(2, "0 0 0", "    field 10 false\n"), "lake-off")),
        0U);
    CY_CHECK(frame.waters() == nullptr);
    const auto wet = pier_and(frame, alloc, lake(2, "0 0 0"), "lake");
    const usize water = changed(dry, wet);
    std::printf("a lake is %zu pixels, ", water);
    CY_CHECK(water > dry.size() / 20);
    CY_CHECK_LT(water, dry.size() / 2);
    constexpr usize centre = ((kHeight / 2) * kWidth) + (kWidth / 2);
    CY_CHECK_EQ(wet[centre], dry[centre]);  // The pillar stands out of it.
    // Behind the camera, and under the ground.
    CY_CHECK_EQ(changed(dry, pier_and(frame, alloc, lake(2, "0 0 60"), "lake-behind")), 0U);
    CY_CHECK_EQ(changed(dry, pier_and(frame, alloc, lake(2, "0 -6 0"), "lake-buried")), 0U);

    const auto two = pier_and(frame, alloc, lake(2, "0 0 0") + lake(3, "-4 -1 -1"), "lake-two");
    CY_CHECK(changed(wet, two) > dry.size() / 100);
    constexpr const char* kSea =
        "node 2 - \"test\" \"Ocean\"\n  component 3\n    field 6 true\n"
        "    field 9 -1.5\n";
    const auto sea = pier_and(frame, alloc, kSea, "lake-sea");
    const auto both = pier_and(frame, alloc, kSea + lake(3, "0 0 0"), "lake-and-sea");
    const usize over = changed(sea, both);
    std::printf("%zu over an ocean\n", over);
    CY_CHECK(over > water / 2);
    CY_CHECK_LT(over, water * 2);
}

/// Its ripples are the wind's: they run on with time, and in still air it is a mirror.
void lakes_follow_the_wind(AuthoredFrame& frame, Allocator& alloc) {
    const auto windy = [&](const char* speed, const char* label, f32 seconds) {
        const std::string wind = std::string(
                                     "node 3 - \"test\" \"Wind\"\n  component 5\n"
                                     "    field 12 ") +
                                 speed + "\n";
        return pier_and(frame, alloc,
                        lake(2, "0 0 0", "    field 10 true\n    field 11 0\n") + wind, label,
                        seconds);
    };
    // Back in time, where there is no change of wind to wait for.
    const auto still = windy("0", "lake-still", 1.0F);
    CY_CHECK_LT(mean_difference(still, windy("0", "lake-still-later", 2.0F)), 0.001);
    const auto blown = windy("12", "lake-blown", 0.5F);
    CY_CHECK(changed(still, blown) > still.size() / 50);
    CY_CHECK(changed(blown, windy("12", "lake-blown-later", 1.5F)) > still.size() / 50);
}

/// The three channels of a pixel, 0 to 255 each, and how much of them one sees change.
i32 brightness(u32 pixel) {
    return static_cast<i32>((pixel & 0xffU) + ((pixel >> 8U) & 0xffU) + ((pixel >> 16U) & 0xffU));
}
constexpr i32 kSeen = 12;

/// The pixels as bright as foam is here.
usize whites(const Pixels& pixels) {
    return static_cast<usize>(
        std::ranges::count_if(pixels, [](u32 pixel) { return brightness(pixel) > 390; }));
}

/// A river along x past the front of the pier, `above` the middle of the view.
std::string river(int index, const char* level, const char* speed = "1.5",
                  const char* enabled = "true") {
    const std::string rest = std::string(" 1.6 3 0.6 ") + speed;
    return "node " + std::to_string(index) + " - \"test\" \"River\"\n  component 6\n    field 14 " +
           enabled + "\n    field 15 \"-9 " + level + rest + "; 0 " + level + rest + "; 9 " +
           level + rest + "\"\n";
}

void rivers_are_drawn(AuthoredFrame& frame, Allocator& alloc) {
    const auto dry = pier_and(frame, alloc, "", "river-none");
    CY_CHECK_EQ(changed(dry, pier_and(frame, alloc, river(2, "0", "1", "false"), "river-off")), 0U);
    const auto wet = pier_and(frame, alloc, river(2, "0"), "river", 0.5F);
    const usize water = changed(dry, wet);
    CY_CHECK(water > dry.size() / 20);
    CY_CHECK_EQ(changed(dry, pier_and(frame, alloc, river(2, "-6"), "river-buried")), 0U);
    // The same moment is the same water, and it runs on.
    CY_CHECK_EQ(changed(wet, pier_and(frame, alloc, river(2, "0"), "river-again", 0.5F)), 0U);
    const auto later = pier_and(frame, alloc, river(2, "0"), "river-later", 0.8F);
    CY_CHECK(changed(wet, later) > water / 4);
    // Faster water is whiter: it breaks.
    const auto fast = pier_and(frame, alloc, river(2, "0", "6"), "river-fast", 0.5F);
    std::printf("a river is %zu pixels, %zu white and in a rapid %zu\n", water, whites(wet),
                whites(fast));
    CY_CHECK(whites(fast) > whites(wet) + (water / 25));

    // Where it lies on a lake it is that lake.
    const auto pond = pier_and(frame, alloc, lake(2, "0 0 0"), "river-pond", 0.5F);
    const auto both =
        pier_and(frame, alloc, lake(2, "0 0 0") + river(3, "0.01"), "river-in-pond", 0.5F);
    const usize seen = changed(pond, both);
    CY_CHECK(seen > water / 50);
    CY_CHECK_LT(seen, changed(dry, both));
}

/// The pier's shadow lies on the water as it does on the ground: once, foam shone in it.
void water_is_in_the_shade(AuthoredFrame& frame, Allocator& alloc) {
    const char* const murky = "    field 10 true\n    field 11 0\n    field 13 0.2\n";
    const auto lit = [&](const std::string& water, const char* casts, const char* label) {
        // From behind the pier and to a side, with water that hides the shadow on its bed.
        const std::string sun = std::string(
                                    "node 2 - \"test\" \"Sun\"\n  component 1\n"
                                    "    field 1 -0.767 -0.512 0 0.389\n    field 2 0 9 0\n"
                                    "    field 3 1 1 1\n  component 7\n"
                                    "    field 16 0\n    field 17 60000\n"
                                    "    field 18 ") +
                                casts + "\n";
        return pier_and(frame, alloc, sun + water, label);
    };
    const auto dry = lit("", "false", "sunlit");
    const auto open = lit(lake(3, "0 0 0", murky), "false", "lake-sunlit");
    const auto shaded = lit(lake(3, "0 0 0", murky), "true", "lake-shaded");
    usize darker = 0;
    usize brighter = 0;
    for (usize at = open.size() / 2; at < open.size(); ++at) {
        if (open[at] == dry[at]) {
            continue;
        }
        const i32 by = brightness(shaded[at]) - brightness(open[at]);
        darker += by < -kSeen ? 1U : 0U;
        brighter += by > kSeen ? 1U : 0U;
    }
    std::printf("a shadow darkens %zu pixels of water and lights %zu\n", darker, brighter);
    CY_CHECK(darker > 1000U);
    CY_CHECK_LT(brighter, darker / 50);
}

/// How much red and blue there is, 0 to 255 each.
struct Tint {
    f64 red = 0.0;
    f64 blue = 0.0;
};

/// Over the pillar's middle, which is before the camera wherever that is level.
Tint pillar(const Pixels& pixels) {
    Tint tint;
    usize count = 0;
    for (usize y = (kHeight / 2) + 20; y < (kHeight / 2) + 50; ++y) {
        for (usize x = (kWidth / 2) - 8; x < (kWidth / 2) + 8; ++x, ++count) {
            const u32 pixel = pixels[(y * kWidth) + x];
            tint.red += pixel & 0xffU;
            tint.blue += (pixel >> 16U) & 0xffU;
        }
    }
    return {tint.red / static_cast<f64>(count), tint.blue / static_cast<f64>(count)};
}

std::string sea(const char* level, const char* looks_under) {
    return std::string(
               "node 2 - \"test\" \"Ocean\"\n  component 3\n    field 6 true\n    field 9 ") +
           level + "\n" +
           (*looks_under == 0 ? "" : std::string("    field 19 ") + looks_under + "\n");
}

/// The water that the last frame's camera was in, and it was in one.
InWater water_of(const AuthoredFrame& frame) {
    CY_REQUIRE(frame.in_water().has_value());
    return frame.in_water().value_or(InWater{});
}

/// A world that does not say that one sees under its ocean is drawn as it was. One that does is
/// drawn the same from above, and below it red goes first and light with depth.
void the_sea_is_seen_from_below(AuthoredFrame& frame, Allocator& alloc) {
    const auto below = level_at(-1.0);
    const auto unasked = pier_and(frame, alloc, sea("2", ""), "sunk-unasked", 3.0F, below);
    CY_CHECK_FALSE(frame.in_water().has_value());
    CY_CHECK_EQ(
        changed(unasked, pier_and(frame, alloc, sea("2", "false"), "sunk-off", 3.0F, below)), 0U);
    const auto above = pier_and(frame, alloc, sea("0", ""), "over-unasked");
    CY_CHECK_EQ(changed(above, pier_and(frame, alloc, sea("0", "true"), "over")), 0U);
    CY_CHECK_FALSE(frame.in_water().has_value());

    const auto air = pier_and(frame, alloc, "", "sunk-dry", 3.0F, below);
    const auto shallow = pier_and(frame, alloc, sea("2", "true"), "sunk", 3.0F, below);
    CY_CHECK(water_of(frame).ocean);
    CY_CHECK(water_of(frame).wholly);
    CY_CHECK(changed(unasked, shallow) > shallow.size() * 9 / 10);
    const auto deep = pier_and(frame, alloc, sea("12", "true"), "sunk-deep", 3.0F, below);
    const Tint dry = pillar(air);
    const Tint near_top = pillar(shallow);
    const Tint far_down = pillar(deep);
    std::printf(
        "a pillar is red %.0f blue %.0f in air, %.0f %.0f under 3 m and %.0f %.0f under 13\n",
        dry.red, dry.blue, near_top.red, near_top.blue, far_down.red, far_down.blue);
    CY_CHECK_LT(near_top.red, dry.red * 0.7);
    CY_CHECK_LT(near_top.red / dry.red, near_top.blue / dry.blue);
    CY_CHECK_LT(far_down.red + far_down.blue, near_top.red + near_top.blue);
    // Half in: over the line it is the sea that one sees from the air.
    auto dipping = from_the_pier();
    dipping.position[1] = -1.0;
    (void)pier_and(frame, alloc, sea("0", "true"), "sea-dip-first", 3.0F, dipping);
    dipping.position[1] += static_cast<f64>(water_of(frame).surface.height) + 0.03;
    const auto bare = pier_and(frame, alloc, "", "sea-dip-dry", 3.0F, dipping);
    const auto open = pier_and(frame, alloc, sea("0", "false"), "sea-dip-unasked", 3.0F, dipping);
    const auto dip = pier_and(frame, alloc, sea("0", "true"), "sea-dip", 3.0F, dipping);
    CY_CHECK_FALSE(water_of(frame).wholly);
    usize kept = 0;
    usize sunk = 0;
    // Below the sky.
    for (usize at = usize{120} * kWidth; at < dip.size(); ++at) {
        kept += dip[at] == open[at] && dip[at] != bare[at] ? 1U : 0U;
        sunk += dip[at] != open[at] ? 1U : 0U;
    }
    std::printf("half in the sea, %zu pixels are it from above and %zu from in it\n", kept, sunk);
    CY_CHECK(kept > dip.size() / 8);
    CY_CHECK(sunk > dip.size() / 4);
    // The surface moves overhead.
    const auto later = pier_and(frame, alloc, sea("2", "true"), "sunk-later", 4.0F, below);
    CY_CHECK(changed(shallow, later) > shallow.size() / 20);
}

/// Lakes and rivers without being asked, and the camera half in: above the line the picture is the
/// one from the air, below it all is water, and there is one line.
void inland_waters_are_seen_from_below(AuthoredFrame& frame, Allocator& alloc) {
    const std::string pond = lake(2, "0 0 7");
    const auto under = level_at(-0.6);
    const auto air = pier_and(frame, alloc, "", "dive-dry", 3.0F, under);
    const auto wet = pier_and(frame, alloc, pond, "dive-lake", 3.0F, under);
    CY_CHECK_FALSE(water_of(frame).ocean);
    CY_CHECK(changed(air, wet) > wet.size() * 9 / 10);
    // Not deeper than it is, nor beside it.
    CY_CHECK_EQ(changed(air, pier_and(frame, alloc, lake(2, "0 0 40"), "dive-beside", 3.0F, under)),
                0U);

    const auto half = level_at(0.0);
    const auto over = pier_and(frame, alloc, "", "half-dry", 3.0F, half);
    const auto cut = pier_and(frame, alloc, pond, "half-lake", 3.0F, half);
    CY_CHECK_FALSE(water_of(frame).wholly);
    constexpr usize kMiddle = kHeight / 2;
    usize spilt = 0;
    usize dry = 0;
    for (usize at = 0; at < cut.size(); ++at) {
        const usize row = at / kWidth;
        const bool same = cut[at] == over[at];
        spilt += row + 3 < kMiddle && !same ? 1U : 0U;
        dry += row > kMiddle + 3 && same ? 1U : 0U;
    }
    std::printf("half in, %zu pixels over the line are wet and %zu under it dry\n", spilt, dry);
    CY_CHECK_EQ(spilt, 0U);
    CY_CHECK_LT(dry, cut.size() / 200);

    // Over the line it is still water where one looks down on it.
    auto dipping = from_the_pier();
    dipping.position[1] = 0.03;
    const auto bare = pier_and(frame, alloc, "", "dip-dry", 3.0F, dipping);
    const auto dip = pier_and(frame, alloc, pond, "dip-lake", 3.0F, dipping);
    CY_CHECK_FALSE(water_of(frame).wholly);
    usize shone = 0;
    for (usize at = usize{100} * kWidth; at < usize{180} * kWidth; ++at) {
        shone += dip[at] != bare[at] ? 1U : 0U;
    }
    CY_CHECK(shone > usize{60} * kWidth);

    const std::string stream =
        "node 2 - \"test\" \"River\"\n  component 6\n    field 14 true\n"
        "    field 15 \"-9 0 8 5 2 0.6; 0 0 8 5 2 0.6; 9 0 8 5 2 0.6\"\n";
    const auto dipped = pier_and(frame, alloc, stream, "dive-river", 3.0F, under);
    CY_CHECK(changed(air, dipped) > dipped.size() * 9 / 10);
    // Of a lake over a sea and a sea over a lake, the eye is in the upper.
    (void)pier_and(frame, alloc, sea("2", "true") + lake(3, "0 4 7"), "dive-tarn", 3.0F, under);
    CY_CHECK_FALSE(water_of(frame).ocean);
    (void)pier_and(frame, alloc, sea("4", "true") + lake(3, "0 0 7"), "dive-drowned", 3.0F, under);
    CY_CHECK(water_of(frame).ocean);
    // And out again nothing is left of it.
    CY_CHECK_EQ(changed(over, pier_and(frame, alloc, "", "half-dry-again", 3.0F, half)), 0U);
}

/// A river that has become the sea on all of its way is nothing that one could be in.
void a_river_in_the_sea_is_the_sea(AuthoredFrame& frame, Allocator& alloc) {
    const std::string stream =
        "node 3 - \"test\" \"River\"\n  component 6\n    field 14 true\n"
        "    field 15 \"-9 0 8 5 2 0.6; 0 0 8 5 2 0.6; 9 0 8 5 2 0.6\"\n";
    const auto under = level_at(-1.5);
    const auto alone = pier_and(frame, alloc, sea("0", "true"), "mouth-sea", 3.0F, under);
    CY_CHECK(water_of(frame).ocean);
    const auto both = pier_and(frame, alloc, sea("0", "true") + stream, "mouth", 3.0F, under);
    CY_CHECK(water_of(frame).ocean);
    CY_CHECK_EQ(changed(alone, both), 0U);

    // One that comes to it from the land becomes it on the way.
    const water::WaterOptics salt = water_of(frame).optics;
    const std::string comes =
        "node 3 - \"test\" \"River\"\n  component 6\n    field 14 true\n"
        "    field 15 \"-20 6 8 5 2 0.6; -8 0 8 5 2 0.6; 9 0 8 5 2 0.6\"\n";
    bool fresh = false;
    bool brackish = false;
    f32 lost = 0.0F;
    for (const f64 x : {-9.0, -7.0, -5.0, -3.0, 3.0}) {
        auto there = under;
        there.position[0] = x;
        (void)pier_and(frame, alloc, sea("0", "true") + comes, "mouth-way", 3.0F, there);
        const InWater in = water_of(frame);
        const f32 now = std::abs(in.optics.absorption.y - salt.absorption.y);
        CY_CHECK((lost == 0.0F || now <= lost));
        lost = now;
        fresh = fresh || !in.ocean;
        brackish = brackish || (in.ocean && in.mixed && now > 0.0F);
    }
    CY_CHECK(fresh);
    CY_CHECK(brackish);
    CY_CHECK_EQ(lost, 0.0F);
}

#if defined(CY_EDITOR_WINDOW_HAS_VFX)
/// Sparks that stand at one place, `above` the middle of the world and before the camera.
class Sparks {
public:
    Sparks(Allocator& alloc, const std::string& above)
        : scene_(alloc),
          effects_(alloc, std::string(CY_TEST_PROJECT) + "/samples/05b-editor-window/project",
                   &compile_effect_system) {
        const std::string text = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "cy::vfx::Effect"
  field 4 text "asset" ""
  field 5 bool "enabled" ""
node 0 - "fx" "Sparks"
  component 1
    field 1 0 0 0 1
    field 2 0.6 )" + above + R"( 5
    field 3 1 1 1
  component 2
    field 4 "effects/issue15_two_emitters.cyvfxdoc"
    field 5 true
)";
        CY_REQUIRE(ser::read_world(text, kPath, scene_));
        reflect::TypeRegistry types;
        CY_REQUIRE(reflect::register_scene_types(types));
        ser::AuthoringSchema schema(alloc);
        CY_REQUIRE(ser::build_authoring_schema(types, schema));
        CY_REQUIRE(ser::resolve_against(scene_, schema));
        CY_REQUIRE(effects_.initialize());
        CY_REQUIRE(effects_.load(scene_));
        for (u32 step = 0; step < 4; ++step) {
            CY_REQUIRE(effects_.step(scene_, 1.0F / 30.0F));
        }
    }
    [[nodiscard]] const vfx::SimulationWorld* world() const { return effects_.world(); }

private:
    ser::World scene_;
    SceneVfxRuntime effects_;
};

/// How much of the first spark the last frame drew.
f32 cover(const AuthoredFrame& frame) {
    CY_REQUIRE(frame.vfx_records().size() > 0U);
    return frame.vfx_records()[0].color[3];
}

/// How much brighter than `without` it is, in red and in blue.
Tint added(const Pixels& with, const Pixels& without) {
    Tint tint;
    for (usize at = 0; at < with.size(); ++at) {
        for (const auto& [sum, shift] : {std::pair{&tint.red, 0U}, std::pair{&tint.blue, 16U}}) {
            *sum += static_cast<f64>((with[at] >> shift) & 0xffU) -
                    static_cast<f64>((without[at] >> shift) & 0xffU);
        }
    }
    return tint;
}

/// Sparks in a lake lose their light and their red on their way to the eye.
void sparks_are_seen_through_a_lake(AuthoredFrame& frame, Allocator& alloc) {
    const Sparks sparks(alloc, "-0.6");
    const auto under = level_at(-0.6);
    const auto air = pier_and(frame, alloc, "", "spark-none", 3.0F, under);
    const auto lit = pier_and(frame, alloc, "", "spark-air", 3.0F, under, sparks.world());
    const f32 whole = cover(frame);
    const std::string pond = lake(2, "0 0 7", "    field 10 true\n    field 13 4\n");
    const auto dark = pier_and(frame, alloc, pond, "spark-lake-none", 3.0F, under);
    const auto wet = pier_and(frame, alloc, pond, "spark-lake", 3.0F, under, sparks.world());
    CY_CHECK_LT(cover(frame), whole * 0.8F);
    CY_CHECK(cover(frame) > 0.0F);
    const Tint in_air = added(lit, air);
    const Tint in_lake = added(wet, dark);
    std::printf("sparks add red %.0f blue %.0f in air and %.0f %.0f in a lake\n", in_air.red,
                in_air.blue, in_lake.red, in_lake.blue);
    CY_CHECK(in_air.red > 1000.0);
    CY_CHECK(changed(wet, dark) > 100U);
    CY_CHECK_LT(in_lake.red, in_air.red * 0.8);
}

/// It is the waves over the eye that say whether it is in the sea, and not the sea's level.
void sparks_know_the_waves(AuthoredFrame& frame, Allocator& alloc) {
    const Sparks sparks(alloc, "0.6");
    bool in_trough = false;
    bool in_crest = false;
    f32 whole = 0.0F;
    for (u32 moment = 0; moment < 24 && !(in_trough && in_crest); ++moment) {
        const f32 seconds = 3.0F + (0.5F * static_cast<f32>(moment));
        const auto seen = [&](f64 height, const char* looks, const char* label) {
            return pier_and(frame, alloc, sea("0", looks), label, seconds, level_at(height),
                            sparks.world());
        };
        (void)seen(-1.5, "true", "wave");
        if (!frame.in_water().has_value()) {
            continue;
        }
        const f64 top = static_cast<f64>(water_of(frame).surface.height) - 1.5;
        if (top < -0.3 && !in_trough) {
            in_trough = true;
            const auto dry = seen(top + 0.18, "false", "trough-unasked");
            whole = cover(frame);
            const auto asked = seen(top + 0.18, "true", "trough");
            CY_CHECK_FALSE(frame.in_water().has_value());
            CY_CHECK_EQ(cover(frame), whole);
            CY_CHECK_EQ(changed(dry, asked), 0U);
        }
        if (top > 0.5 && !in_crest) {
            in_crest = true;
            (void)seen(top - 0.2, "true", "crest");
            CY_CHECK(water_of(frame).ocean);
            const f32 through = cover(frame);
            (void)seen(top - 0.2, "false", "crest-unasked");
            CY_CHECK_LT(through, cover(frame));
        }
    }
    CY_CHECK(in_trough);
    CY_CHECK(in_crest);
}
#endif

void count_errors(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "ocean viewport: %s\n", message);
    }
}

/// Whether a pixel's motion leads into the picture, where its history is taken from.
bool takes_history(u32 texel, usize at) {
    const usize row = at / kWidth;
    const usize column = at % kWidth;
    const Vec2 before = Vec2{static_cast<f32>(column) + 0.5F, static_cast<f32>(row) + 0.5F} +
                        motion_pixels(texel, kWidth, kHeight);
    return before.x >= 0.0F && before.x <= static_cast<f32>(kWidth) && before.y >= 0.0F &&
           before.y <= static_cast<f32>(kHeight);
}

/// Water once had the motion of what is under it, and where that is nothing the value the motion is
/// cleared to: 13 pixels across and 9 down, from a camera that stood still.
void only_the_pier_takes_history(AuthoredFrame& frame, const ser::World& world) {
    CY_REQUIRE(frame.render(world, from_the_pier(), true, nullptr, 3.0F));
    CY_REQUIRE(frame.render(world, from_the_pier(), true, nullptr, 3.0F));
    CY_CHECK_FALSE(frame.history_dropped());
    const auto motion = frame.motion_texels();
    CY_REQUIRE_EQ(motion.size(), usize{kWidth} * kHeight);
    constexpr usize kPier = ((kHeight / 2) * kWidth) + (kWidth / 2);
    CY_CHECK_LT(length(motion_pixels(motion[kPier], kWidth, kHeight)), 0.02F);
    usize water = 0;
    // The sides of the lowest rows, where there is water over the seabed and no pier.
    for (usize y = kHeight - 40; y < kHeight; ++y) {
        for (usize x = 0; x < kWidth; x += (x == 99 ? kWidth - 199 : 1)) {
            const usize at = (y * kWidth) + x;
            water += takes_history(motion[at], at) ? 0U : 1U;
        }
    }
    CY_CHECK_EQ(water, usize{40} * 200U);
}

void a_lake_takes_no_history(AuthoredFrame& frame, Allocator& alloc) {
    (void)pier_and(frame, alloc, lake(2, "0 0 0"), "lake-first");
    (void)pier_and(frame, alloc, lake(2, "0 0 0"), "lake-second");
    CY_CHECK_FALSE(frame.history_dropped());
    const auto motion = frame.motion_texels();
    CY_REQUIRE_EQ(motion.size(), usize{kWidth} * kHeight);
    constexpr usize kInIt = (usize{260} * kWidth) + 220;
    constexpr usize kBeside = (usize{260} * kWidth) + 40;
    CY_CHECK_FALSE(takes_history(motion[kInIt], kInIt));
    CY_CHECK(takes_history(motion[kBeside], kBeside));
}

/// From below the surface has none, and the bed that is seen through the water has its own.
void the_surface_overhead_takes_no_history(AuthoredFrame& frame, Allocator& alloc) {
    for (const char* label : {"overhead-first", "overhead-second"}) {
        (void)pier_and(frame, alloc, lake(2, "0 0 7"), label, 3.0F, level_at(-0.6));
    }
    CY_CHECK_FALSE(frame.history_dropped());
    const auto motion = frame.motion_texels();
    CY_REQUIRE_EQ(motion.size(), usize{kWidth} * kHeight);
    constexpr usize kOverhead = (usize{20} * kWidth) + 60;
    constexpr usize kBed = (usize{340} * kWidth) + 60;
    CY_CHECK_FALSE(takes_history(motion[kOverhead], kOverhead));
    CY_CHECK(takes_history(motion[kBed], kBed));
}

constexpr u32 kSettle = 24;
constexpr u32 kCompared = 8;

f32 running(u32 step) {
    return 3.0F + (static_cast<f32>(step) / 60.0F);
}

/// How far running water is from `exact`, the same water drawn without the camera's jitter.
f64 running_water(AuthoredFrame& frame, const ser::World& ocean, const std::vector<Pixels>& exact,
                  bool drop_history) {
    f64 off = 0.0;
    for (u32 step = 0; step < kSettle + kCompared; ++step) {
        if (drop_history) {
            frame.look_through(100 + step);
        }
        CY_REQUIRE(frame.render(ocean, from_the_pier(), true, nullptr, running(step)));
        if (step >= kSettle) {
            const auto shown = frame.pixels();
            off += mean_difference({shown.begin(), shown.end()}, exact[step - kSettle]);
        }
    }
    return off / kCompared;
}

void water_keeps_its_shape(AuthoredFrame& frame, const ser::World& ocean,
                           const std::vector<Pixels>& exact) {
    const f64 kept = running_water(frame, ocean, exact, false);
    const f64 dropped = running_water(frame, ocean, exact, true);
    std::printf("running water off by %.4f/255 with its history, %.4f without\n", kept, dropped);
    CY_CHECK_LT(kept, dropped * 1.1);
}

rhi::Device* open_device(Allocator& alloc) {
#if defined(CY_RENDERER_METAL)
    (void)rhi::metal::register_metal_backend();
    constexpr auto backend = rhi::metal::kMetalBackendName;
#else
    (void)rhi::vulkan::register_vulkan_backend();
    constexpr auto backend = "vulkan";
#endif
    rhi::DeviceDescription device_desc;
    device_desc.application_name = "authored ocean editor smoke";
    device_desc.enable_validation = true;
    device_desc.enable_synchronisation_validation = true;
    rhi::BackendSelection selection;
    auto made = rhi::create_device(alloc, backend, device_desc, selection);
    if (!made) {
        std::puts("no requested graphics device on this machine");
        return nullptr;
    }
    return *made;
}
}  // namespace

/// From high over it, what a wave's slope hides from the smoothed normals is still seen from above.
/// Turned over, it was flat patches greener than any of the sea, with the edges of its triangles.
void the_far_sea_is_not_turned_over(AuthoredFrame& frame, Allocator& alloc) {
    ser::World ocean(alloc);
    read_ocean_only(ocean);
    cy::sample::first_light::Camera camera = from_the_pier();
    camera.position[0] = 236.0;
    camera.position[1] = 60.0;
    camera.position[2] = 262.0;
    camera.forward = normalize(Vec3{0.05F, -0.62F, 1.0F});
    constexpr usize kFar = usize{150} * kWidth;
    usize green = 0;
    for (const f32 seconds : {1.0F, 2.0F, 3.0F, 4.0F, 5.0F}) {
        const auto high = capture(frame, ocean, "high", seconds, camera);
        for (usize at = 0; at < kFar; ++at) {
            const auto red = static_cast<i32>(high[at] & 0xffU);
            green += static_cast<i32>((high[at] >> 8U) & 0xffU) - red > 10 ? 1U : 0U;
        }
    }
    std::printf("from high over the sea %zu pixels are greener than it\n", green);
    CY_CHECK_LT(green, 5U);
}

CY_TEST_CASE("the authored editor viewport renders Ocean edits from the world") {
    auto& alloc = system_allocator(MemoryDomain::Gpu);
    auto* device = open_device(alloc);
    if (device == nullptr) {
        return;
    }
    u32 errors = 0;
    device->set_validation_callback(&count_errors, &errors);
    {
        AuthoredFrame frame(alloc, *device);
        // Freeze temporal jitter for matched pixel comparisons.
        const auto initialized = frame.initialize(kWidth, kHeight, CY_TEST_PROJECT, false);
        if (!initialized) {
            std::fprintf(stderr, "%s\n", initialized.error().message);
        }
        CY_REQUIRE(initialized.has_value());
        ocean_only(frame, alloc);
        compare(frame, alloc);
        the_far_sea_is_not_turned_over(frame, alloc);
        a_new_wind_comes_up(frame, alloc);
        lakes_are_drawn(frame, alloc);
        lakes_follow_the_wind(frame, alloc);
        rivers_are_drawn(frame, alloc);
        water_is_in_the_shade(frame, alloc);
        the_sea_is_seen_from_below(frame, alloc);
        inland_waters_are_seen_from_below(frame, alloc);
        a_river_in_the_sea_is_the_sea(frame, alloc);
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
        sparks_are_seen_through_a_lake(frame, alloc);
        sparks_know_the_waves(frame, alloc);
#endif
    }
    CY_CHECK_EQ(errors, 0U);
    rhi::destroy_device(alloc, device);
}

CY_TEST_CASE("the authored editor viewport's running water is not blurred by its history") {
    auto& alloc = system_allocator(MemoryDomain::Gpu);
    ser::World ocean(alloc);
    read_ocean_only(ocean);
    reflect::TypeRegistry types;
    CY_REQUIRE(reflect::register_scene_types(types));
    WorldView pier(alloc);
    CY_REQUIRE(pier.open(CY_TEST_PROJECT, kPath, types));
    u32 errors = 0;
    std::vector<Pixels> exact;
    // A device draws one frame object's materials, so the picture to compare with has its own.
    for (const bool temporal : {false, true}) {
        auto* device = open_device(alloc);
        if (device == nullptr) {
            return;
        }
        device->set_validation_callback(&count_errors, &errors);
        {
            AuthoredFrame frame(alloc, *device);
            CY_REQUIRE(frame.initialize(kWidth, kHeight, CY_TEST_PROJECT, temporal, temporal));
            for (u32 step = kSettle; !temporal && step < kSettle + kCompared; ++step) {
                exact.push_back(capture(frame, ocean, "plain", running(step)));
            }
            if (temporal) {
                only_the_pier_takes_history(frame, pier.world());
                water_keeps_its_shape(frame, ocean, exact);
                a_lake_takes_no_history(frame, alloc);
                the_surface_overhead_takes_no_history(frame, alloc);
            }
        }
        rhi::destroy_device(alloc, device);
    }
    CY_CHECK_EQ(errors, 0U);
}
