// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_GAME_H
#define CY_SAMPLE_AUTHORED_WORLD_GAME_H
// The world under the desktop play host: its game, seen through the camera a behaviour drives, or
// through one that flies when none does.

#include <cy/servers/input/server.h>

#include <functional>
#include <optional>
#include <vector>

#include "authored_ui.h"
#include "frame_log.h"
#include "play_host.h"
#include "world_play.h"
#include "world_view.h"

namespace sample::authored {

class WorldGame final : public cy::play::PlayGame {
public:
    /// `view` draws `width` by `height`, or is null in a run with no picture.
    /// `device` is where it is heard, or null. `ui` is what its interface is made of, or null.
    WorldGame(cy::Allocator& allocator, AuthoredWorld& world, WorldView* view, const Eye& eye,
              cy::u32 width, cy::u32 height, cy::audio::AudioBackend* device = nullptr,
              cy::play::PlayUi* ui = nullptr) noexcept
        : allocator_(&allocator),
          input_(allocator),
          world_(&world),
          play_(allocator, world, input_, device),
          view_(view),
          eye_(eye),
          width_(width),
          height_(height) {
        if (ui != nullptr) {
            interface_.emplace(*ui);
            ui_ = ui;
        }
    }

    /// Declares the actions, a behaviour's and the fly-through's, and starts the world.
    [[nodiscard]] cy::Status start(const std::string& directory, const std::string& library,
                                   std::string& detail);
    [[nodiscard]] WorldPlay& play() noexcept { return play_; }
    /// Called with each picture that is kept in the host's memory, and the number of its frame.
    std::function<cy::Status(cy::u64, cy::Span<const cy::u32>)> on_picture;

    [[nodiscard]] cy::input::InputServer& input() noexcept override { return input_; }
    /// For the player's volumes. The adapter is not given: the play host would send a cue that
    /// names no bus to its effects, and the editor sends it to the master.
    [[nodiscard]] cy::audio::AudioServer* audio_server() noexcept override {
        cy::game_backend::ProjectSound* sound = play_.sound().playing();
        return sound == nullptr ? nullptr : &sound->server();
    }
    [[nodiscard]] cy::Status tick(cy::Nanoseconds now) noexcept override;
    [[nodiscard]] cy::Status drain(cy::Nanoseconds now) noexcept override;
    [[nodiscard]] cy::Status frame(const cy::play::FrameClock& clock) noexcept override;
    [[nodiscard]] cy::Expected<cy::play::PresentSource, cy::Error> draw() noexcept override;
    [[nodiscard]] bool finished() noexcept override { return play_.finished(); }
    [[nodiscard]] bool starts_over() noexcept override { return play_.starts_over(); }
    /// What the device spent on the picture, pass by pass, and on whom. It is timed from the first
    /// frame that is asked about.
    [[nodiscard]] cy::Span<const cy::play::FrameScope> frame_scopes() noexcept override;

private:
    [[nodiscard]] cy::Status declare_flight() noexcept;
    [[nodiscard]] cy::Status push_flight() noexcept;
    [[nodiscard]] cy::Vec2 axis(cy::input::ActionId action) const noexcept;
    void fly() noexcept;
    /// Where the picture is in a window of `window`, which it is as large in as its shape allows.
    void place_picture(cy::Vec2 window) noexcept;

    cy::Allocator* allocator_;
    cy::input::InputServer input_;
    const AuthoredWorld* world_;
    /// Outlives the behaviours, whose widgets are on it.
    std::optional<cy::play::AuthoredUi> interface_;
    cy::play::PlayUi* ui_ = nullptr;
    WorldPlay play_;
    WorldView* view_;
    Eye eye_;
    cy::u32 width_;
    cy::u32 height_;
    cy::f32 seconds_ = 0.0F;
    cy::u64 pictures_ = 0;
    std::vector<cy::play::FrameScope> scopes_;
    cy::input::ActionId move_ = cy::input::kInvalidAction;
    cy::input::ActionId turn_ = cy::input::kInvalidAction;
    cy::input::ActionId mouse_ = cy::input::kInvalidAction;
    cy::input::ActionId rise_ = cy::input::kInvalidAction;
    cy::input::ActionId hurry_ = cy::input::kInvalidAction;
};

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_GAME_H
