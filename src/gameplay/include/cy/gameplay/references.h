// SPDX-License-Identifier: MIT
#pragma once
// Gameplay references: long-lived references by persistent identity, resolved without blocking.
//
// `gameplay-framework` — "Gameplay references": "Long-lived gameplay references SHALL use
// persistent identity (see `world-partition-and-streaming`), not runtime entity identifiers, so
// that a reference survives streaming, saving, and world changes. Resolution SHALL return a defined
// state — resolved, not resident, destroyed, or unknown — and SHALL NOT block or fault."
//
// ================================================================================================
// WHY A REFERENCE HOLDS NO `ecs::Entity`
// ================================================================================================
//
// A runtime entity is reissued every time its cell is published. An objective that held one would
// point at nothing after the player walked away and back, and at the wrong unit after a load reused
// the slot. So `GameplayReference` carries only a `world::PersistentId`, and the entity is looked
// up at the moment it is needed, from the cells that are published right now. A runtime entity is
// what a system uses within a tick; this is what it keeps between them.
//
// ================================================================================================
// WHERE EACH ANSWER COMES FROM
// ================================================================================================
//
//   Destroyed     the persistence overlay records the object as removed. That record is what a save
//                 carries, so the answer survives a reload rather than living in this object.
//   Resolved      a published cell lists the identity, and its entity is alive.
//   NotResident   the identity is catalogued — some cooked cell contains it — but that cell is not
//                 published. The reference is valid; the object is simply elsewhere.
//   Unknown       nothing catalogues the identity: a typo, or content that was cut.
//
// Every lookup is over in-memory tables. Nothing here loads, waits or streams: a reference to an
// unloaded region answers NotResident immediately, and whether to request the region is the
// caller's decision.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/ecs/entity.h>
#include <cy/world/partition.h>

namespace cy::ecs {
class World;
}

namespace cy::world {
class CellActivation;
class PersistenceOverlay;
struct CookedCell;
}  // namespace cy::world

namespace cy::gameplay {

/// A reference that outlives a tick. Persistent identity only.
struct GameplayReference {
    world::PersistentId target;

    [[nodiscard]] constexpr bool is_set() const noexcept { return target.is_valid(); }
};

/// The four defined answers.
enum class ReferenceState : u8 {
    Resolved = 0,
    NotResident,
    Destroyed,
    Unknown,
    Count,
};

[[nodiscard]] const char* reference_state_name(ReferenceState state) noexcept;

/// A reference's state now, and the entity it names this tick when it is resolved.
struct Resolution {
    ReferenceState state = ReferenceState::Unknown;
    /// Set only when `state` is `Resolved`. Valid for this tick.
    ecs::Entity entity;
    /// The cell the target is catalogued in, when it is catalogued.
    world::CellId cell;
};

/// Resolves gameplay references against the world's catalogue, its published cells and its
/// persistence overlay.
class ReferenceResolver {
public:
    explicit ReferenceResolver(Allocator& allocator) noexcept;

    ReferenceResolver(const ReferenceResolver&) = delete;
    ReferenceResolver& operator=(const ReferenceResolver&) = delete;

    /// Record which cell each of a cooked cell's identities lives in. The catalogue is what makes
    /// "not resident" different from "unknown".
    [[nodiscard]] Status catalogue(const world::CookedCell& cell) noexcept;

    /// The overlay whose removals answer `Destroyed`. Not owned; null means nothing is destroyed.
    void set_overlay(const world::PersistenceOverlay* overlay) noexcept { overlay_ = overlay; }

    /// A published cell to resolve through. Not owned; the caller removes it before withdrawing or
    /// destroying it. Adding a cell twice is refused.
    [[nodiscard]] Status track(const world::CellActivation& cell) noexcept;
    void untrack(world::CellId cell) noexcept;

    /// The reference's state now. Never blocks; never faults on a stale or unset reference.
    [[nodiscard]] Resolution resolve(GameplayReference reference,
                                     const ecs::World& world) const noexcept;

    [[nodiscard]] u32 catalogued() const noexcept { return static_cast<u32>(catalogue_.size()); }

private:
    struct Entry {
        world::PersistentId id;
        world::CellId cell;
    };

    [[nodiscard]] const Entry* find(world::PersistentId id) const noexcept;
    [[nodiscard]] ecs::Entity resident_entity(world::CellId cell,
                                              world::PersistentId id) const noexcept;

    /// Sorted by identity, so a lookup is a binary search.
    Array<Entry> catalogue_;
    Array<const world::CellActivation*> cells_;
    const world::PersistenceOverlay* overlay_ = nullptr;
};

}  // namespace cy::gameplay
