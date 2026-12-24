// SPDX-License-Identifier: MIT
// player_settings.cpp — see player_settings.h.

#include "player_settings.h"

#include <cy/game_backend/input_backend.h>
#include <cy/ship/launch.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <sstream>
#include <system_error>

#if defined(_WIN32)
#    include <fcntl.h>
#    include <io.h>
#else
#    include <fcntl.h>
#    include <unistd.h>
#endif

namespace cy::play {
namespace {

namespace fs = std::filesystem;

/// The input layer's profile header, which `binding` lines are the rest of.
constexpr std::string_view kProfileHeader = "cyinputprofile 1";

[[nodiscard]] std::string_view trimmed(std::string_view text) noexcept {
    const usize first = text.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) {
        return {};
    }
    const usize last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

[[nodiscard]] bool read_float(std::string_view text, f32 low, f32 high, f32& out) {
    // strtof, not from_chars: AppleClang's libc++ has no floating-point from_chars.
    const std::string copy(text);
    char* end = nullptr;
    const f32 value = std::strtof(copy.c_str(), &end);
    if (copy.empty() || end != copy.c_str() + copy.size() || !std::isfinite(value) || value < low ||
        value > high) {
        return false;
    }
    out = value;
    return true;
}

[[nodiscard]] bool read_switch(std::string_view text, bool& out) noexcept {
    if (text == "on" || text == "off") {
        out = text == "on";
        return true;
    }
    return false;
}

[[nodiscard]] bool read_count(std::string_view text, u32& out) noexcept {
    if (text.empty() || text.size() > 5 || text.front() == '0') {
        return false;
    }
    u32 value = 0;
    for (const char digit : text) {
        if (digit < '0' || digit > '9') {
            return false;
        }
        value = (value * 10U) + static_cast<u32>(digit - '0');
    }
    out = value;
    return true;
}

[[nodiscard]] bool read_size(std::string_view text, PlayerSettings& out) noexcept {
    const usize x = text.find('x');
    return x != std::string_view::npos && read_count(text.substr(0, x), out.window_width) &&
           read_count(text.substr(x + 1), out.window_height);
}

using Reader = bool (*)(std::string_view, PlayerSettings&);

struct Key {
    std::string_view name;
    Reader read;
};

/// Every key a version-1 file may hold, and how its value reads.
constexpr Key kKeys[] = {
    {"look.sensitivity",
     [](std::string_view v, PlayerSettings& s) {
         return read_float(v, kSensitivityMin, kSensitivityMax, s.look_sensitivity);
     }},
    {"look.invert_y",
     [](std::string_view v, PlayerSettings& s) { return read_switch(v, s.invert_y); }},
    {"audio.master", [](std::string_view v,
                        PlayerSettings& s) { return read_float(v, 0.0F, 1.0F, s.master_volume); }},
    {"audio.music", [](std::string_view v,
                       PlayerSettings& s) { return read_float(v, 0.0F, 1.0F, s.music_volume); }},
    {"audio.sfx",
     [](std::string_view v, PlayerSettings& s) { return read_float(v, 0.0F, 1.0F, s.sfx_volume); }},
    {"video.fullscreen",
     [](std::string_view v, PlayerSettings& s) { return read_switch(v, s.fullscreen); }},
    {"video.window", [](std::string_view v, PlayerSettings& s) { return read_size(v, s); }},
    {"binding",
     [](std::string_view v, PlayerSettings& s) {
         s.bindings.emplace_back(v);
         return !v.empty();
     }},
};

[[nodiscard]] Reader reader_of(std::string_view key) noexcept {
    for (const Key& entry : kKeys) {
        if (entry.name == key) {
            return entry.read;
        }
    }
    return nullptr;
}

[[nodiscard]] SettingsLoad refused(SettingsSource source, std::string reason) {
    SettingsLoad load;
    load.source = source;
    load.reason = std::move(reason);
    return load;
}

[[nodiscard]] std::string at_line(usize number, std::string_view what) {
    return "line " + std::to_string(number) + " " + std::string(what);
}

/// The header line `cyplaysettings <version>`: whether it reads, and the version it names.
[[nodiscard]] bool read_header(std::string_view line, u32& version) noexcept {
    if (!line.starts_with(kSettingsMagic) || line.size() <= kSettingsMagic.size() ||
        line[kSettingsMagic.size()] != ' ') {
        return false;
    }
    const std::string_view number = trimmed(line.substr(kSettingsMagic.size() + 1));
    return number == "0" || read_count(number, version);
}

/// One `key = value` line into `out`; empty, or why it does not read.
[[nodiscard]] std::string read_line(std::string_view line, usize number, PlayerSettings& out) {
    const usize equals = line.find('=');
    if (equals == std::string_view::npos) {
        return at_line(number, "is not `key = value`");
    }
    const std::string_view key = trimmed(line.substr(0, equals));
    const Reader read = reader_of(key);
    if (read == nullptr) {
        return at_line(number, "names '" + std::string(key) + "', which is not a setting");
    }
    if (!read(trimmed(line.substr(equals + 1)), out)) {
        return at_line(number, "gives '" + std::string(key) + "' a value it cannot take");
    }
    return {};
}

[[nodiscard]] std::string number_text(f32 value) {
    char text[32];
    (void)std::snprintf(text, sizeof(text), "%.6g", static_cast<double>(value));
    return text;
}

/// The bytes written to the disk before the rename, not merely to the C library's buffer.
void flush_to_disk(const fs::path& path) noexcept {
#if defined(_WIN32)
    const int handle = _wopen(path.c_str(), _O_WRONLY | _O_BINARY);
    if (handle >= 0) {
        (void)_commit(handle);
        (void)_close(handle);
    }
#else
    const int handle = ::open(path.c_str(), O_WRONLY);
    if (handle >= 0) {
        (void)::fsync(handle);
        (void)::close(handle);
    }
#endif
}

/// The directory's entry for the renamed file, made durable where the platform allows it.
void flush_directory(const fs::path& directory) noexcept {
#if defined(_WIN32)
    (void)directory;
#else
    const int handle = ::open(directory.c_str(), O_RDONLY);
    if (handle >= 0) {
        (void)::fsync(handle);
        (void)::close(handle);
    }
#endif
}

[[nodiscard]] bool used_defaults(SettingsSource source) noexcept {
    return source == SettingsSource::Unreadable || source == SettingsSource::Older ||
           source == SettingsSource::Newer;
}

/// The first line of `text`, trimmed, and `text` moved past it.
[[nodiscard]] std::string_view next_line(std::string_view& text) noexcept {
    const usize end = std::min(text.find('\n'), text.size());
    const std::string_view line = trimmed(text.substr(0, end));
    text = text.substr(std::min(end + 1, text.size()));
    return line;
}

/// A setting line's reason as a refusal; nothing when it read.
[[nodiscard]] std::optional<SettingsLoad> refused_line(std::string why) {
    if (why.empty()) {
        return std::nullopt;
    }
    return refused(SettingsSource::Unreadable, std::move(why));
}

/// The header line: nothing when it names this version, otherwise why the file is not used.
[[nodiscard]] std::optional<SettingsLoad> refused_header(std::string_view line, usize number) {
    u32 version = 0;
    if (!read_header(line, version)) {
        return refused(SettingsSource::Unreadable,
                       at_line(number, "is not `cyplaysettings <version>`"));
    }
    if (version == kSettingsVersion) {
        return std::nullopt;
    }
    const bool older = version < kSettingsVersion;
    return refused(older ? SettingsSource::Older : SettingsSource::Newer,
                   "version " + std::to_string(version) + " is " + (older ? "older" : "newer") +
                       " than this build's " + std::to_string(kSettingsVersion));
}

[[nodiscard]] std::string write_temporary(const fs::path& temporary, const std::string& text,
                                          const SaveFault* fault) {
    const usize length = fault != nullptr ? std::min(fault->stop_after, text.size()) : text.size();
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    out.write(text.data(), static_cast<std::streamsize>(length));
    out.close();
    if (!out) {
        return "cannot write " + temporary.string();
    }
    if (fault != nullptr) {
        return "the save was cut short after " + std::to_string(length) + " bytes";
    }
    flush_to_disk(temporary);
    return {};
}

}  // namespace

const char* settings_source_name(SettingsSource source) noexcept {
    switch (source) {
        case SettingsSource::File:
            return "file";
        case SettingsSource::Missing:
            return "missing";
        case SettingsSource::Unreadable:
            return "unreadable";
        case SettingsSource::Older:
            return "older";
        case SettingsSource::Newer:
            return "newer";
    }
    return "unknown";
}

fs::path player_settings_file(const char* application) {
    ship::LaunchDirectories directories;
    if (!ship::user_directories(application, directories)) {
        return {};
    }
    return directories.config / kSettingsFileName;
}

fs::path kept_pipelines_file(const char* application) {
    ship::LaunchDirectories directories;
    return ship::user_directories(application, directories) ? directories.cache / "pipelines.bin"
                                                            : fs::path{};
}

std::string format_settings(const PlayerSettings& settings) {
    std::ostringstream out;
    out << "# CyberEngine: a player's settings, written by the game when they change and read when "
           "it starts.\n# A file that does not read is set aside as <name>.unread and the defaults "
           "are used.\n"
        << kSettingsMagic << ' ' << kSettingsVersion << '\n'
        << "look.sensitivity = " << number_text(settings.look_sensitivity) << '\n'
        << "look.invert_y = " << (settings.invert_y ? "on" : "off") << '\n'
        << "audio.master = " << number_text(settings.master_volume) << '\n'
        << "audio.music = " << number_text(settings.music_volume) << '\n'
        << "audio.sfx = " << number_text(settings.sfx_volume) << '\n'
        << "video.fullscreen = " << (settings.fullscreen ? "on" : "off") << '\n';
    if (settings.window_width != 0U && settings.window_height != 0U) {
        out << "video.window = " << settings.window_width << 'x' << settings.window_height << '\n';
    }
    for (const std::string& binding : settings.bindings) {
        out << "binding = " << binding << '\n';
    }
    return out.str();
}

SettingsLoad parse_settings(std::string_view text) {
    SettingsLoad load;
    load.source = SettingsSource::File;
    bool headed = false;
    usize number = 0;
    while (!text.empty()) {
        ++number;
        const std::string_view line = next_line(text);
        if (line.empty() || line.front() == '#') {
            continue;
        }
        std::optional<SettingsLoad> refusal =
            headed ? refused_line(read_line(line, number, load.settings))
                   : refused_header(line, number);
        if (refusal) {
            return std::move(*refusal);
        }
        headed = true;
    }
    if (!headed) {
        return refused(SettingsSource::Unreadable, "the file has no `cyplaysettings` line");
    }
    return load;
}

SettingsLoad load_settings(const fs::path& path) {
    std::error_code code;
    if (!fs::exists(path, code)) {
        return refused(SettingsSource::Missing, {});
    }
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    if (!in) {
        return refused(SettingsSource::Unreadable, "cannot read " + path.string());
    }
    return parse_settings(text.str());
}

std::string save_settings(const fs::path& path, const PlayerSettings& settings,
                          SettingsSource previous, const SaveFault* fault) {
    std::error_code code;
    if (path.has_parent_path()) {
        fs::create_directories(path.parent_path(), code);
    }
    fs::path temporary = path;
    temporary += ".tmp";
    if (std::string why = write_temporary(temporary, format_settings(settings), fault);
        !why.empty()) {
        return why;
    }
    if (used_defaults(previous) && fs::exists(path, code)) {
        fs::path aside = path;
        aside += ".unread";
        fs::rename(path, aside, code);
    }
    fs::rename(temporary, path, code);
    if (code) {
        return "cannot replace " + path.string() + ": " + code.message();
    }
    flush_directory(path.has_parent_path() ? path.parent_path() : fs::path("."));
    return {};
}

std::string capture_bindings(input::InputServer& server, u32 user, PlayerSettings& out) {
    game_backend::InputAdapter adapter(server);
    const char* text = nullptr;
    u32 size = 0;
    if (adapter.profile_save(user, text, size) != CY_RESULT_OK) {
        return "the input profile could not be written";
    }
    out.bindings.clear();
    std::string_view rest(text, size);
    while (!rest.empty()) {
        const usize end = std::min(rest.find('\n'), rest.size());
        const std::string_view line = trimmed(rest.substr(0, end));
        rest = rest.substr(std::min(end + 1, rest.size()));
        if (!line.empty() && line != kProfileHeader) {
            out.bindings.emplace_back(line);
        }
    }
    return {};
}

std::string restore_bindings(input::InputServer& server, u32 user, const PlayerSettings& settings) {
    if (settings.bindings.empty()) {
        return {};
    }
    std::string text(kProfileHeader);
    text += '\n';
    for (const std::string& binding : settings.bindings) {
        text += binding;
        text += '\n';
    }
    game_backend::InputAdapter adapter(server);
    if (adapter.profile_load(user, text.data(), text.size()) != CY_RESULT_OK) {
        return "the saved bindings do not read; the game's own are used";
    }
    return {};
}

u32 note_widget(std::string_view id, f32 value, PlayerSettings& settings) noexcept {
    struct Volume {
        std::string_view id;
        f32 PlayerSettings::* field;
    };
    constexpr Volume kVolumes[] = {{kMasterWidget, &PlayerSettings::master_volume},
                                   {kMusicWidget, &PlayerSettings::music_volume},
                                   {kSfxWidget, &PlayerSettings::sfx_volume}};
    if (id == kSensitivityWidget) {
        settings.look_sensitivity = std::clamp(value, kSensitivityMin, kSensitivityMax);
        return kLookChanged;
    }
    if (id == kInvertWidget) {
        settings.invert_y = value > 0.5F;
        return kLookChanged;
    }
    if (id == kFullscreenWidget) {
        settings.fullscreen = value > 0.5F;
        return kDisplayChanged;
    }
    for (const Volume& volume : kVolumes) {
        if (id == volume.id) {
            settings.*volume.field = std::clamp(value, 0.0F, 1.0F);
            return kVolumeChanged;
        }
    }
    return kNoChange;
}

std::vector<WidgetValue> widget_values(const PlayerSettings& settings) {
    return {
        {kSensitivityWidget, settings.look_sensitivity},
        {kInvertWidget, settings.invert_y ? 1.0F : 0.0F},
        {kMasterWidget, settings.master_volume},
        {kMusicWidget, settings.music_volume},
        {kSfxWidget, settings.sfx_volume},
        {kFullscreenWidget, settings.fullscreen ? 1.0F : 0.0F},
    };
}

}  // namespace cy::play
