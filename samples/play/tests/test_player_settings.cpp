// SPDX-License-Identifier: MIT
// `integration.play_settings` — a player's settings file: its round trip, the files it refuses and
// why, a save cut short, and the rebindings it carries from one run to the next. See
// player_settings.h.

#include <cy/core/memory/system_allocator.h>
#include <cy/servers/input/server.h>
#include <cy/test/fixtures.h>
#include <cy/test/test.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

#include "player_settings.h"

using namespace cy::input;
using cy::play::PlayerSettings;
using cy::play::SettingsLoad;
using cy::play::SettingsSource;

namespace fs = std::filesystem;

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::World);
}

[[nodiscard]] std::string read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

void write_file(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

[[nodiscard]] PlayerSettings chosen() {
    PlayerSettings settings;
    settings.look_sensitivity = 1.75F;
    settings.invert_y = true;
    settings.master_volume = 0.5F;
    settings.music_volume = 0.25F;
    settings.sfx_volume = 0.75F;
    settings.fullscreen = true;
    settings.window_width = 1600;
    settings.window_height = 900;
    settings.bindings = {"1 keyboard 0 keyboard/f player.jump"};
    return settings;
}

/// `player.jump` on Space, the game's own binding, for input user 0 — a game started afresh.
struct Game {
    InputServer server{allocator()};
    DeviceId keyboard;
    ActionId jump = kInvalidAction;

    [[nodiscard]] bool start() noexcept {
        InputServerConfig config;
        config.event_capacity = 64;
        if (!server.configure(config) || !server.initialize()) {
            return false;
        }
        ActionDeclaration declaration;
        declaration.name = cy::Name::intern("player.jump");
        declaration.stable_id = ActionStableId{1};
        auto declared = server.actions().declare(declaration);
        if (!declared || !server.finalize_declarations()) {
            return false;
        }
        jump = *declared;
        DeviceDescription description;
        description.kind = DeviceKind::Keyboard;
        description.hardware_id = cy::Name::intern("kb");
        auto connected = server.devices().connect(description, 0);
        if (!connected || !server.assign(*connected, 0, 0)) {
            return false;
        }
        keyboard = *connected;
        Binding binding;
        binding.action = jump;
        binding.kind = BindingKind::Simple;
        binding.schemes = scheme_mask(SchemeKind::KeyboardMouse);
        binding.component_count = 1;
        binding.components[0].control = key_control(Key::Space);
        binding.trigger.kind = TriggerKind::Down;
        MappingContext context(allocator());
        context.set_name(cy::Name::intern("play"));
        if (!context.add(binding)) {
            return false;
        }
        auto handle = server.register_context(std::move(context));
        return handle && server.user(0).push_context(*handle, 0).has_value();
    }

    /// The player rebinding the jump in the game's menu.
    [[nodiscard]] bool rebind_jump(Key key) noexcept {
        BindingOverride change;
        change.action = ActionStableId{1};
        change.scheme = SchemeKind::KeyboardMouse;
        change.control = key_control(key);
        return server.user(0).profile().set(change).has_value();
    }

    [[nodiscard]] bool jumps_on(Key key, cy::u64 tick) noexcept {
        DeviceEvent down;
        down.device = keyboard;
        down.control = key_control(key);
        down.value = 1.0F;
        down.timestamp = static_cast<cy::Nanoseconds>(tick) * 1000;
        server.submit(down);
        server.resolve_tick(tick, static_cast<cy::Nanoseconds>(tick) * 1000, 1.0F / 60.0F);
        const bool jumped = server.user(0).action_state(jump).pressed();
        DeviceEvent up = down;
        up.value = 0.0F;
        server.submit(up);
        server.resolve_tick(tick + 1, static_cast<cy::Nanoseconds>(tick + 1) * 1000, 1.0F / 60.0F);
        return jumped;
    }
};

}  // namespace

CY_TEST_CASE("player settings: what a player chose is written and read back the same") {
    const PlayerSettings settings = chosen();
    const SettingsLoad load = cy::play::parse_settings(cy::play::format_settings(settings));
    CY_CHECK(load.source == SettingsSource::File);
    CY_CHECK(load.reason.empty());
    CY_CHECK(load.settings == settings);
    // The defaults too, whose window is the game's own and is not written.
    const PlayerSettings defaults;
    const std::string text = cy::play::format_settings(defaults);
    CY_CHECK(text.find("video.window") == std::string::npos);
    CY_CHECK(cy::play::parse_settings(text).settings == defaults);
}

