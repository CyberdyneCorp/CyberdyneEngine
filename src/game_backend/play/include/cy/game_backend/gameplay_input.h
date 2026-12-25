// SPDX-License-Identifier: MIT
#pragma once
// The actions a behaviour in an authored world reads, and what a person presses for them.
//
// A project has no input map of its own yet, so every authored world has this one, in the editor's
// Play mode and packaged alike. A behaviour reads an action by name: `Input.action("jump")`.
//
//   move      axis   W A S D, left stick                 +x right, +y forward
//   look      axis   arrow keys, right stick             +x right, +y up; a rate, -1 to 1
//   pointer   axis   the mouse's motion in the tick      +x right, +y up; pixels
//   jump      button Space, south
//   sprint    button left Shift, left stick pressed
//   interact  button E, west
//   fire      button left mouse button, right trigger

#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/servers/input/server.h>

namespace cy::game_backend {

/// Declares the actions above. Between the server's `initialize()` and its
/// `finalize_declarations()`, so a host adds its own beside them.
[[nodiscard]] Status declare_gameplay_actions(input::InputServer& server) noexcept;

/// Binds the actions above and pushes them for user 0. After `finalize_declarations()`.
[[nodiscard]] Status push_gameplay_context(input::InputServer& server,
                                           Allocator& allocator) noexcept;

/// A server with the actions above and no others, ready to resolve.
[[nodiscard]] Status start_gameplay_input(input::InputServer& server,
                                          Allocator& allocator) noexcept;

}  // namespace cy::game_backend
