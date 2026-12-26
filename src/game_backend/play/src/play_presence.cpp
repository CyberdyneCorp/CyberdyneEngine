// SPDX-License-Identifier: MIT
#include "play_presence.h"

#include <cy/abi/host.h>
#include <cy/scene/node.h>

#include <algorithm>

namespace cy::game_backend {
namespace {

/// Puts `value` in the sorted `held`, or takes it out. True when that changed anything.
[[nodiscard]] bool hold(std::vector<CyEntity>& held, CyEntity value, bool wanted) {
    const auto at = std::ranges::lower_bound(held, value);
    const bool has = at != held.end() && *at == value;
    if (has == wanted) {
        return false;
    }
    if (wanted) {
        held.insert(at, value);
    } else {
        held.erase(at);
    }
    return true;
}

}  // namespace

void PlayPresence::note(gameplay::PlaySession& session,
                        const scene::serialization::World& authored) noexcept {
    const Span<const scene::serialization::WorldNode> nodes = authored.nodes();
    const bool first = nodes_.size() != nodes.size();
    nodes_.resize(nodes.size());
    for (usize index = 0; index < nodes.size(); ++index) {
        Known& known = nodes_[index];
        scene::Node node = session.tree()->node(known.entity);
        if (!node.valid() && (first || known.entity.valid())) {
            known.entity =
                nodes[index].live ? session.entity_for(nodes[index].identity) : ecs::Entity{};
            node = session.tree()->node(known.entity);
        }
        known.body = node.valid() ? session.bridge()->body_of(known.entity) : physics::BodyHandle{};
        known.placed = node.local_transform();
    }
}

Status PlayPresence::update(gameplay::PlaySession& session, CharacterAdapter& characters) noexcept {
    if (Status settled = settle_nodes(session); !settled) {
        return settled;
    }
    return settle_characters(*session.tree(), characters);
}

Status PlayPresence::settle_place(gameplay::PlaySession& session, const scene::Node& node,
                                  const Known& known) noexcept {
    const Transform placed = node.local_transform();
    if (placed == known.placed) {
        return ok();
    }
    // Through the node, so that it is drawn there and what is under it follows.
    if (Status moved = node.set_local_transform(placed); !moved || known.body.is_null()) {
        return moved;
    }
    const scene::Node above = node.parent();
    return session.physics_server()->set_body_transform(
        known.body, above.valid() ? above.world_transform() * placed : placed,
        physics::TeleportMode::Teleport);
}

Status PlayPresence::settle_nodes(gameplay::PlaySession& session) noexcept {
    for (Known& known : nodes_) {
        const scene::Node node = session.tree()->node(known.entity);
        if (!node.valid()) {
            continue;
        }
        if (Status moved = settle_place(session, node, known); !moved) {
            return moved;
        }
        if (node.enabled() == known.enabled) {
            continue;
        }
        known.enabled = node.enabled();
        if (Status marked = node.set_enabled(known.enabled); !marked) {
            return marked;
        }
    }
    return ok();
}

Status PlayPresence::settle_characters(scene::SceneTree& tree,
                                       CharacterAdapter& characters) noexcept {
    // Backwards, because destroying one closes the gap it leaves.
    for (u32 index = characters.count(); index > 0; --index) {
        const CyEntity entity = characters.entity(index - 1U);
        const scene::Node node = tree.node(abi::from_abi(entity));
        if (!node.valid()) {
            (void)hold(absent_, entity, false);
            (void)characters.destroy(entity);
            continue;
        }
        const bool present = node.effective_enabled();
        if (!hold(absent_, entity, !present)) {
            continue;
        }
        if (Status changed = characters.set_present(entity, present); !changed) {
            return changed;
        }
    }
    return ok();
}

}  // namespace cy::game_backend
