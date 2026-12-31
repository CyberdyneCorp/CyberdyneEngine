// SPDX-License-Identifier: MIT
#include "play_animation.h"

#include "shared_workers.h"

#include <algorithm>
#include <utility>

namespace cy::sample::editor_window {

Status PlayAnimation::start(gameplay::PlaySession& play) noexcept {
    stop();
    if (play.world() == nullptr) {
        return fail(ErrorCode::InvalidArgument, "Play's animation needs a running session");
    }
    Expected<std::shared_ptr<jobs::JobSystem>, Error> workers = shared_workers();
    if (!workers) {
        return make_unexpected(workers.error());
    }
    workers_ = std::move(*workers);
    if (Status started = animation_.start(project_, *play.world(), play.tree(), *workers_);
        !started) {
        stop();
        return started;
    }
    play_ = &play;
    return ok();
}

void PlayAnimation::stop() noexcept {
    animation_.stop();
    posed_.clear();
    workers_.reset();
    play_ = nullptr;
}

void PlayAnimation::gather(const scene::serialization::World& world, Span<const u64> hidden) {
    rows_.clear();
    drawn_.clear();
    if (play_ == nullptr || animation_.rigs().empty()) {
        return;
    }
    for (u32 row = 0; row < world.nodes().size(); ++row) {
        const scene::serialization::WorldNode& node = world.nodes()[row];
        if (node.shown() && !std::ranges::binary_search(hidden, node.identity)) {
            rows_.push_back(row);
            drawn_.push_back(play_->entity_at(row));
        }
    }
}

Span<const AnimatedNode> PlayAnimation::posed_rows(const scene::serialization::World& world) {
    posed_.clear();
    for (usize index = 0; index < rows_.size(); ++index) {
        game_backend::AnimatedPose pose;
        if (!animation_.pose_of(drawn_[index], pose) || pose.mesh.is_nil()) {
            continue;
        }
        char mesh[AssetId::kTextLength + 1] = {};
        (void)pose.mesh.format(mesh);
        posed_.push_back({world.nodes()[rows_[index]].identity, mesh, pose.matrices});
    }
    return {posed_.data(), posed_.size()};
}

Span<const AnimatedNode> PlayAnimation::posed(const scene::serialization::World& world) {
    gather(world, {});
    return posed_rows(world);
}

Span<const AnimatedNode> PlayAnimation::posed_for(const scene::serialization::World& world,
                                                  const game_backend::PoseViewer& viewer,
                                                  Span<const u64> hidden) {
    gather(world, hidden);
    // One that could not be blended is drawn as the last tick posed it.
    (void)animation_.present(viewer, {drawn_.data(), drawn_.size()});
    return posed_rows(world);
}

}  // namespace cy::sample::editor_window
