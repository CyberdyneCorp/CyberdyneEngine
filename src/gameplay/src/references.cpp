// SPDX-License-Identifier: MIT
// Gameplay references: long-lived references by persistent identity, resolved without blocking.

#include <cy/ecs/world.h>
#include <cy/gameplay/references.h>
#include <cy/world/activation.h>
#include <cy/world/cell.h>
#include <cy/world/overlay.h>

#include <algorithm>
#include <functional>

namespace cy::gameplay {

const char* reference_state_name(ReferenceState state) noexcept {
    switch (state) {
        case ReferenceState::Resolved:
            return "Resolved";
        case ReferenceState::NotResident:
            return "NotResident";
        case ReferenceState::Destroyed:
            return "Destroyed";
        case ReferenceState::Unknown:
        case ReferenceState::Count:
            break;
    }
    return "Unknown";
}

ReferenceResolver::ReferenceResolver(Allocator& allocator) noexcept
    : catalogue_(allocator), cells_(allocator) {}

Status ReferenceResolver::catalogue(const world::CookedCell& cell) noexcept {
    for (const world::CookedBlock& block : cell.blocks.span()) {
        for (const world::PersistentId id : block.ids.span()) {
            const Entry* known = find(id);
            if (known != nullptr && !(known->cell == cell.id)) {
                return fail(ErrorCode::AlreadyExists,
                            "a persistent identity is catalogued in two cells; the cook refuses "
                            "duplicates, so the catalogue does too");
            }
            if (known == nullptr) {
                if (Status added = catalogue_.push_back(Entry{id, cell.id}); !added) {
                    return added;
                }
            }
        }
    }
    std::ranges::sort(catalogue_.span(),
                      [](const Entry& a, const Entry& b) { return a.id < b.id; });
    return ok();
}

Status ReferenceResolver::track(const world::CellActivation& cell) noexcept {
    for (const world::CellActivation* tracked : cells_.span()) {
        if (tracked == &cell || tracked->cell() == cell.cell()) {
            return fail(ErrorCode::AlreadyExists, "that cell is already tracked");
        }
    }
    return cells_.push_back(&cell);
}

void ReferenceResolver::untrack(world::CellId cell) noexcept {
    for (usize index = 0; index < cells_.size(); ++index) {
        if (cells_[index]->cell() == cell) {
            cells_.remove_unordered(index);
            return;
        }
    }
}

const ReferenceResolver::Entry* ReferenceResolver::find(world::PersistentId id) const noexcept {
    const Entry* first = catalogue_.begin();
    const Entry* last = catalogue_.end();
    const Entry* found = std::lower_bound(
        first, last, id,
        [](const Entry& entry, world::PersistentId key) { return entry.id < key; });
    return (found != last && found->id == id) ? found : nullptr;
}

ecs::Entity ReferenceResolver::resident_entity(world::CellId cell,
                                               world::PersistentId id) const noexcept {
    for (const world::CellActivation* tracked : cells_.span()) {
        if (!(tracked->cell() == cell) || !tracked->published()) {
            continue;
        }
        const Span<const world::PersistentId> ids = tracked->persistent_ids();
        const Span<const ecs::Entity> entities = tracked->entities();
        for (usize row = 0; row < ids.size() && row < entities.size(); ++row) {
            if (ids[row] == id) {
                return entities[row];
            }
        }
    }
    return ecs::Entity{};
}

Resolution ReferenceResolver::resolve(GameplayReference reference,
                                      const ecs::World& world) const noexcept {
    Resolution out;
    const Entry* entry = reference.is_set() ? find(reference.target) : nullptr;
    if (entry == nullptr) {
        return out;
    }
    out.cell = entry->cell;
    if (overlay_ != nullptr && overlay_->is_removed(entry->cell, reference.target)) {
        out.state = ReferenceState::Destroyed;
        return out;
    }
    const ecs::Entity entity = resident_entity(entry->cell, reference.target);
    if (entity.valid() && world.is_alive(entity)) {
        out.state = ReferenceState::Resolved;
        out.entity = entity;
        return out;
    }
    out.state = ReferenceState::NotResident;
    return out;
}

}  // namespace cy::gameplay
