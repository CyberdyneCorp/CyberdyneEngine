// SPDX-License-Identifier: MIT
#pragma once
// What a packaged world needs of the project for its colours: the look its `ColourGrading` names,
// and the table that names.

#include <cy/core/base/expected.h>

#include <string>
#include <vector>

namespace sample::authored {

/// The files of `look`, below the project, or nothing for none. Each is read as the game will read
/// it: a look that cannot be is refused, because the game would draw without it.
[[nodiscard]] cy::Status files_of_look(const std::string& project, const std::string& look,
                                       std::vector<std::string>& out);

}  // namespace sample::authored
