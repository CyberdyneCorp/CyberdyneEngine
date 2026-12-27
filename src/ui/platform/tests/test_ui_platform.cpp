// SPDX-License-Identifier: MIT
// `integration.ui_platform`: a player asked for a file with and without a desktop's dialog, text
// copied to the desktop, and an interface laid out again when its window changes screen.

#include <cy/platform/headless_display_server.h>
#include <cy/test/test.h>
#include <cy/ui/platform/file_chooser.h>
#include <cy/ui/platform/window_interface.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "fixture.h"

namespace {

namespace files = std::filesystem;
using namespace cy;
using namespace cy::ui;
using toolkit_test::Kit;

/// A display server with the desktop's own dialog, answered by the case.
class DesktopWithDialogs final : public DisplayServer {
public:
    FileDialogState answer = FileDialogState::Open;
    bool refuses = false;
    std::string text;
    TextInputArea area;
    u32 shown = 0;
    u32 closed = 0;

    [[nodiscard]] std::string_view name() const override { return "with-dialogs"; }
    [[nodiscard]] bool has_feature(Feature feature) const override {
        return feature == Feature::NativeFileDialog || feature == Feature::Clipboard ||
               feature == Feature::ImePositioning;
    }
    Expected<DialogId, Error> show_file_dialog(const FileDialogDescription& /*what*/) override {
        ++shown;
        if (refuses) {
            return fail(ErrorCode::Unavailable, "refused");
        }
        return DialogId{7};
    }
    [[nodiscard]] FileDialogState file_dialog_state(DialogId dialog) const override {
        return dialog == 7 ? answer : FileDialogState::Unknown;
    }
    [[nodiscard]] usize file_dialog_path_count(DialogId /*dialog*/) const override { return 2; }
    [[nodiscard]] std::string_view file_dialog_path(DialogId /*dialog*/,
                                                    usize index) const override {
        return index == 0 ? "/one.sav" : "/two.sav";
    }
    void close_file_dialog(DialogId /*dialog*/) override { ++closed; }
    Status set_clipboard_text(std::string_view next) override {
        text = next;
        return ok();
    }
    Expected<usize, Error> clipboard_text(char* buffer, usize capacity) const override {
        if (buffer != nullptr) {
            CY_REQUIRE(capacity > text.size());
            std::copy_n(text.c_str(), text.size() + 1U, buffer);
        }
        return text.size();
    }
    Status set_text_input_area(WindowId /*window*/, const TextInputArea& next) override {
        area = next;
        return ok();
    }

    // What no case here asks.
    Expected<WindowId, Error> create_window(const WindowDescription&) override { return no(); }
    void destroy_window(WindowId) override {}
    [[nodiscard]] bool window_exists(WindowId) const override { return false; }
    Expected<Point, Error> window_position(WindowId) const override { return no(); }
    Status set_window_position(WindowId, Point) override { return no(); }
    Expected<Extent, Error> window_size(WindowId) const override { return no(); }
    Status set_window_size(WindowId, Extent) override { return no(); }
    Status set_window_minimum_size(WindowId, Extent) override { return no(); }
    Status set_window_maximum_size(WindowId, Extent) override { return no(); }
    Status set_window_title(WindowId, const char*) override { return no(); }
    Status set_window_icon(WindowId, const IconImage&) override { return no(); }
    Expected<WindowMode, Error> window_mode(WindowId) const override { return no(); }
    Status set_window_mode(WindowId, WindowMode) override { return no(); }
    Expected<WindowFlags, Error> window_flags(WindowId) const override { return no(); }
    Expected<f32, Error> window_dpi_scale(WindowId) const override { return no(); }
    Expected<ScreenId, Error> window_screen(WindowId) const override { return no(); }
    Expected<VSyncMode, Error> window_vsync(WindowId) const override { return no(); }
    Status set_window_vsync(WindowId, VSyncMode) override { return no(); }
    [[nodiscard]] usize screen_count() const override { return 0; }
    Expected<ScreenInfo, Error> screen(usize) const override { return no(); }
    Expected<ScreenInfo, Error> screen_by_id(ScreenId) const override { return no(); }
    Expected<NativeSurface, Error> create_surface(WindowId, const SurfaceDescription&) override {
        return no();
    }
    void destroy_surface(const NativeSurface&) override {}
    void pump_events() override {}
    bool poll_event(WindowEvent&) override { return false; }
    u32 take_dropped_event_count() override { return 0; }

private:
    [[nodiscard]] static Unexpected<Error> no() {
        return fail(ErrorCode::Unsupported, "not in this case");
    }
};

/// saves/ with a folder, two saves, a picture and a hidden file.
class Saves {
public:
    explicit Saves(const char* name)
        : path_(files::path(CY_TEST_BINARY_DIR) / "ui-platform" / name) {
        files::remove_all(path_);
        files::create_directories(path_ / "older");
        for (const char* file :
             {"alpha.sav", "beta.SAV", "shot.png", ".hidden.sav", "older/first.sav"}) {
            std::ofstream(path_ / file) << file;
        }
        text_ = path_.string();
    }
    ~Saves() {
        std::error_code ignored;
        files::remove_all(path_, ignored);
    }
    Saves(const Saves&) = delete;
    Saves& operator=(const Saves&) = delete;

