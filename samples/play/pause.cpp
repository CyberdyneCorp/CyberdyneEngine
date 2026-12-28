// SPDX-License-Identifier: MIT
// pause.cpp — see pause.h.

#include "pause.h"

namespace cy::play {

void PauseState::pause(PauseCause cause) noexcept {
    if (paused()) {
        return;
    }
    cause_ = cause;
    ++pauses_;
    focus_pauses_ += cause == PauseCause::Focus ? 1U : 0U;
}

void PauseState::toggle() noexcept {
    if (paused()) {
        resume();
    } else {
        pause(PauseCause::Player);
    }
}

void PauseState::resume() noexcept {
    cause_ = PauseCause::None;
}

void PauseState::focus_lost() noexcept {
    focused_ = false;
    pause(PauseCause::Focus);
}

void PauseState::focus_gained() noexcept {
    focused_ = true;
}

bool toggles_pause(const input::InputServer& input, const input::DeviceEvent& event,
                   bool paused) noexcept {
    const bool asks = event.control == input::key_control(input::Key::Escape) ||
                      event.control == input::gamepad_control(input::GamepadControl::Start);
    return asks && event.value >= 0.5F && (paused || !input.binds(0, event.control));
}

}  // namespace cy::play
