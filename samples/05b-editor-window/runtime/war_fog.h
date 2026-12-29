// SPDX-License-Identifier: MIT
#pragma once
// The fog of war over an authored world's picture: the grid that its play keeps
// (`cy::gameplay::fog`), drawn by the engine's `FogOfWarPass`. Whom the fog hides is not drawn at
// all, which is `AuthoredFrame::set_hidden_nodes`.

#include <cy/core/memory/array.h>
#include <cy/gameplay/fog/fog_of_war.h>
#include <cy/rendering/fog_of_war/fog_of_war_pass.h>
#include <cy/rendering/fog_of_war/visibility_field.h>

#include <memory>

#include "frame_overlay.h"

namespace cy::sample::editor_window {

class WarFog final : public FrameOverlay {
public:
    explicit WarFog(Allocator& allocator) noexcept
        : allocator_(&allocator), field_(allocator), states_(allocator) {}

    /// What the next frame shows: the ground as `team` knows it, or all of it for a null `fog`.
    /// Read in that frame.
    void show(const gameplay::fog::FogOfWar* fog, gameplay::TeamId team) noexcept;
    /// Whether the last frame drew it.
    [[nodiscard]] bool drawn() const noexcept { return drawn_; }

    [[nodiscard]] Status create(const OverlayTarget& target) noexcept override;
    [[nodiscard]] Status look(const OverlayView& view) noexcept override;
    [[nodiscard]] Status declare(const rendering::pipeline::FrameRecorder& recorder,
                                 Span<const rendering::ResourceId> skinned,
                                 rendering::assembly::FrameSinks& sinks) noexcept override;

private:
    /// The pass and the field for a grid of the size of `fog_`'s.
    [[nodiscard]] Status fit() noexcept;

    Allocator* allocator_;
    OverlayTarget target_;
    bool supported_ = false;
    const gameplay::fog::FogOfWar* fog_ = nullptr;
    gameplay::TeamId team_ = gameplay::kNoTeam;
    /// Whose the field is now: another's is not faded into.
    const gameplay::fog::FogOfWar* faded_ = nullptr;
    gameplay::TeamId faded_team_ = gameplay::kNoTeam;
    f32 seconds_ = 0.0F;
    bool drawn_ = false;
    rendering::fog_of_war::VisibilityField field_;
    Array<u8> states_;
    std::unique_ptr<rendering::fog_of_war::FogOfWarPass> pass_;
};

}  // namespace cy::sample::editor_window
