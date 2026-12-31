// SPDX-License-Identifier: MIT
#include "play_animation.h"

#include "shared_workers.h"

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

Span<const AnimatedNode> PlayAnimation::posed(const scene::serialization::World& world,
                                              const game_backend::PoseViewer* viewer) {
    posed_.clear();
    if (play_ == nullptr || animation_.rigs().empty()) {
        return {};
    }
    if (viewer != nullptr) {
        drawn_.clear();
        for (u32 row = 0; row < world.nodes().size(); ++row) {
            if (world.nodes()[row].shown()) {
                drawn_.push_back(play_->entity_at(row));
            }
        }
        // One that could not be blended is drawn as the last tick posed it.
        (void)animation_.present(*viewer, {drawn_.data(), drawn_.size()});
    }
    for (u32 row = 0; row < world.nodes().size(); ++row) {
        const scene::serialization::WorldNode& node = world.nodes()[row];
        game_backend::AnimatedPose pose;
        if (!node.shown() || !animation_.pose_of(play_->entity_at(row), pose) ||
            pose.mesh.is_nil()) {
            continue;
        }
        char mesh[AssetId::kTextLength + 1] = {};
        (void)pose.mesh.format(mesh);
        posed_.push_back({node.identity, mesh, pose.matrices});
    }
    return {posed_.data(), posed_.size()};
}

}  // namespace cy::sample::editor_window
