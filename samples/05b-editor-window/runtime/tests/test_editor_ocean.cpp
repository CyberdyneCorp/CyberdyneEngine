// SPDX-License-Identifier: MIT
#include <cy_reflect_generated_scene.h>
#include "authored_frame.h"
#include "golden.h"
#include "transaction_bytes.h"

#include <cy/backends/rhi/backend.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/test/test.h>
#include <cy_features.h>

#if defined(CY_RENDERER_METAL)
#    include <cy/backends/rhi-metal/backend.h>
#elif defined(CY_RENDERER_VULKAN)
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif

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

Pixels capture(AuthoredFrame& frame, const ser::World& world, const char* label,
               f32 seconds = 3.0F) {
    cy::sample::first_light::Camera camera;
    camera.position[0] = 0.0;
    camera.position[1] = 3.2;
    camera.position[2] = 8.0;
    camera.forward = normalize(Vec3{0.0F, -0.26F, -1.0F});
    camera.up = {0, 1, 0};
    camera.fov_y_radians = 0.9F;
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

void ocean_only(AuthoredFrame& frame, Allocator& alloc) {
    ser::World ocean(alloc);
    CY_REQUIRE(ser::read_world(R"(cyworld 1
type 1 runtime "Ocean"
  field 1 bool "enabled" ""
node 0 - "test" "Ocean"
  component 1
    field 1 true
)",
                               kPath, ocean));
    const auto current = capture(frame, ocean, "ocean");
    CY_CHECK(changed(current, capture(frame, ocean, "ocean-later", 4.0F)) > current.size() / 20);
}

void count_errors(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "ocean viewport: %s\n", message);
    }
}
}  // namespace

CY_TEST_CASE("the authored editor viewport renders Ocean edits from the world") {
    auto& alloc = system_allocator(MemoryDomain::Gpu);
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
        return;
    }
    auto* device = *made;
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
    }
    CY_CHECK_EQ(errors, 0U);
    rhi::destroy_device(alloc, device);
}
