// SPDX-License-Identifier: MIT
// `unit.play_host` — what a player is told when the graphics device is lost. See loss_message.h.

#include <cy/core/platform/display_server.h>
#include <cy/core/platform/system_integration.h>
#include <cy/test/test.h>

#include <string>

#include "loss_message.h"

namespace {

/// A desktop that keeps the dialogue it was asked for, and may have none to show.
class Desktop final : public cy::DisplayServer {
public:
    explicit Desktop(bool dialogs) noexcept : dialogs_(dialogs) {}
    [[nodiscard]] std::string_view name() const override { return "recording"; }
    [[nodiscard]] bool has_feature(cy::Feature feature) const override {
        return dialogs_ && feature == cy::Feature::NativeMessageDialog;
    }
    cy::Expected<cy::usize, cy::Error> show_message_dialog(
        const cy::MessageDialogDescription& description) override {
        ++shown;
        title = description.title;
        text = description.text;
        error = description.severity == cy::MessageSeverity::Error;
        return cy::usize{0};
    }

    int shown = 0;
    bool error = false;
    std::string title;
    std::string text;

    // What no case here asks.
    cy::Expected<cy::WindowId, cy::Error> create_window(const cy::WindowDescription&) override {
        return no();
    }
    void destroy_window(cy::WindowId) override {}
    [[nodiscard]] bool window_exists(cy::WindowId) const override { return false; }
    cy::Expected<cy::Point, cy::Error> window_position(cy::WindowId) const override { return no(); }
    cy::Status set_window_position(cy::WindowId, cy::Point) override { return no(); }
    cy::Expected<cy::Extent, cy::Error> window_size(cy::WindowId) const override { return no(); }
    cy::Status set_window_size(cy::WindowId, cy::Extent) override { return no(); }
    cy::Status set_window_minimum_size(cy::WindowId, cy::Extent) override { return no(); }
    cy::Status set_window_maximum_size(cy::WindowId, cy::Extent) override { return no(); }
    cy::Status set_window_title(cy::WindowId, const char*) override { return no(); }
    cy::Status set_window_icon(cy::WindowId, const cy::IconImage&) override { return no(); }
    cy::Expected<cy::WindowMode, cy::Error> window_mode(cy::WindowId) const override {
        return no();
    }
    cy::Status set_window_mode(cy::WindowId, cy::WindowMode) override { return no(); }
    cy::Expected<cy::WindowFlags, cy::Error> window_flags(cy::WindowId) const override {
        return no();
    }
    cy::Expected<cy::f32, cy::Error> window_dpi_scale(cy::WindowId) const override { return no(); }
    cy::Expected<cy::ScreenId, cy::Error> window_screen(cy::WindowId) const override {
        return no();
    }
    cy::Expected<cy::VSyncMode, cy::Error> window_vsync(cy::WindowId) const override {
        return no();
    }
    cy::Status set_window_vsync(cy::WindowId, cy::VSyncMode) override { return no(); }
    [[nodiscard]] cy::usize screen_count() const override { return 0; }
    cy::Expected<cy::ScreenInfo, cy::Error> screen(cy::usize) const override { return no(); }
    cy::Expected<cy::ScreenInfo, cy::Error> screen_by_id(cy::ScreenId) const override {
        return no();
    }
    cy::Expected<cy::NativeSurface, cy::Error> create_surface(
        cy::WindowId, const cy::SurfaceDescription&) override {
        return no();
    }
    void destroy_surface(const cy::NativeSurface&) override {}
    void pump_events() override {}
    bool poll_event(cy::WindowEvent&) override { return false; }
    cy::u32 take_dropped_event_count() override { return 0; }

private:
    [[nodiscard]] static cy::Unexpected<cy::Error> no() {
        return cy::fail(cy::ErrorCode::Unsupported, "not in this case");
    }

    bool dialogs_;
};

}  // namespace

CY_TEST_CASE("a lost device's message says what to do, and where the report is when there is one") {
    const std::string with = cy::play::loss_message("/saves/crashes/crash-1-2-graphics.txt");
    CY_CHECK_NE(with.find("graphics card stopped responding"), std::string::npos);
    CY_CHECK_NE(with.find("Start the game again"), std::string::npos);
    CY_CHECK(with.ends_with("\n/saves/crashes/crash-1-2-graphics.txt"));
    // A game with no crash handler has no report, and does not claim one.
    CY_CHECK_EQ(cy::play::loss_message("").find("report"), std::string::npos);
    CY_CHECK_EQ(cy::play::loss_message(nullptr), cy::play::loss_message(""));
}

CY_TEST_CASE("a person gets the dialogue, and a run nobody watches never waits on one") {
    Desktop desktop(true);
    cy::play::tell_device_lost(desktop, cy::WindowId{}, "A Game", false);
    CY_CHECK_EQ(desktop.shown, 0);
    cy::play::tell_device_lost(desktop, cy::WindowId{}, "A Game", true);
    CY_CHECK_EQ(desktop.shown, 1);
    CY_CHECK(desktop.error);
    CY_CHECK_EQ(desktop.title, "A Game");
    CY_CHECK_NE(desktop.text.find("graphics card"), std::string::npos);

    Desktop bare(false);
    cy::play::tell_device_lost(bare, cy::WindowId{}, "A Game", true);
    CY_CHECK_EQ(bare.shown, 0);
}
