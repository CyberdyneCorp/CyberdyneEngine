// SPDX-License-Identifier: MIT
#pragma once
// What a game played on an authored world shows beyond the world's nodes, handed to the frame that
// draws it: the editor's viewport and a packaged game alike.

#include <cy/game_backend/authored_play.h>
#include <cy/game_backend/play_picture.h>

#include <vector>

#include "authored_frame.h"
#include "war_fog.h"

namespace cy::sample::editor_window {

class PlayedPicture {
public:
    explicit PlayedPicture(Allocator& allocator) noexcept : fog_(allocator) {}

    /// Before the frame's first picture.
    [[nodiscard]] Status add_to(AuthoredFrame& frame) noexcept { return frame.add_overlay(fog_); }
    /// Before each picture. What it shows is `game`'s until its next step. One that is not the
    /// player's, but an author's who looks about, has no fog and everybody in it.
    void show(game_backend::AuthoredPlay& game, AuthoredFrame& frame, bool players) {
        game.gather_picture(picture_);
        if (!players) {
            picture_.hidden.clear();
            picture_.fog = nullptr;
        }
        flown_.clear();
        for (const game_backend::PlayPicture::Flown& each : picture_.flown) {
            flown_.push_back({each.key, each.node, each.placed});
        }
        frame.set_hidden_nodes({picture_.hidden.data(), picture_.hidden.size()});
        frame.set_flown({flown_.data(), flown_.size()});
        marks_.clear();
        for (const game_backend::PlayPicture::Mark& each : picture_.marks) {
            marks_.push_back({each.node, each.placed});
        }
        frame.place_decals({marks_.data(), marks_.size()});
        fog_.show(picture_.fog, picture_.team);
    }

private:
    WarFog fog_;
    game_backend::PlayPicture picture_;
    std::vector<FlownNode> flown_;
    std::vector<effects::PlacedDecal> marks_;
};

}  // namespace cy::sample::editor_window
