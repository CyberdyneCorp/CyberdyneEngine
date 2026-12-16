// SPDX-License-Identifier: MIT
#pragma once
// Gameplay lifecycle: death, despawn reasons, and the defined point removal happens at.
//
// `gameplay-framework` — "Gameplay lifecycle and death": "Gameplay lifecycle SHALL be distinct from
// entity lifetime. Gameplay death SHALL NOT imply entity destruction." and "Removal SHALL carry a
// structured despawn reason — destroyed, streamed out, session ended, replaced, scripted, or
// editor — extensible by gameplay tag, so systems can distinguish a unit dying from a region
// unloading."
//
// ================================================================================================
// TWO SEPARATE EVENTS, BECAUSE THEY ARE TWO SEPARATE DECISIONS
// ================================================================================================
//
// `defeat()` is gameplay death. The entity stays alive: it may animate, burn as a wreck, be
// revived, or stay forever. What runs is the death-triggered logic — score, loot, the objective
// that waited for it — and, when a marker component is declared, the marker is added so a system
// can find every wreck with an ordinary query.
//
// `despawn()` is removal, and it carries its reason. Only one reason is a death: `Destroyed`, when
// gameplay removes an entity it had not already defeated. A cell streaming out, a session ending,
// an editor deleting, a scripted swap — none of those is a unit dying, and none runs death logic.
// That is the "Streaming is not death" scenario: an RTS that awarded a kill every time the camera
// panned away would be the bug.
//
// ================================================================================================
// NOTHING HAPPENS UNTIL `flush()`
// ================================================================================================
//
// Both calls queue. "Structural changes — spawn, destroy, add or remove component — SHALL be
// recorded in command buffers and applied at defined points, never mutated during parallel
// iteration." `flush()` is that point: a system iterating chunks may defeat or despawn as it goes,
// and the world does not move under it.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/ecs/component.h>
#include <cy/ecs/entity.h>
#include <cy/gameplay/tags.h>

namespace cy::ecs {
class World;
}

namespace cy::world {
class CellActivation;
}

namespace cy::gameplay {

/// Why an entity left the world. The engine's six; a project refines one with a gameplay tag in
/// `DespawnReason::detail` rather than adding an enumerator.
enum class DespawnCause : u8 {
    /// Gameplay removed it. The only cause that is a death.
    Destroyed = 0,
    /// Its cell unloaded. It still exists in the world's persistent state.
    StreamedOut,
    /// The session it belonged to ended.
    SessionEnded,
    /// Something took its place — an upgrade, a vehicle swapped for its wreck model.
    Replaced,
    /// A script removed it for presentation, not as an outcome.
    Scripted,
    /// An editor operation deleted it.
    Editor,
    Count,
};

[[nodiscard]] const char* despawn_cause_name(DespawnCause cause) noexcept;

/// Is removal for this cause a gameplay death? One cause answers yes, and that is the whole rule.
[[nodiscard]] constexpr bool despawn_is_death(DespawnCause cause) noexcept {
    return cause == DespawnCause::Destroyed;
}

/// The structured reason a removal carries.
struct DespawnReason {
    DespawnCause cause = DespawnCause::Destroyed;
    /// A project's refinement: `Despawn.Scripted.Cutscene`, `Despawn.Destroyed.Demolished`. Matched
    /// through `TagRegistry::matches`, so a consumer that asks for `Despawn.Scripted` sees both.
    TagId detail = kInvalidTag;
};

/// One removal, as observers are told about it.
struct Departure {
    ecs::Entity entity;
    DespawnReason reason;
    u64 tick = 0;
};

/// Gameplay death and despawn, queued and applied at `flush()`.
///
/// Not a base class and not a manager singleton: a session owns one, as it owns its command stream,
/// and reaches it through its services.
class Lifecycle {
public:
    /// Death-triggered logic: score, loot, an objective's completion. Runs at `flush()`, once per
    /// death, never for a removal that is not one.
    using DeathObserver = void (*)(void* user, ecs::Entity entity, u64 tick) noexcept;
    /// Every removal, with its reason.
    using DespawnObserver = void (*)(void* user, const Departure& departure) noexcept;

