// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_PLAY_AUTHORED_UI_H
#define CY_SAMPLE_PLAY_AUTHORED_UI_H
// authored_ui.h — `PlayUi` as the interface an authored world's game draws with
// (`AuthoredPlay::set_interface`).

#include <cy/game_backend/play_interface.h>

#include "play_ui.h"

namespace cy::play {

class AuthoredUi : public game_backend::PlayInterface {
public:
    /// `ui` is started, and outlives the game.
    explicit AuthoredUi(PlayUi& ui) noexcept : ui_(&ui) {}

    void bind(abi::Host& host) noexcept override { ui_->bind(host); }
    void clear() noexcept override { ui_->clear(); }
    [[nodiscard]] Status frame(
        f32 seconds, Vec2 window, const CyInputPointer& pointer,
        const std::function<void(const CyUiEvent&)>& deliver) noexcept override {
        return route(*ui_, seconds, window, pointer, deliver);
    }
    void show_bars(Span<const game_backend::WorldBar> bars) noexcept override {
        ui_->show_bars(bars);
    }
    [[nodiscard]] bool pointer_over() const noexcept override { return ui_->pointer_over(); }

    [[nodiscard]] static Status route(
        PlayUi& ui, f32 seconds, Vec2 window, const CyInputPointer& pointer,
        const std::function<void(const CyUiEvent&)>& deliver) noexcept {
        UiPointer routed;
        routed.position = Vec2{pointer.position[0], pointer.position[1]};
        routed.pressed = pointer.buttons_pressed;
        routed.released = pointer.buttons_released;
        return ui.frame(seconds, window, routed, deliver);
    }

private:
    PlayUi* ui_;
};

}  // namespace cy::play

#endif  // CY_SAMPLE_PLAY_AUTHORED_UI_H
