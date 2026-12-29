// SPDX-License-Identifier: MIT
#pragma once
// A battle as a picture shows it: what flies, and the bars over those who are hurt or marked.

#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/ecs/world.h>
#include <cy/game_backend/camera_backend.h>
#include <cy/game_backend/combat_backend.h>
#include <cy/game_backend/play_interface.h>
#include <cy/game_backend/play_picture.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/serialization/worldfile.h>

#include <vector>

#include "play_fog.h"
#include "play_marks.h"

namespace cy::game_backend {

/// Every shot that has a look and is not under the fog, where its look's model is drawn.
void gather_shots(const CombatAdapter& combat, gameplay::PlaySession& session,
                  const scene::serialization::World& authored, const PlayFog& fog,
                  std::vector<PlayPicture::Flown>& out);

/// The bars over those of a side with a colour who are hurt, or marked, and seen.
class BattleBars {
public:
    explicit BattleBars(Allocator& allocator) noexcept
        : marked_(allocator), points_(allocator), screen_(allocator) {}

    /// Measured in the pixels of `camera`'s window. None without a camera.
    [[nodiscard]] Status gather(const CombatAdapter& combat, CameraAdapter& camera,
                                const PlayMarks& marks, ecs::World& world,
                                const PlayFog& fog) noexcept;
    [[nodiscard]] Span<const WorldBar> bars() const noexcept {
        return {bars_.data(), bars_.size()};
    }

private:
    rendering::selection::HighlightSet marked_;
    /// Three points of each: the middle of its bar, and that moved by half its width and up.
    Array<f32> points_;
    Array<CyScreenPoint> screen_;
    std::vector<WorldBar> bars_;
};

}  // namespace cy::game_backend
