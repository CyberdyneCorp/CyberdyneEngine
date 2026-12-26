// SPDX-License-Identifier: MIT
#pragma once

#include <cy/core/math/matrix.h>
#include <cy/core/memory/array.h>

#include <string>

namespace cy::sample::editor_window {

/// A node something animates, for `AuthoredFrame` to draw posed.
struct AnimatedNode {
    u64 identity = 0;
    /// The cooked mesh the pose is for, as a `MeshRenderer` names it. The node and those below it
    /// that draw this mesh draw it posed.
    std::string mesh;
    /// One matrix for each joint: its placement times its inverse bind.
    Span<const Mat4> matrices;
};

}  // namespace cy::sample::editor_window
