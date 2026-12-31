// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_PRESENCE_H
#define CY_SAMPLE_AUTHORED_WORLD_PRESENCE_H
// What a packaged world shows that its simulation does not hold: its animated characters and its
// effects. The editor's Play mode runs the same `PlayAnimation` and `SceneVfxRuntime`; a build
// without the animation runtime or the effects has neither here, and its cook refuses a world with
// them.

#include <cy/abi/host.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/serialization/worldfile.h>

#include <memory>
#include <string>

#include "animated_node.h"

namespace cy::vfx {
class SimulationWorld;
}

namespace sample::authored {

class WorldPresence {
public:
    explicit WorldPresence(cy::Allocator& allocator) noexcept;
    ~WorldPresence();

    WorldPresence(const WorldPresence&) = delete;
    WorldPresence& operator=(const WorldPresence&) = delete;
    WorldPresence(WorldPresence&&) = delete;
    WorldPresence& operator=(WorldPresence&&) = delete;

    /// Before the behaviours start, whose `host` reaches the animators and the effects from here.
    /// `project` holds the cooked rigs and effects. On a refusal `detail` names which.
    [[nodiscard]] cy::Status start(const std::string& project, cy::gameplay::PlaySession& session,
                                   const cy::scene::serialization::World& world,
                                   cy::abi::Host& host, std::string& detail);
    /// Before the session it was started with stops.
    void stop() noexcept;

    /// In each fixed step, after the behaviours'.
    [[nodiscard]] cy::Status animate(cy::f32 seconds) noexcept;
    /// After each fixed step, where it left the world's nodes.
    [[nodiscard]] cy::Status step_effects(cy::f32 seconds) noexcept;
    /// Before the behaviours' frame, which reads the animation events since the last.
    [[nodiscard]] cy::Status begin_frame() noexcept;

    /// For a picture seen from `eye`, in which a radian is so many pixels tall, without the nodes
    /// `hidden`, by identity in ascending order. Until the next step.
    [[nodiscard]] cy::Span<const cy::sample::editor_window::AnimatedNode> posed(
        cy::Vec3 eye, cy::f32 pixels_per_radian, cy::Span<const cy::u64> hidden);
    /// Poses worked out since the start.
    [[nodiscard]] cy::u64 poses_worked_out() const noexcept;
    /// The effects as the last step left them, or null when the world has none.
    [[nodiscard]] const cy::vfx::SimulationWorld* effects() const noexcept;
    [[nodiscard]] cy::u32 rig_count() const noexcept;
    [[nodiscard]] cy::u32 effect_count() const noexcept;

private:
    struct Parts;

    cy::Allocator* allocator_;
    std::unique_ptr<Parts> parts_;
};

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_PRESENCE_H
