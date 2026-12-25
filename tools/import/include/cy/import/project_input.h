// SPDX-License-Identifier: MIT
#ifndef CY_IMPORT_PROJECT_INPUT_H
#define CY_IMPORT_PROJECT_INPUT_H
// A project's own input actions, cooked. The editor's Play mode and the packager both call this, so
// what one accepts, the other does, and the game reads the same tables from each.
//
// The file is an ordinary `.cyinput` (input_map.h) at a fixed place, so there is nothing to
// configure and no second format. Its identity manifest is beside it.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>

#include <string>

namespace cy::import {

/// Where a project declares its actions, below its root. `cy-editor-services/src/input_map.rs`
/// writes it.
inline constexpr const char* kProjectInput = "game/input/actions.cyinput";

/// The tables of the project at `project`, as `input::decode_input_tables` reads them. `out` is
/// empty for a project that has no such file. Anything else that keeps it from being read is
/// refused, and `detail` names the file and its line.
[[nodiscard]] Status cook_project_input(const std::string& project, Array<u8>& out,
                                        std::string& detail);

}  // namespace cy::import

#endif  // CY_IMPORT_PROJECT_INPUT_H
