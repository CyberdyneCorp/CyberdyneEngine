// SPDX-License-Identifier: MIT
#pragma once
// Where a scene effect's compiled system comes from.
//
// The editor compiles the `.cyvfxdoc` an effect names, and so does the cook of a packaged world,
// which stores the result (scene_effect_compile.cpp). A shipped game holds no effect compiler: it
// reads what the cook stored (scene_effect_stored.cpp).

#include <cy/core/base/expected.h>
#include <cy/vfx/compile.h>

#include <string>
#include <string_view>

namespace cy::sample::editor_window {

/// The system `asset` names in `project`.
using EffectSource = Expected<vfx::CompiledSystem, Error> (*)(std::string_view asset,
                                                              const std::string& project,
                                                              Allocator& allocator) noexcept;

[[nodiscard]] Expected<vfx::CompiledSystem, Error> compile_effect_system(
    std::string_view asset, const std::string& project, Allocator& allocator) noexcept;
[[nodiscard]] Expected<vfx::CompiledSystem, Error> stored_effect_system(
    std::string_view asset, const std::string& project, Allocator& allocator) noexcept;

/// Refuses a path that leaves the project.
[[nodiscard]] Status check_effect_path(std::string_view asset) noexcept;

/// Where a packaged game's project keeps the compiled system of `asset`.
[[nodiscard]] inline std::string stored_effect_path(std::string_view asset) {
    return ".cy/cooked/effects/" + std::string(asset) + ".cyeffect";
}

}  // namespace cy::sample::editor_window
