// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_PLAY_PLAYER_SETTINGS_H
#define CY_SAMPLE_PLAY_PLAYER_SETTINGS_H
// player_settings.h — what a player chose, kept between runs: the look's sensitivity and inverted
// Y, the master, music and effects volumes, full screen and the window's size, and their
// rebindings. One file a game, in the user's configuration directory (`player_settings_file`),
// shared by every game the play hosts run (samples/play, samples/13-rts-api's `--play`).
//
//     # CyberEngine: a player's settings, written by the game. ...
//     cyplaysettings 1
//     look.sensitivity = 1.5
//     look.invert_y = off
//     audio.master = 0.8
//     audio.music = 1
//     audio.sfx = 1
//     video.fullscreen = off
//     video.window = 1600x900
//     binding = 3735928559 keyboard 0 keyboard/f player.jump
//
// A `binding` line is one line of the input layer's own profile text (`input_profile_save`,
// game_backend/input_backend.h): the action's stable id, the scheme, the slot, the control and the
// action's name. A game that renames an action keeps the player's choice; one that removes it
// drops it.
//
// READ TOLERANTLY, WRITTEN ATOMICALLY. A file that does not read — not a settings file, a line that
// is not `key = value`, a value out of its range, a key this version does not have — and a file of
// another version are not used: the defaults are, and `SettingsLoad::reason` says why for the log.
// Nothing in a file can stop a game from starting. A save writes `<file>.tmp`, flushes it to the
// disk, and renames it over the file, so a crash at any point leaves the old file or the new one,
// never half of either; a file that did not read is moved aside to `<file>.unread` first, so the
// player's own edit is not lost by the save that replaces it.

#include <cy/core/base/types.h>
#include <cy/servers/input/server.h>

#include <filesystem>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace cy::play {

/// The version this build writes, and the only one it reads.
inline constexpr u32 kSettingsVersion = 1;
/// The first word of a settings file.
inline constexpr std::string_view kSettingsMagic = "cyplaysettings";

/// The pause menu's sensitivity slider's range (CyberdyneKit's `PauseMenu.sensitivityRange`).
inline constexpr f32 kSensitivityMin = 0.25F;
inline constexpr f32 kSensitivityMax = 4.0F;

struct PlayerSettings {
    /// A multiplier on the game's own look rate.
    f32 look_sensitivity = 1.0F;
    bool invert_y = false;
    /// Linear gains in [0, 1]: the master bus, and the music and effects buses under it.
    f32 master_volume = 1.0F;
    f32 music_volume = 1.0F;
    f32 sfx_volume = 1.0F;
    bool fullscreen = false;
    /// The window's size when not full screen; zero is the game's own default.
    u32 window_width = 0;
    u32 window_height = 0;
    /// Input user 0's profile, one `binding` line each (see the header).
    std::vector<std::string> bindings;

    [[nodiscard]] bool operator==(const PlayerSettings&) const = default;
};

/// Where a load's settings came from.
enum class SettingsSource : u8 {
    /// The file, read whole.
    File,
    /// No file yet: the defaults, and nothing to report.
    Missing,
    /// A file that does not read; the defaults.
    Unreadable,
    /// A file of an older version; the defaults.
    Older,
    /// A file a newer build wrote; the defaults.
    Newer,
};

[[nodiscard]] const char* settings_source_name(SettingsSource source) noexcept;

struct SettingsLoad {
    PlayerSettings settings;
    SettingsSource source = SettingsSource::Missing;
    /// Why the defaults were used, naming the line; empty when the file was read or absent.
    std::string reason;
};

/// The file name a game's settings are kept under, in its configuration directory.
inline constexpr std::string_view kSettingsFileName = "play.cfg";

/// `<application's configuration directory>/play.cfg` — the directory tools/ship's launch reads a
/// packaged game's settings.cfg from (`cy::ship::user_directories`) — or empty when the platform
/// cannot say. The directory is the platform's per-user one: XDG's data home on Linux,
/// Application Support on macOS, %APPDATA% on Windows; CY_SHIP_USER_DIR moves it.
[[nodiscard]] std::filesystem::path player_settings_file(const char* application);

/// `<the application's cache directory>/pipelines.bin`, or empty with no user directory.
[[nodiscard]] std::filesystem::path kept_pipelines_file(const char* application);

/// The text of `settings`, as `save_settings` writes it.
[[nodiscard]] std::string format_settings(const PlayerSettings& settings);
/// `text` read, or the defaults and why not.
[[nodiscard]] SettingsLoad parse_settings(std::string_view text);
/// The file at `path` read.
[[nodiscard]] SettingsLoad load_settings(const std::filesystem::path& path);

/// A save that dies part-way, for the tests: only the first `stop_after` bytes of the temporary
/// file are written, and the rename never happens — the state a crash or a power cut leaves.
struct SaveFault {
    usize stop_after = std::numeric_limits<usize>::max();
};

/// Write `settings` to `path` atomically (see the header). Empty on success, otherwise why not.
/// `previous` is how the file last loaded: one that did not read is moved aside first.
[[nodiscard]] std::string save_settings(const std::filesystem::path& path,
                                        const PlayerSettings& settings,
                                        SettingsSource previous = SettingsSource::File,
                                        const SaveFault* fault = nullptr);

/// Input user `user`'s profile into `out.bindings`. Empty on success, otherwise why not.
[[nodiscard]] std::string capture_bindings(input::InputServer& server, u32 user,
                                           PlayerSettings& out);
/// `settings.bindings` put in place of input user `user`'s profile. A binding naming an action the
/// game no longer declares is dropped; one that does not read refuses all of them and changes
/// nothing. Empty on success, otherwise why not.
[[nodiscard]] std::string restore_bindings(input::InputServer& server, u32 user,
                                           const PlayerSettings& settings);

// --- The pause menu's widgets -------------------------------------------------------------------
//
// A menu names its settings widgets by these ids (CyberdyneKit's `PauseMenu`, the RTS's Esc menu);
// the host notes a `Changed` event on one and restores the saved value into it at start. Nothing
// else crosses: no component, no ABI entry.

inline constexpr std::string_view kSensitivityWidget = "play-sensitivity";
inline constexpr std::string_view kInvertWidget = "play-invert";
inline constexpr std::string_view kMasterWidget = "play-volume-master";
inline constexpr std::string_view kMusicWidget = "play-volume-music";
inline constexpr std::string_view kSfxWidget = "play-volume-sfx";
inline constexpr std::string_view kFullscreenWidget = "play-fullscreen";

/// What a noted change touched, so the host applies only that.
enum SettingChange : u32 {
    kNoChange = 0,
    kLookChanged = 1U << 0U,
    kVolumeChanged = 1U << 1U,
    kDisplayChanged = 1U << 2U,
};

/// A settings widget's new value into `settings`. Which part changed, or `kNoChange` for a widget
/// that is not one of the above.
[[nodiscard]] u32 note_widget(std::string_view id, f32 value, PlayerSettings& settings) noexcept;

struct WidgetValue {
    std::string_view id;
    f32 value = 0.0F;
};

/// Every settings widget and the value `settings` gives it, a menu's restore.
[[nodiscard]] std::vector<WidgetValue> widget_values(const PlayerSettings& settings);

}  // namespace cy::play

#endif  // CY_SAMPLE_PLAY_PLAYER_SETTINGS_H