    [[nodiscard]] const char* path() const { return text_.c_str(); }
    [[nodiscard]] bool is(std::string_view chosen, const char* file) const {
        std::error_code failed;
        return files::equivalent(files::path(chosen), path_ / file, failed);
    }

private:
    files::path path_;
    std::string text_;
};

struct Asked {
    explicit Asked(DisplayServer& display)
        : chooser(toolkit_test::allocator(), display, kit.toolkit) {
        CY_REQUIRE(kit.started);
    }

    [[nodiscard]] WidgetId part(const char* id) const { return kit.toolkit.find(kNoElement, id); }
    [[nodiscard]] std::vector<std::string> rows() const {
        const WidgetId list = part("file-chooser-list");
        std::vector<std::string> out;
        for (u32 index = 0; index < kit.toolkit.item_count(list); ++index) {
            Array<char> text(toolkit_test::allocator());
            CY_REQUIRE(kit.toolkit.item_text(list, index, text).has_value());
            out.emplace_back(text.data(), text.size());
        }
        return out;
    }
    void pick(u32 row) {
        CY_REQUIRE(kit.toolkit.set_selected(part("file-chooser-list"), row).has_value());
    }
    /// One frame as a game runs it: what the player did, the chooser, and the events forgotten.
    [[nodiscard]] FileDialogState frame() {
        const FileDialogState state = chooser.update();
        kit.toolkit.clear_events();
        CY_REQUIRE(kit.frame());
        return state;
    }
    [[nodiscard]] FileDialogState click(const char* id) {
        kit.click(kit.centre(part(id)));
        return frame();
    }

    Kit kit;
    FileChooser chooser;
};

const FileDialogFilter kSaves[] = {{"Saved games", "sav;bak"}};

[[nodiscard]] FileDialogDescription ask(const char* location,
                                        FileDialogKind kind = FileDialogKind::OpenFile) {
    FileDialogDescription description;
    description.kind = kind;
    description.location = location;
    return description;
}

}  // namespace

CY_TEST_CASE("with no native file dialog the engine shows its own, and a file is chosen in it") {
    HeadlessDisplayServer display;
    CY_REQUIRE(display.initialise().has_value());
    CY_REQUIRE_FALSE(display.has_feature(Feature::NativeFileDialog));
    const Saves saves("open");
    Asked asked(display);
    FileDialogDescription only_saves = ask(saves.path());
    only_saves.filters = kSaves;
    only_saves.filter_count = 1;
    CY_REQUIRE(asked.chooser.open(only_saves).has_value());
    CY_CHECK_FALSE(asked.chooser.native());
    CY_REQUIRE(asked.kit.frame());
    CY_CHECK(asked.kit.toolkit.is_open(asked.chooser.dialog()));
    // Folders first, then what the filter names whatever its case; nothing hidden.
    CY_CHECK(asked.rows() == std::vector<std::string>{"../", "older/", "alpha.sav", "beta.SAV"});
    CY_CHECK(asked.frame() == FileDialogState::Open);

    // Into the folder and back out of it.
    asked.pick(1);
    CY_CHECK(asked.click("file-chooser-accept") == FileDialogState::Open);
    CY_CHECK(asked.rows() == std::vector<std::string>{"../", "first.sav"});
    CY_CHECK(saves.is(asked.chooser.directory(), "older"));
    asked.pick(0);
    CY_CHECK(asked.click("file-chooser-accept") == FileDialogState::Open);
    CY_CHECK_EQ(asked.rows().size(), 4U);

    asked.pick(2);
    CY_CHECK(asked.click("file-chooser-accept") == FileDialogState::Accepted);
    CY_REQUIRE_EQ(asked.chooser.path_count(), 1U);
    CY_CHECK(saves.is(asked.chooser.path(0), "alpha.sav"));
    CY_CHECK_FALSE(asked.chooser.dialog().is_valid());
    CY_CHECK_FALSE(asked.kit.toolkit.captures_input());
    asked.chooser.close();
    CY_CHECK(asked.chooser.update() == FileDialogState::Unknown);
    CY_CHECK_EQ(asked.chooser.path_count(), 0U);
}

