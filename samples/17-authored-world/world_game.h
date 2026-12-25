// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_GAME_H
#define CY_SAMPLE_AUTHORED_WORLD_GAME_H
// The world under the desktop play host: a camera that flies through it.

#include <cy/servers/input/server.h>

#include "play_host.h"
#include "world_view.h"

namespace sample::authored {

class WorldGame final : public cy::play::PlayGame {
public:
    /// `view` draws `width` by `height`, or is null in a run with no picture.
    WorldGame(cy::Allocator& allocator, WorldView* view, const Eye& eye, cy::u32 width,
              cy::u32 height) noexcept
        : input_(allocator), view_(view), eye_(eye), width_(width), height_(height) {}

    /// Declares the actions: move, look, rise and hurry.
    [[nodiscard]] cy::Status start(cy::Allocator& allocator) noexcept;

    [[nodiscard]] cy::input::InputServer& input() noexcept override { return input_; }
    [[nodiscard]] cy::Status tick(cy::Nanoseconds now) noexcept override;
    [[nodiscard]] cy::Status drain(cy::Nanoseconds now) noexcept override;
    [[nodiscard]] cy::Status frame(const cy::play::FrameClock& clock) noexcept override;
    [[nodiscard]] cy::Expected<cy::play::PresentSource, cy::Error> draw() noexcept override;

private:
    [[nodiscard]] cy::Vec2 axis(cy::input::ActionId action) const noexcept;

    cy::input::InputServer input_;
    WorldView* view_;
    Eye eye_;
    cy::u32 width_;
    cy::u32 height_;
    cy::u64 ticks_ = 0;
    cy::f32 seconds_ = 0.0F;
    cy::input::ActionId move_ = cy::input::kInvalidAction;
    cy::input::ActionId turn_ = cy::input::kInvalidAction;
    cy::input::ActionId mouse_ = cy::input::kInvalidAction;
    cy::input::ActionId rise_ = cy::input::kInvalidAction;
    cy::input::ActionId hurry_ = cy::input::kInvalidAction;
};

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_GAME_H
