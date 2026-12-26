// SPDX-License-Identifier: MIT
// `integration.play_host_without_vulkan` — the play host as a build without the Vulkan renderer
// links it: play_host.cpp against presenter_unavailable.cpp (samples/play/CMakeLists.txt). That
// this binary links at all is most of the claim; the cases are what such a build does when run.

#include <cy/core/memory/system_allocator.h>
#include <cy/platform/sdl3_display_server.h>
#include <cy/test/test.h>

#include <array>
#include <string_view>

#include "play_host.h"
#include "presenter.h"

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

}  // namespace

CY_TEST_CASE("without the Vulkan renderer the presenter refuses to start, naming --no-draw") {
    cy::Sdl3DisplayServer display;
    cy::play::Presenter presenter(allocator());
    const cy::Status started =
        presenter.start(display, cy::kInvalidWindow, nullptr, cy::play::PresenterOptions{});
    CY_REQUIRE_FALSE(started.has_value());
    CY_CHECK(started.error().code == cy::ErrorCode::Unsupported);
    CY_CHECK(std::string_view(started.error().message).find("--no-draw") != std::string_view::npos);
    CY_CHECK(presenter.device() == nullptr);
    CY_CHECK_EQ(presenter.validation_errors(), 0U);
}

CY_TEST_CASE("without the Vulkan renderer the host opens a headless window and closes it") {
    cy::play::PlayHost host(allocator());
    cy::play::PlayOptions options;
    options.title = "play_host_without_vulkan";
    options.headless = true;
    const cy::Status opened = host.open(options);
    CY_REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
    CY_CHECK(host.device() == nullptr);
    CY_CHECK_EQ(host.icon_refused(), std::string_view("no icon was given"));
    host.close();
}

CY_TEST_CASE("the host hands its icon to the window, and says what the platform answered") {
    cy::play::PlayHost host(allocator());
    const std::array<cy::u8, 4> pixel = {255, 128, 0, 255};
    cy::play::PlayOptions options;
    options.headless = true;
    options.icon.pixels = pixel.data();
    options.icon.width = 1;
    options.icon.height = 1;
    const cy::Status opened = host.open(options);
    CY_REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
    // SDL's dummy driver has no window icons. Its refusal is an answer only a call that reached the
    // window can get.
    CY_CHECK_EQ(host.icon_refused(), std::string_view("That operation is not supported"));
    host.close();
}
