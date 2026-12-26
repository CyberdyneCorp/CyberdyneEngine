// SPDX-License-Identifier: MIT
#pragma once
// The third-party licences of the running program, for a game to show.
//
// A game must carry the notices of what it links, and a list somebody keeps by hand is wrong by the
// second dependency. `cy_ships(<executable>)` (cmake/shipping.cmake) works the list out from what
// the executable links and compiles it in, so it is exact for that build and its options; this is
// how the game reads it, for a credits screen. `<game> --licences` prints the same, and
// `just package` puts it in the download as licences.txt.
//
// Empty in a program `cy_ships` was not called for: the tests and the tools.

#include <cy/core/memory/array.h>

#include <string_view>

namespace cy::attribution {

struct Notice {
    std::string_view name;
    std::string_view version;
    /// An SPDX expression.
    std::string_view licence;
    std::string_view url;
    /// The licence's own text, as upstream wrote it: UTF-8, lines ended by '\n'.
    std::string_view text;
};

/// The program's notices, the engine's own first. They live as long as the program.
[[nodiscard]] Span<const Notice> notices() noexcept;

/// What the source `cy_ships` generates calls before `main`. Not for a game to call.
void install(Span<const Notice> notices) noexcept;

}  // namespace cy::attribution