    static constexpr u32 kMaxObservers = 16;

    explicit Lifecycle(Allocator& allocator) noexcept;

    Lifecycle(const Lifecycle&) = delete;
    Lifecycle& operator=(const Lifecycle&) = delete;

    /// The tag component `flush()` adds to a defeated entity, so wrecks are found by a query. Unset
    /// by default: a project that keeps defeat in its own data declares none.
    void set_defeated_marker(ecs::ComponentTypeId marker) noexcept { marker_ = marker; }

    [[nodiscard]] Status observe_death(DeathObserver observer, void* user) noexcept;
    [[nodiscard]] Status observe_despawn(DespawnObserver observer, void* user) noexcept;

    /// Gameplay death. Queued; at `flush()` the death observers run and the marker is added. The
    /// entity is NOT destroyed. Defeating an entity twice is refused, so its death logic runs once.
    [[nodiscard]] Status defeat(ecs::Entity entity, u64 tick) noexcept;
    /// Has `defeat()` been applied to this entity, and has it not been despawned since?
    [[nodiscard]] bool defeated(ecs::Entity entity) const noexcept;

    /// Remove an entity, for `reason`. Queued; `flush()` destroys it.
    [[nodiscard]] Status despawn(ecs::Entity entity, DespawnReason reason, u64 tick) noexcept;

    /// Record removals that their owner performs itself — a cell's withdrawal destroys its own
    /// entities. `flush()` reports them and destroys nothing. See `unload_cell()`.
    [[nodiscard]] Status record_departures(Span<const ecs::Entity> entities, DespawnReason reason,
                                           u64 tick) noexcept;

    /// The defined point. Applies every queued defeat, then every queued removal, in the order they
    /// were queued, and tells the observers.
    [[nodiscard]] Status flush(ecs::World& world) noexcept;

    [[nodiscard]] u32 pending() const noexcept {
        return static_cast<u32>(pending_defeats_.size() + pending_departures_.size());
    }
    [[nodiscard]] u64 deaths() const noexcept { return deaths_; }
    [[nodiscard]] u64 departures() const noexcept { return departures_; }

private:
    struct Queued {
        Departure departure;
        /// False when the owner destroys the entity itself.
        bool destroy = true;
    };
    struct Defeat {
        ecs::Entity entity;
        u64 tick = 0;
    };

    void notify_death(ecs::Entity entity, u64 tick) noexcept;
    void forget_defeat(ecs::Entity entity) noexcept;
    [[nodiscard]] bool queued_defeat(ecs::Entity entity) const noexcept;
    [[nodiscard]] Status apply_defeats(ecs::World& world) noexcept;
    [[nodiscard]] Status apply_departures(ecs::World& world) noexcept;

    Array<Defeat> pending_defeats_;
    Array<Queued> pending_departures_;
    Array<ecs::Entity> defeated_;
    DeathObserver death_observers_[kMaxObservers] = {};
    void* death_users_[kMaxObservers] = {};
    u32 death_count_ = 0;
    DespawnObserver despawn_observers_[kMaxObservers] = {};
    void* despawn_users_[kMaxObservers] = {};
    u32 despawn_count_ = 0;
    ecs::ComponentTypeId marker_ = ecs::kInvalidComponent;
    u64 deaths_ = 0;
    u64 departures_ = 0;
};

/// Unload a published cell: every entity it published leaves with `StreamedOut`, and the cell is
/// withdrawn. No death logic runs, because nothing died. The departures are reported at the next
/// `flush()`.
[[nodiscard]] Status unload_cell(Lifecycle& lifecycle, world::CellActivation& cell,
                                 ecs::World& world, u64 tick) noexcept;

}  // namespace cy::gameplay
