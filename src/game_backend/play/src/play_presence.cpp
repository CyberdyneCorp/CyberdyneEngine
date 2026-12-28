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
    const auto rows = static_cast<u32>(authored.nodes().size());
    nodes_.resize(rows);
    for (u32 row = 0; row < rows; ++row) {
        note_row(session, row);
    }
}

void PlayPresence::note_row(gameplay::PlaySession& session, u32 row) noexcept {
    nodes_.resize(std::max(nodes_.size(), usize{row} + 1U));
    Known& known = nodes_[row];
    const ecs::Entity entity = session.entity_at(row);
    const scene::Node node = session.tree()->node(entity);
    if (known.entity != entity) {
        known = Known{entity, {}, {}, node.enabled(), node.visible()};
    }
    known.body = node.valid() ? session.bridge()->body_of(entity) : physics::BodyHandle{};
    known.placed = node.local_transform();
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
        if (Status marked = settle_flags(node, known); !marked) {
            return marked;
        }
    }
    return ok();
}

Status PlayPresence::settle_flags(const scene::Node& node, Known& known) noexcept {
    Status marked = ok();
    if (node.enabled() != known.enabled) {
        known.enabled = node.enabled();
        marked = node.set_enabled(known.enabled);
    }
    if (marked && node.visible() != known.visible) {
        known.visible = node.visible();
        marked = node.set_visible(known.visible);
    }
    return marked;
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
