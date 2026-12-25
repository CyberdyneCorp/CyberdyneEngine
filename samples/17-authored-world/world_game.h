// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_GAME_H
#define CY_SAMPLE_AUTHORED_WORLD_GAME_H
// The world under the desktop play host: its game, seen through the camera a behaviour drives, or
// through one that flies when none does.

#include <cy/servers/input/server.h>

#include "play_host.h"
#include "world_play.h"
#include "world_view.h"

namespace sample::authored {

class WorldGame final : public cy::play::PlayGame {
public:
    /// `view` draws `width` by `height`, or is null in a run with no picture.
    WorldGame(cy::Allocator& allocator, AuthoredWorld& world, WorldView* view, const Eye& eye,
              cy::u32 width, cy::u32 height) noexcept
        : allocator_(&allocator),
          input_(allocator),
          play_(allocator, world, input_),
          view_(view),
          eye_(eye),
          width_(width),
          height_(height) {}

    /// Declares the actions, a behaviour's and the fly-through's, and starts the world.
    [[nodiscard]] cy::Status start(const std::string& directory, const std::string& library,
                                   std::string& detail);
    [[nodiscard]] WorldPlay& play() noexcept { return play_; }

    [[nodiscard]] cy::input::InputServer& input() noexcept override { return input_; }
    [[nodiscard]] cy::Status tick(cy::Nanoseconds now) noexcept override;
    [[nodiscard]] cy::Status drain(cy::Nanoseconds now) noexcept override;
    [[nodiscard]] cy::Status frame(const cy::play::FrameClock& clock) noexcept override;
    [[nodiscard]] cy::Expected<cy::play::PresentSource, cy::Error> draw() noexcept override;

private:
    [[nodiscard]] cy::Status declare_flight() noexcept;
    [[nodiscard]] cy::Status push_flight() noexcept;
    [[nodiscard]] cy::Vec2 axis(cy::input::ActionId action) const noexcept;
    void fly() noexcept;

    cy::Allocator* allocator_;
    cy::input::InputServer input_;
    WorldPlay play_;
    WorldView* view_;
    Eye eye_;
    cy::u32 width_;
    cy::u32 height_;
    cy::f32 seconds_ = 0.0F;
    cy::input::ActionId move_ = cy::input::kInvalidAction;
    cy::input::ActionId turn_ = cy::input::kInvalidAction;
    cy::input::ActionId mouse_ = cy::input::kInvalidAction;
    cy::input::ActionId rise_ = cy::input::kInvalidAction;
    cy::input::ActionId hurry_ = cy::input::kInvalidAction;
};

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_GAME_H