CY_TEST_CASE("the engine's file dialog is worked from a keyboard or a pad, and cancelled") {
    HeadlessDisplayServer display;
    CY_REQUIRE(display.initialise().has_value());
    const Saves saves("keys");
    Asked asked(display);
    CY_REQUIRE(asked.chooser.open(ask(saves.path())).has_value());
    CY_REQUIRE(asked.kit.frame());
    // ".." is selected; down to the folder, and Accept opens it.
    CY_CHECK(asked.kit.toolkit.focused() == asked.part("file-chooser-list"));
    CY_CHECK(asked.kit.toolkit.action(UiAction::NavigateDown));
    CY_CHECK(asked.kit.toolkit.action(UiAction::Accept));
    CY_CHECK(asked.frame() == FileDialogState::Open);
    CY_CHECK(saves.is(asked.chooser.directory(), "older"));
    CY_CHECK(asked.kit.toolkit.action(UiAction::Cancel));
    CY_CHECK(asked.frame() == FileDialogState::Cancelled);
    CY_CHECK_EQ(asked.chooser.path_count(), 0U);

    CY_REQUIRE(asked.chooser.open(ask(saves.path())).has_value());
    CY_REQUIRE(asked.kit.frame());
    CY_CHECK(asked.click("file-chooser-cancel") == FileDialogState::Cancelled);
}

CY_TEST_CASE("a name is typed to save under, and a folder is chosen whole") {
    HeadlessDisplayServer display;
    CY_REQUIRE(display.initialise().has_value());
    const Saves saves("save");
    Asked asked(display);
    const std::string suggested = std::string(saves.path()) + "/new.sav";
    CY_REQUIRE(asked.chooser.open(ask(suggested.c_str(), FileDialogKind::SaveFile)).has_value());
    CY_REQUIRE(asked.kit.frame());
    const WidgetId name = asked.part("file-chooser-name");
    CY_CHECK_EQ(asked.kit.toolkit.text(name), "new.sav");
    // Out of the folder shown is not a name.
    CY_REQUIRE(asked.kit.toolkit.set_text(name, "../new.sav").has_value());
    CY_CHECK(asked.click("file-chooser-accept") == FileDialogState::Open);
    CY_REQUIRE(asked.kit.toolkit.set_text(name, "other.sav").has_value());
    CY_CHECK(asked.click("file-chooser-accept") == FileDialogState::Accepted);
    CY_CHECK(asked.chooser.path(0).ends_with("other.sav"));

    CY_REQUIRE(asked.chooser.open(ask(saves.path(), FileDialogKind::OpenFolder)).has_value());
    CY_REQUIRE(asked.kit.frame());
    CY_CHECK(asked.rows() == std::vector<std::string>{"../", "older/"});
    asked.pick(1);
    CY_CHECK(asked.click("file-chooser-accept") == FileDialogState::Accepted);
    CY_CHECK(saves.is(asked.chooser.path(0), "older"));
}

CY_TEST_CASE("the desktop's file dialog is used where there is one, and the engine's if it fails") {
    DesktopWithDialogs display;
    const Saves saves("native");
    Asked asked(display);
    CY_REQUIRE(asked.chooser.open(ask(saves.path())).has_value());
    CY_CHECK(asked.chooser.native());
    CY_CHECK_FALSE(asked.chooser.dialog().is_valid());
    CY_CHECK(asked.frame() == FileDialogState::Open);
    display.answer = FileDialogState::Accepted;
    CY_CHECK(asked.frame() == FileDialogState::Accepted);
    CY_REQUIRE_EQ(asked.chooser.path_count(), 2U);
    CY_CHECK_EQ(asked.chooser.path(1), "/two.sav");
    asked.chooser.close();
    CY_CHECK_EQ(display.closed, 1U);

    // Shown, and then the desktop had nothing to show it with.
    display.answer = FileDialogState::Failed;
    CY_REQUIRE(asked.chooser.open(ask(saves.path())).has_value());
    CY_CHECK(asked.frame() == FileDialogState::Open);
    CY_CHECK_FALSE(asked.chooser.native());
    CY_CHECK(asked.kit.toolkit.is_open(asked.chooser.dialog()));
    CY_CHECK_EQ(display.closed, 2U);

    // Refused at once.
    display.refuses = true;
    CY_REQUIRE(asked.chooser.open(ask(saves.path())).has_value());
    CY_CHECK_EQ(display.shown, 3U);
    CY_CHECK_FALSE(asked.chooser.native());
}