CY_TEST_CASE("player settings: a missing file is the defaults with nothing to say") {
    const cy::test::TempDir scratch("player_settings_missing");
    CY_REQUIRE(scratch.valid());
    const SettingsLoad load = cy::play::load_settings(scratch.file("play.cfg"));
    CY_CHECK(load.source == SettingsSource::Missing);
    CY_CHECK(load.reason.empty());
    CY_CHECK(load.settings == PlayerSettings{});
}

CY_TEST_CASE("player settings: a corrupt file is the defaults, and the reason names the line") {
    struct Case {
        const char* text;
        const char* names;
    };
    const Case cases[] = {
        {"\x7f\x45\x4c\x46 binary garbage", "line 1"},
        {"", "no `cyplaysettings` line"},
        {"cyplaysettings 1\naudio.master = 0.5\nthis is not a setting\n", "line 3"},
        {"cyplaysettings 1\naudio.master = 7\n", "line 2"},
        {"cyplaysettings 1\naudio.music = nan\n", "line 2"},
        {"cyplaysettings 1\nlook.sensitivity = 0.01\n", "line 2"},
        {"cyplaysettings 1\nlook.invert_y = maybe\n", "line 2"},
        {"cyplaysettings 1\nvideo.window = 0x900\n", "line 2"},
        {"cyplaysettings 1\nvideo.window = 99999999x900\n", "line 2"},
        {"cyplaysettings 1\n\n# a comment\naudio.reverb = 1\n", "line 4"},
        {"cyplaysettings 1\nbinding =\n", "line 2"},
        {"cyplaysettings one\n", "line 1"},
    };
    for (const Case& entry : cases) {
        const SettingsLoad load = cy::play::parse_settings(entry.text);
        CY_CHECK(load.source == SettingsSource::Unreadable);
        CY_CHECK(load.reason.find(entry.names) != std::string::npos);
        // Nothing read before the bad line is kept: the defaults, whole.
        CY_CHECK(load.settings == PlayerSettings{});
    }
}

CY_TEST_CASE("player settings: an older or a newer file is the defaults, and says which") {
    const SettingsLoad older = cy::play::parse_settings("cyplaysettings 0\naudio.master = 0.5\n");
    CY_CHECK(older.source == SettingsSource::Older);
    CY_CHECK(older.reason.find("older") != std::string::npos);
    CY_CHECK(older.settings == PlayerSettings{});
    const SettingsLoad newer =
        cy::play::parse_settings("cyplaysettings 2\naudio.spatial_mode = hrtf\n");
    CY_CHECK(newer.source == SettingsSource::Newer);
    CY_CHECK(newer.reason.find("newer") != std::string::npos);
    CY_CHECK(newer.settings == PlayerSettings{});
}

CY_TEST_CASE("player settings: a save cut short leaves the old file whole") {
    const cy::test::TempDir scratch("player_settings_cut");
    CY_REQUIRE(scratch.valid());
    const fs::path file = scratch.file("config/play.cfg");
    PlayerSettings before;
    before.master_volume = 0.5F;
    CY_REQUIRE(cy::play::save_settings(file, before).empty());
    const std::string written = read_file(file);

    // A crash before the first byte of the new file, part-way through it and one byte short: the
    // old one is untouched each time, and loads as it was.
    const std::string next = cy::play::format_settings(chosen());
    for (const cy::usize cut : {cy::usize{0}, next.size() / 2U, next.size() - 1U}) {
        const cy::play::SaveFault fault{cut};
        CY_CHECK_FALSE(
            cy::play::save_settings(file, chosen(), SettingsSource::File, &fault).empty());
        CY_CHECK_EQ(read_file(file), written);
    }
    CY_CHECK(cy::play::load_settings(file).settings == before);
    // The next save that completes replaces it, and leaves no temporary behind.
    CY_REQUIRE(cy::play::save_settings(file, chosen()).empty());
    CY_CHECK(cy::play::load_settings(file).settings == chosen());
    CY_CHECK_FALSE(fs::exists(scratch.file("config/play.cfg.tmp")));
}

