// SPDX-License-Identifier: MIT
#pragma once
// The Recast back end, for a program that bakes navigation.
//
// `thirdparty-dependencies` keeps Recast out of a shipped game: it reads the mesh a cook baked. So
// Recast is in a target of its own, cy::navigation-recast, which a tool links and hands to
// `build_tile()` with one call. A program that never makes the call has the engine's own back end
// alone, and `NavBuildBackend::Recast` is refused there by name.

namespace cy::navigation {

/// Make Recast the back end `NavBuildBackend::Automatic` picks from here on. Before any tile is
/// built; again is harmless. Does nothing in a build with `-D CY_NAVIGATION=OFF`.
void use_recast() noexcept;

}  // namespace cy::navigation
