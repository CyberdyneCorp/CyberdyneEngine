// SPDX-License-Identifier: MIT
#include <cy_reflect_generated_scene.h>
#include "authored_frame.h"
#include "golden.h"
#include "motion_pixels.h"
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

Pixels capture(AuthoredFrame& frame, const ser::World& world, const char* label,
               f32 seconds = 3.0F) {
    const cy::sample::first_light::Camera camera = from_the_pier();
    const auto rendered = frame.render(world, camera, true, nullptr, seconds);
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
                f32 seconds = 3.0F) {
    reflect::TypeRegistry types;
    CY_REQUIRE(reflect::register_scene_types(types));
    ser::AuthoringSchema schema(alloc);
    CY_REQUIRE(ser::build_authoring_schema(types, schema));
    ser::World world(alloc);
    CY_REQUIRE(ser::read_world(kPierAnd + more, kPath, world));
    CY_REQUIRE(ser::resolve_against(world, schema));
    return capture(frame, world, label, seconds);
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
        a_new_wind_comes_up(frame, alloc);
        lakes_are_drawn(frame, alloc);
        lakes_follow_the_wind(frame, alloc);
        rivers_are_drawn(frame, alloc);
        water_is_in_the_shade(frame, alloc);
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
            }
        }
        rhi::destroy_device(alloc, device);
    }
    CY_CHECK_EQ(errors, 0U);
}