CY_TEST_CASE("player settings: a file that did not read is kept aside, not overwritten") {
    const cy::test::TempDir scratch("player_settings_aside");
    CY_REQUIRE(scratch.valid());
    const fs::path file = scratch.file("play.cfg");
    const std::string edited = "cyplaysettings 1\naudio.master = loud\n";
    write_file(file, edited);
    const SettingsLoad load = cy::play::load_settings(file);
    CY_REQUIRE(load.source == SettingsSource::Unreadable);
    CY_REQUIRE(cy::play::save_settings(file, load.settings, load.source).empty());
    CY_CHECK_EQ(read_file(scratch.file("play.cfg.unread")), edited);
    CY_CHECK(cy::play::load_settings(file).source == SettingsSource::File);
    // A file that read is replaced in place: nothing more is set aside.
    write_file(scratch.file("play.cfg.unread"), "kept");
    CY_REQUIRE(cy::play::save_settings(file, chosen(), SettingsSource::File).empty());
    CY_CHECK_EQ(read_file(scratch.file("play.cfg.unread")), std::string("kept"));
}

CY_TEST_CASE("player settings: the menu's widgets read into the settings and restore from them") {
    PlayerSettings settings;
    CY_CHECK_EQ(cy::play::note_widget(cy::play::kSensitivityWidget, 9.0F, settings),
                cy::play::kLookChanged);
    CY_CHECK_EQ(settings.look_sensitivity, cy::play::kSensitivityMax);
    CY_CHECK_EQ(cy::play::note_widget(cy::play::kInvertWidget, 1.0F, settings),
                cy::play::kLookChanged);
    CY_CHECK(settings.invert_y);
    CY_CHECK_EQ(cy::play::note_widget(cy::play::kMusicWidget, 0.25F, settings),
                cy::play::kVolumeChanged);
    CY_CHECK_EQ(settings.music_volume, 0.25F);
    CY_CHECK_EQ(cy::play::note_widget(cy::play::kFullscreenWidget, 1.0F, settings),
                cy::play::kDisplayChanged);
    CY_CHECK(settings.fullscreen);
    CY_CHECK_EQ(cy::play::note_widget("play-resume", 1.0F, settings), cy::play::kNoChange);

    // Every widget restores to the value it would note back.
    PlayerSettings restored;
    for (const cy::play::WidgetValue& value : cy::play::widget_values(settings)) {
        (void)cy::play::note_widget(value.id, value.value, restored);
    }
    CY_CHECK(restored == settings);
}

CY_TEST_CASE("player settings: a rebinding made in one run is the binding of the next") {
    const cy::test::TempDir scratch("player_settings_bindings");
    CY_REQUIRE(scratch.valid());
    const fs::path file = scratch.file("play.cfg");
    {
        Game first;
        CY_REQUIRE(first.start());
        CY_REQUIRE(first.rebind_jump(Key::F));
        PlayerSettings settings;
        CY_REQUIRE(cy::play::capture_bindings(first.server, 0, settings).empty());
        CY_CHECK_EQ(settings.bindings.size(), 1U);
        CY_REQUIRE(cy::play::save_settings(file, settings).empty());
    }
    Game second;
    CY_REQUIRE(second.start());
    CY_CHECK(second.jumps_on(Key::Space, 1));
    const SettingsLoad load = cy::play::load_settings(file);
    CY_REQUIRE(load.source == SettingsSource::File);
    CY_REQUIRE(cy::play::restore_bindings(second.server, 0, load.settings).empty());
    CY_CHECK(second.jumps_on(Key::F, 3));
    CY_CHECK_FALSE(second.jumps_on(Key::Space, 5));
}

CY_TEST_CASE("player settings: a binding the game no longer has is dropped, a broken one refused") {
    Game game;
    CY_REQUIRE(game.start());
    PlayerSettings settings;
    settings.bindings = {"99 keyboard 0 keyboard/k Gone", "1 keyboard 0 keyboard/g player.jump"};
    CY_REQUIRE(cy::play::restore_bindings(game.server, 0, settings).empty());
    CY_CHECK(game.jumps_on(Key::G, 1));
    CY_CHECK_EQ(game.server.user(0).profile().count(), 1U);

    Game other;
    CY_REQUIRE(other.start());
    settings.bindings = {"1 keyboard 0 keyboard/g player.jump", "nonsense"};
    CY_CHECK_FALSE(cy::play::restore_bindings(other.server, 0, settings).empty());
    CY_CHECK_EQ(other.server.user(0).profile().count(), 0U);
    CY_CHECK(other.jumps_on(Key::Space, 1));
}
