// SPDX-License-Identifier: MIT
#pragma once
// A keyboard and a mouse held in another process: the editor's Game view, playing a hosted world.
//
// A packaged game's window submits device events to the input server itself. Here the window is the
// editor's, so its events arrive as bytes and are submitted as the same events of the same devices.
// The mapping onto actions is `gameplay_input.h`'s, which neither end knows about.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/servers/input/server.h>

#include <string>
#include <string_view>
#include <vector>

namespace cy::game_backend {

/// One batch, little-endian: focused u8, count u32, then `count` of { control text, value f32 }.
/// Text is a u32 length and its bytes: a control path such as "keyboard/w" or "mouse/moveX".
/// `cy_editor_viewport::game_input` writes it. `focused == 0` lets go of everything. The mouse's
/// position is a share of the picture, 0 to 1 from its top left: only this end knows its size.
inline constexpr u32 kRemoteInputSchema = 1;

class RemoteInput {
public:
    explicit RemoteInput(input::InputServer& server) noexcept : server_(&server) {}

    /// Submit a batch, stamped `now`. All or none of it: a refused batch presses nothing, and lets
    /// go of what earlier ones held, because what is held now is no longer known.
    [[nodiscard]] Status accept(u32 schema_version, Span<const u8> batch, Nanoseconds now) noexcept;

    /// The size of the picture a position is a share of, in the pixels the game reads it in.
    void set_picture(Vec2 size) noexcept { picture_ = size; }

    /// Let go of everything held. The next resolved tick sees it.
    void release(Nanoseconds now) noexcept;

    /// How many keys and buttons are held.
    [[nodiscard]] usize held() const noexcept { return held_.size(); }
    /// What the last refused batch was refused for, naming the schema or the control.
    [[nodiscard]] const std::string& problem() const noexcept { return problem_; }

private:
    struct Event {
        input::Control control;
        f32 value = 0.0F;
    };

    [[nodiscard]] Status decode(u32 schema_version, Span<const u8> batch, bool& focused,
                                std::vector<Event>& out) noexcept;
    [[nodiscard]] Status refuse(std::string why) noexcept;
    [[nodiscard]] Status connect(Nanoseconds now) noexcept;
    void submit(const Event& event, Nanoseconds now) noexcept;
    [[nodiscard]] f32 scale_of(input::Control control) const noexcept;

    input::InputServer* server_;
    input::DeviceId keyboard_;
    input::DeviceId mouse_;
    bool connected_ = false;
    Vec2 picture_{1280.0F, 720.0F};
    std::vector<input::Control> held_;
    std::string problem_;
};

}  // namespace cy::game_backend
