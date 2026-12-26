// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_RIG_BAKE_H
#define CY_SAMPLE_AUTHORED_RIG_BAKE_H

#include <cy/core/base/expected.h>

#include <string>

namespace sample::authored {

/// Bake `graph`, a `.cyanimgraph`, for the character imported from `model`, as the editor's
/// animation panel does. Both are paths below `project`. The rig is named after the graph's file.
[[nodiscard]] cy::Status bake_rig(const std::string& project, const std::string& graph,
                                  const std::string& model);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_RIG_BAKE_H
