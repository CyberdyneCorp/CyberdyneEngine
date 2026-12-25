// SPDX-License-Identifier: MIT
#pragma once
// The actions a behaviour in an authored world reads, and what a person presses for them.
//
// A project declares its own in `game/input/actions.cyinput`, which the editor's Play mode and the
// package cook the same way (cy/import/project_input.h). A project that has no such file has these,
// in both alike. A behaviour reads an action by name: `Input.action("jump")`.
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
#include <cy/servers/input/cooked.h>
#include <cy/servers/input/server.h>

namespace cy::game_backend {

/// What a world's behaviours read: the project's own actions, or the ones above.
class GameplayInput {
public:
    explicit GameplayInput(Allocator& allocator) noexcept
        : allocator_(&allocator), tables_(allocator), installed_(allocator) {}

    /// Declares the actions, between the server's `initialize()` and its `finalize_declarations()`,
    /// so a host adds its own beside them. `cooked` is the project's tables; empty is a project
    /// that has none. Tables that cannot be read are refused, never replaced by the actions above.
    [[nodiscard]] Status declare(input::InputServer& server, Span<const u8> cooked) noexcept;

    /// Pushes the bindings for user 0, after `finalize_declarations()`: the project's first
    /// context, at its own priority. Its others are registered, for a behaviour to push by name.
    [[nodiscard]] Status push(input::InputServer& server) noexcept;

private:
    Allocator* allocator_;
    input::InputTables tables_;
    input::InstalledInput installed_;
    bool own_ = false;
};

/// A server with a world's actions and no others, ready to resolve. `cooked` as in
/// `GameplayInput::declare`.
[[nodiscard]] Status start_gameplay_input(input::InputServer& server, Allocator& allocator,
                                          Span<const u8> cooked = {}) noexcept;

}  // namespace cy::game_backend
