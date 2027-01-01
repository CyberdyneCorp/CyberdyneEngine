// SPDX-License-Identifier: MIT
#pragma once
// A project's baked rigs, animating a world that plays.
//
// The animation panel bakes a graph for a project character (`animation.bake`) into
// `<project>/.cy/cooked/animation/<rig>/` (`cy/animation/rig_manifest.h`). This loads every such
// rig as records into an asset system bound by `AnimationLibrary`, gives them to an
// `AnimationSystem` over the playing world, and answers ABI 1.7's `animation_*` through
// `AnimationAdapter`, so a behaviour's `Animator.attach(to: entity, rig: "hero")` plays the graph
// its author drew.
//
// The editor's Play mode and a packaged world both run this, from the same files.
//
//     start(...)                 before the behaviours start: `onCreate` may attach an animator
//     tick(seconds)              each fixed tick, after the behaviours' own step
//     begin_frame()              before a frame's `onUpdate`, which reads the events of the ticks
//                                since the last
//
// SAME TICKS, SAME POSES. Everything is computed in `tick`, on the calling thread.
//
// A rig that does not load is left out and named in `problems()`. The editor plays on without it; a
// cook and a packaged game refuse.

#include <cy/abi/game/animation.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/values/asset_id.h>
#include <cy/ecs/world.h>
#include <cy/game_backend/distant_poses.h>

#include <memory>
#include <string>
#include <vector>

namespace cy::jobs {
class JobSystem;
}
namespace cy::scene {
class SceneTree;
}

namespace cy::game_backend {

/// A rig that was left out.
struct RigProblem {
    /// Its directory's name.
    std::string rig;
    std::string reason;
};

/// An entity's pose, as the last tick left it or `AuthoredAnimation::present` has it drawn.
struct AnimatedPose {
    /// The skinned mesh its rig was baked for; nil when it has none.
    AssetId mesh;
    /// One matrix for each joint: its placement times its inverse bind. Until the next tick.
    Span<const Mat4> matrices;
};

class AuthoredAnimation {
public:
    explicit AuthoredAnimation(Allocator& allocator) noexcept;
    ~AuthoredAnimation();

    AuthoredAnimation(const AuthoredAnimation&) = delete;
    AuthoredAnimation& operator=(const AuthoredAnimation&) = delete;
    AuthoredAnimation(AuthoredAnimation&&) = delete;
    AuthoredAnimation& operator=(AuthoredAnimation&&) = delete;

    /// `project` holds the rigs; empty for none. `workers` read the records during this call and
    /// outlive `stop`. Fails only when nothing can be animated at all.
    [[nodiscard]] Status start(const std::string& project, ecs::World& world,
                               scene::SceneTree* tree, jobs::JobSystem& workers) noexcept;
    void stop() noexcept;

    [[nodiscard]] Status tick(f32 seconds) noexcept;
    [[nodiscard]] Status begin_frame() noexcept;

    /// The next picture is seen from there and has `drawn` in it: `pose_of` answers for it, until
    /// the next tick. Those that are small in it are posed every few ticks and drawn in between
    /// (`DistantPoses`). A host that never says is given the pose of the last tick for all.
    [[nodiscard]] Status present(const PoseViewer& viewer, Span<const ecs::Entity> drawn) noexcept;
    /// Of those, how many are drawn between two poses.
    [[nodiscard]] u32 distant() const noexcept;
    /// Poses worked out since the start, for every tick and ahead of it.
    [[nodiscard]] u64 poses_worked_out() const noexcept;

    /// What a host binds as `game.animation`; null while stopped.
    [[nodiscard]] abi::game::AnimationBackend* backend() noexcept;
    /// The pose of an entity with an animator, or false.
    [[nodiscard]] bool pose_of(ecs::Entity entity, AnimatedPose& out) const noexcept;

    /// The rigs loaded, by the name a script attaches by.
    [[nodiscard]] const std::vector<std::string>& rigs() const noexcept { return rigs_; }
    [[nodiscard]] const std::vector<RigProblem>& problems() const noexcept { return problems_; }

private:
    struct Loaded;

    [[nodiscard]] Status load_rigs(const std::string& project) noexcept;
    [[nodiscard]] Status load_rig(const std::string& project, const std::string& directory,
                                  u32 index, std::string& reason) noexcept;

    Allocator* allocator_;
    std::unique_ptr<Loaded> loaded_;
    std::vector<std::string> rigs_;
    std::vector<RigProblem> problems_;
};

/// The rigs baked in `project`, by their directories' names, in order.
[[nodiscard]] std::vector<std::string> baked_rigs(const std::string& project);

}  // namespace cy::game_backend