CY_TEST_CASE("text copied in a field is on the desktop's clipboard, or in memory without one") {
    DesktopWithDialogs desktop;
    HeadlessDisplayServer headless;
    CY_REQUIRE(headless.initialise().has_value());
    SystemClipboard shared(toolkit_test::allocator(), desktop);
    CY_REQUIRE(shared.set_text("na\xC3\xAFve").has_value());
    CY_CHECK_EQ(desktop.text, "na\xC3\xAFve");
    desktop.text = "from another program";
    CY_CHECK_EQ(shared.text(), "from another program");

    SystemClipboard alone(toolkit_test::allocator(), headless);
    CY_CHECK_EQ(alone.text(), "");
    CY_REQUIRE(alone.set_text("kept").has_value());
    CY_CHECK_EQ(alone.text(), "kept");
}

CY_TEST_CASE("an input method is told where the caret is, in the window's units") {
    DesktopWithDialogs display;
    Kit kit;
    CY_REQUIRE(kit.started);
    CY_REQUIRE(place_text_input(display, 1, kit.toolkit, 2.0F, {}).has_value());
    CY_CHECK_EQ(display.area.height, 0);  // no field has the focus
    const WidgetId field = kit.make(kNoElement, WidgetKind::TextField, "name", "ab");
    CY_REQUIRE(kit.toolkit.focus(field).has_value());
    CY_REQUIRE(kit.frame());
    ui::Rect caret;
    CY_REQUIRE(kit.toolkit.text_input_rect(caret));
    CY_REQUIRE(place_text_input(display, 1, kit.toolkit, 2.0F, Vec2{10.0F, 20.0F}).has_value());
    CY_CHECK_NEAR(static_cast<f32>(display.area.x), (caret.x * 2.0F) + 10.0F, 0.5F);
    CY_CHECK_NEAR(static_cast<f32>(display.area.y), (caret.y * 2.0F) + 20.0F, 0.5F);
    CY_CHECK_NEAR(static_cast<f32>(display.area.height), caret.height * 2.0F, 0.5F);
    CY_CHECK(display.area.height > 0);
}

CY_TEST_CASE("a window moved to a screen of another scale has its interface laid out at it") {
    HeadlessDisplayServer display;
    CY_REQUIRE(display.initialise().has_value());
    WindowDescription description;
    description.size = Extent{800, 600};
    const auto window = display.create_window(description);
    CY_REQUIRE(window.has_value());
    const auto near = display.screen(0);
    const auto far = display.screen(1);
    CY_REQUIRE((near.has_value() && far.has_value()));
    CY_REQUIRE_EQ(near->dpi_scale, 1.0F);
    CY_REQUIRE_EQ(far->dpi_scale, 2.0F);
    CY_REQUIRE(display.set_window_position(*window, near->position).has_value());

    Kit kit;
    CY_REQUIRE(kit.started);
    const auto follow = [&] {
        display.pump_events();
        bool changed = false;
        for (WindowEvent event; display.poll_event(event);) {
            changed = follow_window_scale(event, *window, kit.settings) || changed;
        }
        return changed;
    };
    (void)follow();
    const WidgetId button = kit.make(kNoElement, WidgetKind::Button, "play", "Play");
    // Across the whole window, but for a margin.
    CY_REQUIRE(kit.toolkit.set_anchors(button, Vec2{0, 0}, Vec2{1, 1}, Vec2{20, 20}, Vec2{-20, -20})
                   .has_value());
    CY_REQUIRE(kit.frame());
    CY_CHECK_EQ(kit.rect(button).width, 760.0F);

    CY_REQUIRE(display.set_window_position(*window, far->position).has_value());
    CY_CHECK(follow());
    CY_CHECK_EQ(kit.settings.dpi_scale, 2.0F);
    // Told once, and of its own window alone.
    CY_CHECK_FALSE(follow());
    WindowEvent another;
    another.type = WindowEventType::DpiChanged;
    another.window = *window + 1;
    another.dpi_scale = 3.0F;
    CY_CHECK_FALSE(follow_window_scale(another, *window, kit.settings));
    CY_REQUIRE(kit.frame());
    // The same pixels are half as many units, each drawn at twice the size.
    CY_CHECK_EQ(kit.rect(button).width, 360.0F);
    CY_CHECK_EQ(resolve_scale(kit.settings, kit.viewport), 2.0F);
}
