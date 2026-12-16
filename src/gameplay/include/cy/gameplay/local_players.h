// SPDX-License-Identifier: MIT
#pragma once
// Local players: the humans at this machine, each with their own viewport, input user and listener.
//
// `gameplay-framework` — "Participants, players, and local players": "a local player — a human at
// this machine, with an input user, a viewport, an audio listener, and local settings" and "A
// process SHALL support several local players for split screen and local co-operative play, each
// with its own viewport, input user, and listener."
//
// ================================================================================================
// WHY THE RESOURCES ARE NUMBERS HERE
// ================================================================================================
//
// This module is headless by requirement (README.md, cmake/headless.cmake): it cannot name a
// render view, an `input::InputUser` or an audio `Listener`, because none of those may be on its
// link closure. What it owns is the ASSIGNMENT — which viewport rectangle, which input user index
// and which listener slot belong to which local player — and the rules that make split screen
// correct: no two local players share any of the three, viewports do not overlap, and only a local
// human gets one. The runtime above hands those numbers to the camera, the input server and the
// mixer, which each already take an index (`input-and-actions`' users, `audio`'s listeners, the
// camera's per-view viewport).
//
// A remote participant never appears here. `GameSession::add_participant` gives it
// `kNoLocalPlayer`, and `add()` refuses a participant without a local-player index, so "remote
// participants SHALL NOT require any local resource" is a refusal rather than a convention.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/gameplay/context.h>

namespace cy::gameplay {

/// A viewport in window pixels.
struct ViewportRect {
    u32 x = 0;
    u32 y = 0;
    u32 width = 0;
    u32 height = 0;

    [[nodiscard]] constexpr bool empty() const noexcept { return width == 0 || height == 0; }
    [[nodiscard]] constexpr bool overlaps(const ViewportRect& other) const noexcept {
        return x < other.x + other.width && other.x < x + width && y < other.y + other.height &&
               other.y < y + height;
    }

    friend constexpr bool operator==(const ViewportRect&, const ViewportRect&) noexcept = default;
};

/// One local player's resources.
struct LocalPlayer {
    /// The participant's `local_player` index.
    u32 index = kNoLocalPlayer;
    ParticipantId participant;
    ViewportRect viewport;
    /// The input server's user index.
    u32 input_user = 0;
    /// The mixer's listener slot.
    u32 listener = 0;
};

/// The local players of one process.
class LocalPlayers {
public:
    /// `input-and-actions` asks for at least eight local users; the mixer renders for as many
    /// listeners as are given to it. Eight is the split-screen ceiling.
    static constexpr u32 kMaxLocalPlayers = 8;

    /// Give a local human its viewport, input user and listener. Refuses a participant the session
    /// does not know, one that is not a local human with a local-player index, one that already has
    /// resources, an empty viewport, and any resource another local player already owns —
    /// including an overlapping viewport.
    [[nodiscard]] Status add(const GameSession& session, ParticipantId participant,
                             ViewportRect viewport, u32 input_user, u32 listener) noexcept;
    /// Release a local player's resources. The participant is untouched.
    void remove(ParticipantId participant) noexcept;

    [[nodiscard]] const LocalPlayer* find(ParticipantId participant) const noexcept;
    [[nodiscard]] u32 count() const noexcept { return count_; }
    [[nodiscard]] const LocalPlayer& at(u32 index) const noexcept { return players_[index]; }

private:
    [[nodiscard]] Status check_free(const LocalPlayer& candidate) const noexcept;

    LocalPlayer players_[kMaxLocalPlayers];
    u32 count_ = 0;
};

/// Split a window into `count` viewports, side by side for two and in a grid for up to four: the
/// layout a two- or four-player split screen uses. Refuses zero, more than four, or a window too
/// small to give each a pixel.
[[nodiscard]] Status split_screen(u32 window_width, u32 window_height, u32 count,
                                  ViewportRect* out) noexcept;

}  // namespace cy::gameplay
