// SPDX-License-Identifier: MIT
// `core-platform-abstraction`, "DisplayServer": the display server makes the surface and the Vulkan
// backend presents to it, neither knowing the other's side of it.
//
// Over SDL's offscreen driver, whose surface is VK_EXT_headless_surface: a real VkSurfaceKHR, by
// the call every window's comes from, on a machine with no display. That the backend holds no
// platform conditional is tools/layercheck's `hostifdef`.

#include <cy/platform/sdl3_display_server.h>
#include <cy/platform/sdl3_platform.h>
#include <cy/test/test.h>

#include <cstdio>
#include <string_view>

#include "device.h"

namespace {

using namespace cy;

struct Offscreen {
    Offscreen() {
        CY_REQUIRE(process.initialise(0, nullptr).has_value());
        CY_REQUIRE(process.set_environment_variable("SDL_VIDEO_DRIVER", "offscreen").has_value());
        CY_REQUIRE(display.initialise().has_value());
    }
    ~Offscreen() {
        display.shutdown();
        process.shutdown();
    }
    Offscreen(const Offscreen&) = delete;
    Offscreen& operator=(const Offscreen&) = delete;
    Sdl3Platform process;
    Sdl3DisplayServer display;
};

}  // namespace

CY_TEST_CASE("the display server's surface is what the Vulkan backend builds a swapchain on") {
    Offscreen offscreen;
    const render_test::DeviceFixture fixture("vulkan", "display surface", true, true, true);
    if (!fixture.is(rhi::BackendKind::Vulkan)) {
        fixture.report_skip();
        return;
    }
    // CMakeLists.txt asks for Mesa's software driver, which has such a surface. NVIDIA's has none,
    // and crashes on one that another installed driver let the instance make.
    const char* const driver = fixture.device().capabilities().device_name();
    if (std::string_view(driver).find("llvmpipe") == std::string_view::npos) {
        std::fprintf(stderr, "SKIPPED: %s may not have a headless surface\n", driver);
        return;
    }
    DisplayServer& display = offscreen.display;
    CY_REQUIRE(display.has_feature(Feature::VulkanSurface));
    WindowDescription wanted;
    wanted.size = Extent{96, 64};
    const auto window = display.create_window(wanted);
    CY_REQUIRE(window.has_value());

    // Without the instance there is nothing to make one against.
    SurfaceDescription vulkan;
    vulkan.api = GraphicsApi::Vulkan;
    CY_CHECK_FALSE(display.create_surface(*window, vulkan).has_value());
    vulkan.api_instance = rhi::vulkan::vulkan_instance_handle(fixture.device());
    const auto surface = display.create_surface(*window, vulkan);
    CY_REQUIRE_MESSAGE(surface.has_value(), (surface ? "" : surface.error().message));
    CY_CHECK(surface->api == GraphicsApi::Vulkan);
    CY_REQUIRE(surface->handle != nullptr);

    rhi::SwapchainDescription description;
    description.native_surface = surface->handle;
    description.extent = {96, 64};
    const auto swapchain = fixture.device().create_swapchain(description);
    CY_REQUIRE_MESSAGE(swapchain.has_value(), (swapchain ? "" : swapchain.error().message));
    const auto info = fixture.device().swapchain_info(*swapchain);
    CY_CHECK_EQ(info.extent.width, 96U);
    CY_CHECK_EQ(info.extent.height, 64U);
    CY_CHECK(info.image_count >= 1U);
    CY_CHECK_EQ(fixture.validation_errors(), 0U);

    fixture.device().destroy_swapchain(*swapchain);
    CY_REQUIRE(fixture.device().wait_idle().has_value());
    display.destroy_surface(*surface);
    display.destroy_window(*window);
}
