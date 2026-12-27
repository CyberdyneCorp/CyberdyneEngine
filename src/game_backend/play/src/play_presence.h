// SPDX-License-Identifier: MIT
#pragma once
// What a behaviour did to whether things are there and where: nodes it disabled, enabled, hid or
// showed, nodes it put somewhere else, and characters whose node is gone or disabled. Without this
// a destroyed player's capsule would stand in a trigger for ever, and the trigger would never hear
// them leave.

#include <cy/core/base/expected.h>
#include <cy/game_backend/character_backend.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/serialization/worldfile.h>

#include <vector>

namespace cy::game_backend {

class PlayPresence {
public:
    /// Before the tick's behaviours: where every node is.
    void note(gameplay::PlaySession& session, const scene::serialization::World& authored) noexcept;
    /// One node, for a copy made during the tick: what its maker does to it next is found too.
    void note_row(gameplay::PlaySession& session, u32 row) noexcept;
    /// After them. A behaviour writes `NodeFlags` and `LocalTransform` as plain memory, so
    /// what it changed is found here and handed to the scene, which carries it down the tree, and
    /// to the solver, which would otherwise put the body back where it was.
    [[nodiscard]] Status update(gameplay::PlaySession& session,
                                CharacterAdapter& characters) noexcept;

private:
    /// One node: its entity as last found, its body when it has one, and where it was, whether it
    /// was enabled and whether it was shown then.
    struct Known {
        ecs::Entity entity;
        physics::BodyHandle body;
        Transform placed;
        bool enabled = true;
        bool visible = true;
    };

    [[nodiscard]] Status settle_nodes(gameplay::PlaySession& session) noexcept;
    [[nodiscard]] static Status settle_flags(const scene::Node& node, Known& known) noexcept;
    [[nodiscard]] static Status settle_place(gameplay::PlaySession& session,
                                             const scene::Node& node, const Known& known) noexcept;
    [[nodiscard]] Status settle_characters(scene::SceneTree& tree,
                                           CharacterAdapter& characters) noexcept;

    /// By the node's row in the world. A row is another node's once its copy is gone.
    std::vector<Known> nodes_;
    /// The characters taken out of the world, by entity, in order.
    std::vector<CyEntity> absent_;
};

}  // namespace cy::game_backend
