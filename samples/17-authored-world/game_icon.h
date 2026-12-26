// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_GAME_ICON_H
#define CY_SAMPLE_AUTHORED_GAME_ICON_H
// The icon a project declares, as its game's window takes it. The packager reads it with this too
// (`cy_world_cook --icon`), so an icon that ships is one the game can show.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/platform/display_server.h>

#include <string>
#include <vector>

namespace sample::authored {

/// The icon's name among a packaged game's content. tools/ship/package.py writes it there.
inline constexpr const char* kIconName = "icon.png";

struct GameIcon {
    /// Tightly packed RGBA, `size` squared.
    std::vector<cy::u8> pixels;
    cy::i32 size = 0;

    [[nodiscard]] cy::IconImage image() const noexcept { return {pixels.data(), size, size}; }
};

[[nodiscard]] cy::Status load_game_icon(const std::string& path, GameIcon& out);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_GAME_ICON_H
