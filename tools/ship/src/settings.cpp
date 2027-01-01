// SPDX-License-Identifier: MIT
// A packaged game's settings file. See settings.h.

#include <cy/core/assets/file.h>
#include <cy/ship/settings.h>

#include <chrono>
#include <fstream>
#include <ranges>
#include <sstream>
#include <system_error>
#include <thread>

namespace cy::ship {

namespace fs = std::filesystem;

namespace {

constexpr const char* kAuto = "auto";

[[nodiscard]] std::string trimmed(const std::string& text) {
    const usize first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) {
        return {};
    }
    const usize last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

[[nodiscard]] bool write_defaults(const fs::path& file, const Setting* table, usize count,
                                  std::string& error) {
    std::error_code code;
    fs::create_directories(file.parent_path(), code);
    std::ostringstream out;
    out << "# Settings. One `key = value` per line; a flag on the command line wins over this "
           "file.\n# Delete the file to restore the defaults.\n";
    for (usize index = 0; index < count; ++index) {
        out << "\n# " << table[index].help << "\n"
            << table[index].key << " = " << table[index].fallback << "\n";
    }
    const std::string text = out.str();
    const Status written = assets::fs::write_atomic_no_replace(
        file.string().c_str(), text.data(), text.size(), assets::fs::Durability::Unflushed);
    // Another copy of the game, started at the same moment, may have written it first.
    if (!written && written.error().code != ErrorCode::AlreadyExists) {
        error = "cannot write " + file.string();
        return false;
    }
    return true;
}

/// One line read into `out`: a comment or a blank is nothing; anything else is `key = value`.
void read_line(const std::string& raw, usize number, Settings& out) {
    const std::string line = trimmed(raw);
    if (line.empty() || line.front() == '#') {
        return;
    }
    const usize equals = line.find('=');
    if (equals == std::string::npos) {
        out.warnings.push_back("line " + std::to_string(number) + " is not `key = value`");
        return;
    }
    out.values.emplace_back(trimmed(line.substr(0, equals)), trimmed(line.substr(equals + 1)));
}

[[nodiscard]] const Setting* lookup(const Setting* table, usize count, const std::string& key) {
    for (usize index = 0; index < count; ++index) {
        if (key == table[index].key) {
            return &table[index];
        }
    }
    return nullptr;
}

/// The flag a switch's value adds, or a warning when the value is neither `on` nor `off`.
void switch_arguments(const Setting& setting, const std::string& value, Settings& settings,
                      std::vector<std::string>& out) {
    const bool on = value == "on" || value == "true" || value == "yes";
    const bool off = value == "off" || value == "false" || value == "no";
    if (!on && !off) {
        settings.warnings.push_back(std::string(setting.key) + " = " + value +
                                    " is neither on nor off, so it is ignored");
        return;
    }
    const char* flag = on ? setting.on_flag : setting.off_flag;
    if (flag != nullptr) {
        out.emplace_back(flag);
    }
}

/// The flag and the number of a percentage that is one, or nothing for `auto`.
void percent_arguments(const Setting& setting, const std::string& value, Settings& settings,
                       std::vector<std::string>& out) {
    if (value == kAuto) {
        return;
    }
    out.emplace_back(setting.on_flag);
    if (std::stoul(value) >= setting.least) {
        out.push_back(value);
        return;
    }
    const std::string least = std::to_string(setting.least);
    settings.warnings.push_back(std::string(setting.key) + " = " + value + " is less than " +
                                least + ", so it is " + least);
    out.push_back(least);
}

[[nodiscard]] bool digits(const std::string& text, usize from, usize until) noexcept {
    if (from >= until || until - from > 5) {
        return false;
    }
    for (usize index = from; index < until; ++index) {
        if (text[index] < '0' || text[index] > '9') {
            return false;
        }
    }
    return text[from] != '0';
}

}  // namespace

bool valid_setting(SettingKind kind, const std::string& value) noexcept {
    switch (kind) {
        case SettingKind::Switch:
            return value == "on" || value == "off";
        case SettingKind::Count:
            return digits(value, 0, value.size());
        case SettingKind::Size: {
            const usize x = value.find('x');
            return x != std::string::npos && digits(value, 0, x) &&
                   digits(value, x + 1, value.size());
        }
        case SettingKind::Percent:
            return value == kAuto || value == "0" || value == "100" ||
                   (value.size() < 3 && digits(value, 0, value.size()));
    }
    return false;
}

const std::string* Settings::find(const std::string& key) const noexcept {
    // The last line naming a key wins, as it does in every configuration file a person edits.
    for (const auto& [name, value] : std::ranges::reverse_view(values)) {
        if (name == key) {
            return &value;
        }
    }
    return nullptr;
}

bool load_settings(const fs::path& file, const Setting* table, usize count, Settings& out,
                   std::string& error) {
    out = Settings{};
    std::error_code code;
    if (!fs::exists(file, code)) {
        if (!write_defaults(file, table, count, error)) {
            return false;
        }
        out.created = true;
    }
    std::ifstream in(file, std::ios::binary);
    // Windows refuses to open a file for the instant another copy of the game is naming it.
    for (int left = 100; !in && left > 0; --left) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        in.open(file, std::ios::binary);
    }
    if (!in) {
        error = "cannot read " + file.string();
        return false;
    }
    std::string line;
    for (usize number = 1; std::getline(in, line); ++number) {
        read_line(line, number, out);
    }
    for (const auto& [key, value] : out.values) {
        if (lookup(table, count, key) == nullptr) {
            out.warnings.push_back("'" + key + "' is not a setting this game has");
        }
    }
    return true;
}

bool store_setting(const fs::path& file, const std::string& key, const std::string& value,
                   std::string& error) {
    std::vector<std::string> lines;
    {
        std::ifstream in(file, std::ios::binary);
        for (std::string line; std::getline(in, line);) {
            lines.push_back(line);
        }
    }
    usize found = lines.size();
    for (usize index = 0; index < lines.size(); ++index) {
        const std::string line = trimmed(lines[index]);
        const usize equals = line.find('=');
        if (!line.empty() && line.front() != '#' && equals != std::string::npos &&
            trimmed(line.substr(0, equals)) == key) {
            found = index;
        }
    }
    const std::string entry = key + " = " + value;
    if (found == lines.size()) {
        lines.push_back(entry);
    } else {
        lines[found] = entry;
    }
    std::string text;
    for (const std::string& line : lines) {
        text += line + '\n';
    }
    if (const Status written =
            assets::fs::write_atomic(file.string().c_str(), text.data(), text.size());
        !written) {
        error = "cannot replace " + file.string() + ": " + written.error().message;
        return false;
    }
    return true;
}

void settings_arguments(const Setting* table, usize count, Settings& settings,
                        std::vector<std::string>& out) {
    for (usize index = 0; index < count; ++index) {
        const Setting& setting = table[index];
        const std::string* found = settings.find(setting.key);
        const std::string value = found != nullptr ? *found : std::string(setting.fallback);
        if (setting.kind == SettingKind::Switch) {
            switch_arguments(setting, value, settings, out);
        } else if (!valid_setting(setting.kind, value)) {
            settings.warnings.push_back(std::string(setting.key) + " = " + value +
                                        " is not a value it can take, so it is ignored");
        } else if (setting.kind == SettingKind::Percent) {
            percent_arguments(setting, value, settings, out);
        } else {
            out.emplace_back(setting.on_flag);
            out.push_back(value);
        }
    }
}

}  // namespace cy::ship
