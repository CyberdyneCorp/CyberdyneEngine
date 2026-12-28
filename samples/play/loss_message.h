// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_PLAY_LOSS_MESSAGE_H
#define CY_SAMPLE_PLAY_LOSS_MESSAGE_H
// loss_message.h — what a player is told when the graphics device is lost.
//
// The engine has written its report by then (cy/backends/rhi/device_loss.h). What is left is the
// player: a window that vanishes says nothing, so a person playing gets the system's own dialogue,
// which needs no graphics device of the game's. A run nobody watches gets the same words on stderr
// and never a dialogue, which would wait for an answer that is not coming.

#include <cy/core/base/types.h>
#include <cy/core/platform/display_server.h>

#include <string>

namespace cy::play {

/// The words: what happened, what can be done, and where the report is. `report` may be empty.
[[nodiscard]] std::string loss_message(const char* report);

/// Tell the player on stderr, and with `person` in the system's dialogue over `window` where the
/// platform has one.
void tell_device_lost(DisplayServer& display, WindowId window, const char* title,
                      bool person) noexcept;

}  // namespace cy::play

#endif  // CY_SAMPLE_PLAY_LOSS_MESSAGE_H
