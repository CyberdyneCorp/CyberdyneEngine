// SPDX-License-Identifier: MIT
#pragma once
// The project's baked rigs animating the world Play runs, or a packaged one: `AuthoredAnimation`
// over a `PlaySession` and this process's workers, and which of the world's nodes it poses.

#include <cy/game_backend/authored_animation.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/serialization/worldfile.h>

#include <memory>
#include <string>
#include <vector>

#include "animated_node.h"

namespace cy::sample::editor_window {

class PlayAnimation {
public:
    PlayAnimation(Allocator& allocator, const char* project) noexcept
        : project_(project != nullptr ? project : ""), animation_(allocator) {}
    ~PlayAnimation() { stop(); }

    PlayAnimation(const PlayAnimation&) = delete;
    PlayAnimation& operator=(const PlayAnimation&) = delete;
    PlayAnimation(PlayAnimation&&) = delete;
    PlayAnimation& operator=(PlayAnimation&&) = delete;

    /// `play` has entered, and is stopped after this is.
    [[nodiscard]] Status start(gameplay::PlaySession& play) noexcept;
    void stop() noexcept;
    /// One fixed tick, after the behaviours' own.
    [[nodiscard]] Status tick(f32 seconds) noexcept { return animation_.tick(seconds); }
    /// Before the behaviours' frame: the events of the ticks since the last.
    [[nodiscard]] Status begin_frame() noexcept { return animation_.begin_frame(); }

    /// What a behaviour's `Animator` reaches; null while stopped.
    [[nodiscard]] abi::game::AnimationBackend* backend() noexcept { return animation_.backend(); }
    [[nodiscard]] const std::vector<std::string>& rigs() const noexcept {
        return animation_.rigs();
    }
    /// Each rig that was left out, and why.
    [[nodiscard]] const std::vector<game_backend::RigProblem>& problems() const noexcept {
        return animation_.problems();
    }
    /// The nodes of `world`, the one Play entered with, that have a pose. Until the next tick.
    /// Every pose is that of the last tick.
    [[nodiscard]] Span<const AnimatedNode> posed(const scene::serialization::World& world);
    /// Those of a picture that is seen from `viewer` and leaves out `hidden`, by identity in
    /// ascending order (`AuthoredFrame::hidden_nodes`), who are not posed. Those that are small in
    /// it are blended (`game_backend::DistantPoses`). Which way the picture looks is not asked: a
    /// character behind the camera may throw its shadow into it.
    [[nodiscard]] Span<const AnimatedNode> posed_for(const scene::serialization::World& world,
                                                     const game_backend::PoseViewer& viewer,
                                                     Span<const u64> hidden);
    [[nodiscard]] const game_backend::AuthoredAnimation& animation() const noexcept {
        return animation_;
    }

private:
    /// `rows_` and `drawn_`: the nodes that are shown, without `hidden`.
    void gather(const scene::serialization::World& world, Span<const u64> hidden);
    [[nodiscard]] Span<const AnimatedNode> posed_rows(const scene::serialization::World& world);

    std::string project_;
    std::shared_ptr<jobs::JobSystem> workers_;
    game_backend::AuthoredAnimation animation_;
    gameplay::PlaySession* play_ = nullptr;
    std::vector<AnimatedNode> posed_;
    /// The nodes of the picture, by row, and who they are.
    std::vector<u32> rows_;
    std::vector<ecs::Entity> drawn_;
};

}  // namespace cy::sample::editor_window
