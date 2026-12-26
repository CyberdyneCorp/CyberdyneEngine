// SPDX-License-Identifier: MIT
// The desktop around the window, over SDL's dummy driver, which has a clipboard
// and nothing to look at: what works there works, and what does not is refused by the feature's
// name rather than pretended.
//
// NOT COVERED HERE, because no machine without a person can show it: a native dialog answered, a
// cursor's shape, a status item's menu, a screen kept lit. The refusals are, and so is the engine's
// own file dialog, in integration.ui_platform.

#include <SDL3/SDL.h>
#include <cy/platform/sdl3_display_server.h>
#include <cy/test/test.h>

#include <array>
#include <string>
#include <string_view>

namespace {

using namespace cy;

struct Desktop {
    Desktop() {
        CY_REQUIRE(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE));
        CY_REQUIRE(server.initialise().has_value());
        WindowDescription description;
        description.size = Extent{64, 64};
        const auto made = server.create_window(description);
        CY_REQUIRE(made.has_value());
        window = *made;
    }
    ~Desktop() { server.shutdown(); }
    Desktop(const Desktop&) = delete;
    Desktop& operator=(const Desktop&) = delete;

    Sdl3DisplayServer server;
    WindowId window = kInvalidWindow;
};

template <typename Result>
[[nodiscard]] bool refused_as(const Result& result, Feature feature) {
    return !result && result.error().code == ErrorCode::Unsupported &&
           std::string_view(result.error().message) == feature_name(feature);
}

}  // namespace

CY_TEST_CASE("sdl3 system: text is put on the clipboard and read back whole") {
    Desktop desktop;
    CY_REQUIRE(desktop.server.has_feature(Feature::Clipboard));
    const std::string text = "na\xC3\xAFve \xE6\xBC\xA2\xE5\xAD\x97\nsecond line";
    CY_REQUIRE(desktop.server.set_clipboard_text(text).has_value());
    const auto length = desktop.server.clipboard_text(nullptr, 0);
    CY_REQUIRE(length.has_value());
    CY_CHECK_EQ(*length, text.size());
    std::array<char, 64> buffer{};
    CY_REQUIRE(desktop.server.clipboard_text(buffer.data(), buffer.size()).has_value());
    CY_CHECK_EQ(std::string_view(buffer.data()), text);
    // One byte short of its terminator: refused, not cut.
    const auto shorter = desktop.server.clipboard_text(buffer.data(), text.size());
    CY_REQUIRE_FALSE(shorter.has_value());
    CY_CHECK_EQ(shorter.error().code, ErrorCode::BufferTooSmall);
}

CY_TEST_CASE("sdl3 system: a picture is put on the clipboard and read back to the pixel") {
    Desktop desktop;
    std::array<u8, usize{5} * 3U * 4U> picture{};
    for (usize at = 0; at < picture.size(); ++at) {
        picture[at] = static_cast<u8>(at * 7U);
    }
    CY_REQUIRE(desktop.server.set_clipboard_text("words").has_value());
    const auto none = desktop.server.clipboard_image(nullptr, 0);
    CY_REQUIRE_FALSE(none.has_value());
    CY_CHECK_EQ(none.error().code, ErrorCode::NotFound);
    CY_REQUIRE(desktop.server.set_clipboard_image({picture.data(), 5, 3}).has_value());
    const auto extent = desktop.server.clipboard_image(nullptr, 0);
    CY_REQUIRE(extent.has_value());
    CY_CHECK_EQ(extent->width, 5);
    CY_CHECK_EQ(extent->height, 3);
    std::array<u8, picture.size()> back{};
    CY_CHECK_FALSE(desktop.server.clipboard_image(back.data(), back.size() - 1U).has_value());
    CY_REQUIRE(desktop.server.clipboard_image(back.data(), back.size()).has_value());
    CY_CHECK(back == picture);
    CY_CHECK_FALSE(desktop.server.set_clipboard_image({picture.data(), 0, 3}).has_value());
}

CY_TEST_CASE("sdl3 system: with nothing to look at, what needs a desktop is refused by its name") {
    Desktop desktop;
    DisplayServer& server = desktop.server;
    for (const Feature feature :
         {Feature::NativeFileDialog, Feature::NativeMessageDialog, Feature::CustomCursor,
          Feature::ImePositioning, Feature::OnScreenKeyboard, Feature::ScreenOrientation,
          Feature::KeepAwake, Feature::SystemTray}) {
        CY_TEST_INFO(feature_name(feature));
        CY_CHECK_FALSE(server.has_feature(feature));
    }
    const std::array<u8, 4> pixel{};
    CY_CHECK(refused_as(server.show_file_dialog({}), Feature::NativeFileDialog));
    CY_CHECK(refused_as(server.show_message_dialog({}), Feature::NativeMessageDialog));
    CY_CHECK(refused_as(server.set_cursor(CursorShape::Hand), Feature::CustomCursor));
    CY_CHECK(refused_as(server.set_custom_cursor({pixel.data(), 1, 1}, {}), Feature::CustomCursor));
    CY_CHECK(refused_as(server.set_text_input_area(desktop.window, {}), Feature::ImePositioning));
    CY_CHECK(refused_as(server.allow_orientations(ScreenOrientation::Landscape),
                        Feature::ScreenOrientation));
    CY_CHECK(refused_as(server.set_keep_awake(true), Feature::KeepAwake));
    CY_CHECK(refused_as(server.create_tray({}), Feature::SystemTray));
    CY_CHECK_FALSE(server.on_screen_keyboard_visible(desktop.window));
    CY_CHECK(server.file_dialog_state(1) == FileDialogState::Unknown);
    CY_CHECK_EQ(server.file_dialog_path_count(1), 0U);
}

CY_TEST_CASE("sdl3 system: a transparent window nobody can show is made opaque, and is made") {
    Desktop desktop;
    CY_REQUIRE_FALSE(desktop.server.has_feature(Feature::WindowTransparency));
    WindowDescription description;
    description.size = Extent{32, 32};
    description.flags = WindowFlags::Transparent;
    const auto window = desktop.server.create_window(description);
    CY_REQUIRE(window.has_value());
    const auto flags = desktop.server.window_flags(*window);
    CY_REQUIRE(flags.has_value());
    CY_CHECK_FALSE(has_flag(*flags, WindowFlags::Transparent));
}
