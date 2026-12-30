// SPDX-License-Identifier: MIT
#pragma once
// The materials an importer cooked, as the authored frame keeps them: read from the project,
// written into the frame's table with their textures, and taken up again when an import writes them
// anew.
//
// `AuthoredFrame`'s members that do it are in model_materials.cpp.

#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/import/model.h>

#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cy::sample::editor_window {

/// Where a project keeps what `reference`, an asset's id, was cooked to.
[[nodiscard]] std::string cooked_path(const std::string& project, std::string_view reference);

[[nodiscard]] Status read_cooked_standard(const std::string& project, const std::string& reference,
                                          Allocator& allocator,
                                          import::StandardMaterial& out) noexcept;

/// The cooked files something resident was read from, and which of them an import has since
/// replaced. A cooked file is written whole and put in place, so one that is there can be read.
class CookedFiles {
public:
    void note(const std::string& project, const std::string& reference);
    /// The references whose file is not the one it was, each said once.
    [[nodiscard]] std::vector<std::string> replaced();

private:
    struct Stamp {
        std::filesystem::file_time_type written;
        std::uintmax_t bytes = 0;
        friend bool operator==(const Stamp&, const Stamp&) = default;
    };
    struct File {
        std::string reference;
        std::filesystem::path path;
        std::optional<Stamp> stamp;
    };
    [[nodiscard]] static std::optional<Stamp> stamp_of(const std::filesystem::path& path) noexcept;

    std::vector<File> files_;
};

}  // namespace cy::sample::editor_window
