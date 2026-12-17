// SPDX-License-Identifier: MIT
#include "authored_frame.h"
#include "golden.h"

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

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace cy;
namespace ser = cy::scene::serialization;
using cy::sample::editor_window::AuthoredFrame;

std::string world_file(const char* cover, bool enabled) {
    std::string world = R"(cyworld 1
type 1 runtime "CloudVolume"
  field 1 bool "enabled" ""
  field 2 text "cover" ""
  field 3 bool "override_coverage" ""
  field 4 float "coverage" ""
  field 5 text "quality" ""
  field 6 text "self_shadow" ""
type 2 runtime "Transform"
  field 7 quat "rotation" ""
  field 8 vec3 "translation" ""
  field 9 vec3 "scale" ""
type 3 runtime "MeshRenderer"
  field 10 text "mesh" ""
node 0 - "test" "Volumetric Clouds"
  component 1
    field 1 )";
    world += enabled ? "true\n" : "false\n";
    world += "    field 2 \"";
    world += cover;
    world += R"("
    field 3 false
    field 4 0.57
    field 5 "balanced"
    field 6 "neutral"
node 1 - "test" "Foreground box"
  component 2
    field 7 0 0 0 1
    field 8 0 0 0
    field 9 1 1 1
  component 3
    field 10 "content/beauty/meshes/block.cyprim"
)";
    return world;
}

// The generated Inspector test verifies these bytes after saving and reopening the world.
std::string reopened_world() {
    constexpr auto path =
        CY_TEST_PROJECT "/samples/05b-editor-window/runtime/tests/data/cloud_volume.cyworld";
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input.is_open()) {
        CY_CHECK_MESSAGE(false, "Cannot open cloud_volume.cyworld");
        return {};
    }
    const std::streamoff size = input.tellg();
    if (size <= 0) {
        CY_CHECK_MESSAGE(false, "Empty or unreadable fixture: cloud_volume.cyworld");
        return {};
    }
    std::string bytes(static_cast<std::size_t>(size), '\0');
    if (!input.seekg(0).read(bytes.data(), size)) {
        CY_CHECK_MESSAGE(false, "Incomplete read of cloud_volume.cyworld");
        return {};
    }
    return bytes;
}

void count_errors(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "cloud viewport: %s\n", message);
    }
}
}  // namespace

CY_TEST_CASE("the saved cloud fixture reopens without a graphics device") {
    ser::World world(system_allocator(MemoryDomain::Gpu));
    const auto source = reopened_world();
    if (source.empty()) {
        return;
    }
    CY_REQUIRE(ser::read_world(source, "cloud_volume.cyworld", world).has_value());
    CY_CHECK_EQ(world.nodes().size(), 1U);
}

CY_TEST_CASE("the authored editor viewport renders volumetric cloud settings from the world") {
    auto& alloc = system_allocator(MemoryDomain::Gpu);
#if defined(CY_RENDERER_METAL)
    (void)rhi::metal::register_metal_backend();
    constexpr auto backend = rhi::metal::kMetalBackendName;
#else
    (void)rhi::vulkan::register_vulkan_backend();
    constexpr auto backend = "vulkan";
#endif
    rhi::DeviceDescription device_desc;
    device_desc.application_name = "volumetric clouds editor smoke";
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
        constexpr u32 width = 640;
        constexpr u32 height = 360;
        constexpr usize pixel_count = static_cast<usize>(width) * height;
        constexpr usize center_pixel = (static_cast<usize>(width) * (height / 2U)) + (width / 2U);
        const auto initialized = frame.initialize(width, height, CY_TEST_PROJECT);
        CY_REQUIRE(initialized.has_value());
        if (!initialized) {
            std::fprintf(stderr, "%s\n", initialized.error().message);
        } else {
            cy::sample::first_light::Camera camera;
            camera.position[0] = 0.0;
            camera.position[1] = 0.35;
            camera.position[2] = 4.0;
            camera.forward = normalize(Vec3{0.0F, 0.09F, -1.0F});
            camera.up = {0.0F, 1.0F, 0.0F};
            camera.fov_y_radians = 0.9F;

            std::vector<u32> prior;
            for (const auto* const setting : {"clear", "overcast", "reopened"}) {
                const bool reopened = std::string_view(setting) == "reopened";
                const auto source = reopened ? reopened_world() : world_file(setting, true);
                if (reopened && source.empty()) {
                    break;
                }
                ser::World world(alloc);
                const auto loaded = ser::read_world(source, "clouds.cyworld", world);
                CY_REQUIRE(loaded.has_value());
                if (!loaded) {
                    break;
                }
                const auto rendered = frame.render(world, camera, true, nullptr, 18.0F);
                CY_REQUIRE(rendered.has_value());
                if (!rendered) {
                    std::fprintf(stderr, "%s\n", rendered.error().message);
                    break;
                }
                const auto pixels = frame.pixels();
                CY_REQUIRE(pixels.size() == pixel_count);
                if (pixels.size() != pixel_count) {
                    break;
                }
                if (prior.empty()) {
                    prior.assign(pixels.begin(), pixels.end());
                } else {
                    u32 changed = 0;
                    for (u32 i = 0; i < pixels.size(); ++i) {
                        changed += prior[i] != pixels[i] ? 1U : 0U;
                    }
                    CY_CHECK(changed > width * height / 3);
                    if (!reopened) {
                        // Only the two synthetic worlds contain the foreground box.
                        CY_CHECK_EQ(prior[center_pixel], pixels[center_pixel]);
                    }
                }
                if (const char* output = std::getenv("CY_EDITOR_CLOUD_CAPTURE");
                    output != nullptr) {
                    cy::render_test::Image image(alloc);
                    image.width = width;
                    image.height = height;
                    CY_REQUIRE(image.texels.append(pixels).has_value());
                    const std::string file = std::string(output) + "-" + setting + ".png";
                    CY_CHECK(cy::render_test::write_png(file.c_str(), image).has_value());
                }
            }
        }
    }
    CY_CHECK_EQ(errors, 0U);
    rhi::destroy_device(alloc, device);
}
