// SPDX-License-Identifier: MIT
// Gameplay against cooked cells and a save: streaming is not death, and references survive.
// `gameplay-framework`, closed at M11.e.
//
//   "Gameplay lifecycle and death" — "Streaming is not death": a published cell unloads through
//   `unload_cell()`, every entity leaves with `StreamedOut`, and the death observer is never
//   called. The control half destroys one unit as gameplay, and that one IS a death, so the
//   observer is shown to be live.
//
//   "Gameplay references" — an objective's target is resolved through a real cell's publication:
//   resolved while it is published, not resident once it is withdrawn, destroyed once the overlay
//   records its removal, unknown for an identity nothing catalogues — and after the overlay goes
//   through a committed save generation and back into a FRESH world, the same identity resolves to
//   the same object, carrying the same data, while the destroyed one stays destroyed.
//
// Every cell here is cooked with `world::CellBuilder` and published by `world::CellActivation`, the
// path streaming itself takes; nothing is staged by hand.

#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/attributes.h>
#include <cy/core/reflect/type_info.h>
#include <cy/ecs/world.h>
#include <cy/gameplay/lifecycle.h>
#include <cy/gameplay/references.h>
#include <cy/save/archive.h>
#include <cy/save/storage.h>
#include <cy/test/test.h>
#include <cy/world/activation.h>
#include <cy/world/cell.h>
#include <cy/world/layers.h>
#include <cy/world/overlay.h>
#include <cy/world/persistence/load_pipeline.h>
#include <cy/world/persistence/save_translation.h>
#include <cy/world/streaming.h>

#include <cstddef>

namespace {

using namespace cy;
using namespace cy::gameplay;

Allocator& memory() noexcept {
    return system_allocator(MemoryDomain::World);
}

constexpr Nanoseconds kUnbounded = 1'000'000'000;

/// What a cooked row carries: which object it is, so "the same object" is checked on data.
struct Marker {
    u32 kind = 0;
    u32 strength = 0;
};

const reflect::TypeInfo& marker_type() noexcept {
    static reflect::TypeInfo info;
    info.name = "cy::gameplay::test::Marker";
    info.id = reflect::TypeId(9851);
    info.size = static_cast<u32>(sizeof(Marker));
    info.alignment = static_cast<u32>(alignof(Marker));
    info.trivially_relocatable = true;
    return info;
}

/// A cell of `rows` markers whose identities start at `first_id`; row `i` has kind `first_id + i`.
world::CookedCell cook(world::CellId id, i32 x, ecs::ComponentTypeId marker, u64 first_id,
                       u32 rows) {
    const world::CellCoord coord{x, 0, 0, 0};
    world::CellBuilder builder(memory(), id, coord);
    const ecs::ComponentTypeId components[] = {marker};
    for (u32 row = 0; row < rows; ++row) {
        const Marker value{static_cast<u32>(first_id + row), 100 + row};
        const void* values[] = {&value};
        const u32 sizes[] = {static_cast<u32>(sizeof(Marker))};
        CY_REQUIRE(builder
                       .add_entity(world::PersistentId{first_id + row}, world::kDefaultLayer,
                                   components, values, sizes)
                       .has_value());
    }
    return builder.finish();
}

void publish(world::CellActivation& activation, const world::CookedCell& cell,
             const world::LayerTable& layers, const world::PersistenceOverlay* overlay,
             ecs::World& world) {
    const auto phase = activation.advance(cell, layers, overlay, kUnbounded);
    CY_REQUIRE(phase.has_value());
    CY_REQUIRE(*phase == world::StagingPhase::Ready);
    CY_REQUIRE(activation.publish(world, layers).has_value());
}

struct Observed {
    u32 deaths = 0;
    u32 streamed = 0;
    u32 destroyed = 0;
};

void on_death(void* user, ecs::Entity /*entity*/, u64 /*tick*/) noexcept {
    ++static_cast<Observed*>(user)->deaths;
}

void on_despawn(void* user, const Departure& departure) noexcept {
    auto* seen = static_cast<Observed*>(user);
    if (departure.reason.cause == DespawnCause::StreamedOut) {
        ++seen->streamed;
    } else if (departure.reason.cause == DespawnCause::Destroyed) {
        ++seen->destroyed;
    }
}

/// World overlay → save overlay → committed generation → loaded save overlay → world overlay.
void save_and_load(const ecs::ComponentRegistry& components,
                   const world::PersistenceOverlay& original, world::PersistenceOverlay& loaded) {
    world::SaveTranslation translation;
    translation.components = &components;
    save::Overlay outgoing(memory());
    CY_REQUIRE(world::to_save_overlay(original, translation, outgoing, nullptr).has_value());
    save::MemoryBackend store(memory());
    save::SaveArchive archive(memory());
    CY_REQUIRE(archive.open(store).has_value());
    save::SaveIdentity identity;
    identity.build_id = "gameplay-references-test";
    CY_REQUIRE(archive.commit(outgoing, identity).has_value());
    save::Overlay incoming(memory());
    save::LoadReport report;
    CY_REQUIRE(archive.load(save::LoadPolicy{}, incoming, report).has_value());
    CY_REQUIRE(world::from_save_overlay(incoming, translation, loaded, nullptr).has_value());
}

const Marker* marker_of(const ecs::World& world, ecs::Entity entity, ecs::ComponentTypeId id) {
    return world.get<Marker>(entity, id);
}

// A reference is an identity and nothing else; holding one cannot hold a runtime entity.
static_assert(sizeof(GameplayReference) == sizeof(world::PersistentId));

}  // namespace

CY_TEST_CASE(
    "gameplay_world: a cell that unloads despawns its entities as streaming, nobody dies") {
    ecs::World world(memory());
    CY_REQUIRE(world.initialize().has_value());
    const ecs::ComponentTypeId marker = *world.components().register_reflected(marker_type());
    world::LayerTable layers(memory());
    const world::CookedCell region = cook(world::CellId{0xB0}, 1, marker, 300, 3);
    world::CellActivation activation(memory(), region);
    publish(activation, region, layers, nullptr, world);
    CY_REQUIRE_EQ(activation.published_rows(), 3U);
    const ecs::Entity first = activation.entities()[0];
    const ecs::Entity soldier = *world.create(Span<const ecs::ComponentTypeId>(&marker, 1));

    Lifecycle lifecycle(memory());
    Observed seen;
    CY_REQUIRE(lifecycle.observe_death(&on_death, &seen).has_value());
    CY_REQUIRE(lifecycle.observe_despawn(&on_despawn, &seen).has_value());

    CY_REQUIRE(unload_cell(lifecycle, activation, world, 50).has_value());
    CY_REQUIRE(lifecycle.flush(world).has_value());
    CY_CHECK_FALSE(activation.published());
    CY_CHECK_FALSE(world.is_alive(first));
    CY_CHECK_EQ(seen.streamed, 3U);
    // The cell's three left by streaming; not one of them ran death logic.
    CY_CHECK_EQ(seen.deaths, 0U);

    // The control: a unit gameplay destroys is a death, through the same observer.
    CY_REQUIRE(lifecycle.despawn(soldier, DespawnReason{DespawnCause::Destroyed}, 51).has_value());
    CY_REQUIRE(lifecycle.flush(world).has_value());
    CY_CHECK_EQ(seen.deaths, 1U);
    CY_CHECK_EQ(seen.destroyed, 1U);
    CY_CHECK_EQ(lifecycle.departures(), 4U);
}

CY_TEST_CASE("gameplay_world: a reference is not resident, destroyed, and the same after a save") {
    ecs::World world(memory());
    CY_REQUIRE(world.initialize().has_value());
    const ecs::ComponentTypeId marker = *world.components().register_reflected(marker_type());
    world::LayerTable layers(memory());
    const world::CellId region_id{0xB1};
    const world::CookedCell home = cook(world::CellId{0xA1}, 0, marker, 100, 2);
    const world::CookedCell region = cook(region_id, 1, marker, 200, 3);
    world::PersistenceOverlay overlay(memory());

    ReferenceResolver resolver(memory());
    CY_REQUIRE(resolver.catalogue(home).has_value());
    CY_REQUIRE(resolver.catalogue(region).has_value());
    resolver.set_overlay(&overlay);
    CY_CHECK_EQ(resolver.catalogued(), 5U);

    const GameplayReference tower{world::PersistentId{201}};
    const GameplayReference gate{world::PersistentId{202}};
    const GameplayReference cut{world::PersistentId{999}};

    // Catalogued but never published: valid, and not resident.
    CY_CHECK(resolver.resolve(tower, world).state == ReferenceState::NotResident);
    CY_CHECK(resolver.resolve(cut, world).state == ReferenceState::Unknown);
    CY_CHECK(resolver.resolve(GameplayReference{}, world).state == ReferenceState::Unknown);

    world::CellActivation activation(memory(), region);
    publish(activation, region, layers, &overlay, world);
    CY_REQUIRE(resolver.track(activation).has_value());
    const Resolution resolved = resolver.resolve(tower, world);
    CY_REQUIRE(resolved.state == ReferenceState::Resolved);
    CY_CHECK(resolved.cell == region_id);
    const Marker* seen = marker_of(world, resolved.entity, marker);
    CY_REQUIRE(seen != nullptr);
    CY_CHECK_EQ(seen->kind, 201U);

    // The region unloads. The objective's reference stays valid and answers not resident; nothing
    // has to untrack the cell for that to be true, because a withdrawn cell resolves nothing.
    Lifecycle lifecycle(memory());
    CY_REQUIRE(unload_cell(lifecycle, activation, world, 60).has_value());
    CY_REQUIRE(lifecycle.flush(world).has_value());
    CY_CHECK(resolver.resolve(tower, world).state == ReferenceState::NotResident);
    CY_CHECK_FALSE(resolver.resolve(tower, world).entity.valid());

    // Back in: the same identity resolves again, to whatever entity the cell was given this time.
    CY_REQUIRE(activation.publish(world, layers).has_value());
    CY_REQUIRE(resolver.resolve(tower, world).state == ReferenceState::Resolved);
    const Resolution gate_live = resolver.resolve(gate, world);
    CY_REQUIRE(gate_live.state == ReferenceState::Resolved);

    // The gate is destroyed in play: the world records it, gameplay removes it.
    CY_REQUIRE(overlay.record_removed(region_id, gate.target).has_value());
    CY_REQUIRE(lifecycle.despawn(gate_live.entity, DespawnReason{DespawnCause::Destroyed}, 70)
                   .has_value());
    CY_REQUIRE(lifecycle.flush(world).has_value());
    CY_CHECK(resolver.resolve(gate, world).state == ReferenceState::Destroyed);
    CY_CHECK(resolver.resolve(tower, world).state == ReferenceState::Resolved);

    // Save, and load into a fresh world as a new process would.
    world::PersistenceOverlay loaded(memory());
    save_and_load(world.components(), overlay, loaded);

    ecs::World fresh(memory());
    CY_REQUIRE(fresh.initialize().has_value());
    const ecs::ComponentTypeId fresh_marker = *fresh.components().register_reflected(marker_type());
    world::LayerTable fresh_layers(memory());
    world::CellActivation reloaded(memory(), region);
    publish(reloaded, region, fresh_layers, &loaded, fresh);
    // The destroyed gate never comes back into the world.
    CY_CHECK_EQ(reloaded.published_rows(), 2U);

    ReferenceResolver after(memory());
    CY_REQUIRE(after.catalogue(home).has_value());
    CY_REQUIRE(after.catalogue(region).has_value());
    after.set_overlay(&loaded);
    CY_REQUIRE(after.track(reloaded).has_value());

    const Resolution tower_after = after.resolve(tower, fresh);
    CY_REQUIRE(tower_after.state == ReferenceState::Resolved);
    const Marker* same = marker_of(fresh, tower_after.entity, fresh_marker);
    CY_REQUIRE(same != nullptr);
    CY_CHECK_EQ(same->kind, 201U);
    CY_CHECK_EQ(same->strength, 101U);
    CY_CHECK(after.resolve(gate, fresh).state == ReferenceState::Destroyed);
    CY_CHECK(after.resolve(GameplayReference{world::PersistentId{100}}, fresh).state ==
             ReferenceState::NotResident);
}

// --- Persistent identity through a save ---------------------------------------------------------
//
// `save-and-persistence` — "Persistent identity": "a reference whose target is not resident SHALL
// remain valid and resolve to a defined unresolved state", and "WHEN a quest refers to an entity
// in an unloaded region THEN the reference SHALL be preserved and resolvable when that region
// loads". The reference here is not held by the test: it is a field of a campaign-scope quest
// record, written into a save, and read back out of the save the engine's load driver loaded.

namespace {

constexpr i32 kQuestCells = 16;
constexpr i32 kQuestRegion = 12;

/// A quest: the object it points at, and a second one the player destroyed before saving.
struct Quest {
    u64 target = 0;
    u64 destroyed = 0;
    u64 cut = 0;
};

const reflect::TypeInfo& quest_type() noexcept {
    static const auto field = [](const char* name, u32 id, u32 offset) {
        reflect::FieldInfo info;
        info.name = name;
        info.id = reflect::FieldId(id);
        info.kind = reflect::FieldKind::U64;
        info.offset = offset;
        info.size = sizeof(u64);
        info.attributes.declared = reflect::AttributeKind::Persistence;
        info.attributes.persistence = reflect::PersistenceKind::PersistentState;
        return info;
    };
    static const reflect::FieldInfo fields[] = {
        field("target", 1, static_cast<u32>(offsetof(Quest, target))),
        field("destroyed", 2, static_cast<u32>(offsetof(Quest, destroyed))),
        field("cut", 3, static_cast<u32>(offsetof(Quest, cut))),
    };
    static reflect::TypeInfo info;
    info.name = "cy::gameplay::test::Quest";
    info.id = reflect::TypeId(9852);
    info.size = static_cast<u32>(sizeof(Quest));
    info.alignment = static_cast<u32>(alignof(Quest));
    info.trivially_relocatable = true;
    info.fields = fields;
    info.field_count = 3;
    return info;
}

world::PartitionConfig quest_grid() noexcept {
    return world::uniform_grid_config(100.0f);
}

world::WorldPosition quest_cell_centre(i32 x) noexcept {
    return world::from_absolute(quest_grid(), world::WorldVec3d{(x * 100.0) + 50.0, 50.0, 50.0}, 0);
}

/// A row of sixteen cells of three markers each, streamed the way play streams them.
struct QuestWorld {
    ecs::World ecs{memory()};
    ecs::ComponentTypeId marker = ecs::kInvalidComponent;
    world::HierarchicalGrid grid{quest_grid()};
    world::WorldStreaming streaming{memory(), grid, ecs};
    world::PersistenceOverlay overlay{memory()};

    QuestWorld() {
        CY_REQUIRE(ecs.initialize().has_value());
        marker = *ecs.components().register_reflected(marker_type());
        for (i32 x = 0; x < kQuestCells; ++x) {
            const world::CellCoord coord{x, 0, 0, 0};
            world::CellBuilder builder(memory(), grid.id_of(coord), coord);
            const ecs::ComponentTypeId components[] = {marker};
            for (u32 row = 0; row < 3; ++row) {
                const u64 id = (static_cast<u64>(x) * 100U) + row + 1U;
                const Marker value{static_cast<u32>(id), 100U + row};
                const void* values[] = {&value};
                const u32 sizes[] = {static_cast<u32>(sizeof(Marker))};
                CY_REQUIRE(builder
                               .add_entity(world::PersistentId{id}, world::kDefaultLayer,
                                           components, values, sizes)
                               .has_value());
            }
            world::CellPayload payload;
            payload.channel = world::Channel::Geometry;
            payload.size_bytes = 512;
            CY_REQUIRE(builder.add_payload(payload).has_value());
            CY_REQUIRE(streaming.add_cell(builder.finish()).has_value());
        }
    }

    [[nodiscard]] world::CellId cell(i32 x) const noexcept {
        return grid.id_of(world::CellCoord{x, 0, 0, 0});
    }

    [[nodiscard]] world::SaveTranslation translation() const noexcept {
        world::SaveTranslation out;
        out.components = &ecs.components();
        return out;
    }
};

world::StreamingBudget quest_budget() noexcept {
    world::StreamingBudget out;
    out.io_bytes_per_tick = 1ULL << 30;
    out.entity_memory_bytes = 1ULL << 30;
    out.activation_time_per_tick = 1'000'000'000;
    return out;
}

Status stream_from_start(void* user, world::WorldStreaming& streaming) noexcept {
    world::StreamingSource player;
    player.position = quest_cell_centre(0);
    player.radius = 150.0f;
    player.activates = true;
    player.klass = world::RequestClass::Gameplay;
    Expected<world::SourceId, Error> added = streaming.sources().add(player);
    if (!added) {
        return make_unexpected(added.error());
    }
    *static_cast<world::SourceId*>(user) = *added;
    return ok();
}

}  // namespace

CY_TEST_CASE("gameplay_world: a saved quest's reference into an unloaded region resolves on load") {
    const world::PersistentId tower{(static_cast<u64>(kQuestRegion) * 100U) + 2U};
    const world::PersistentId gate{(static_cast<u64>(kQuestRegion) * 100U) + 3U};
    const world::PersistentId cut{999'999};

    // The session that saved: the gate is destroyed, the quest points at the tower.
    save::MemoryBackend store(memory());
    save::SaveArchive archive(memory());
    CY_REQUIRE(archive.open(store).has_value());
    {
        QuestWorld before;
        CY_REQUIRE(before.overlay.record_removed(before.cell(kQuestRegion), gate).has_value());
        save::Overlay saved(memory());
        CY_REQUIRE(world::to_save_overlay(before.overlay, before.translation(), saved).has_value());
        const Quest quest{tower.value, gate.value, cut.value};
        CY_REQUIRE(
            saved.record_fragment(save::Scope::Campaign, quest_type(), &quest, 1).has_value());
        save::SaveIdentity identity;
        identity.build_id = "gameplay-quest-test";
        CY_REQUIRE(archive.commit(saved, identity).has_value());
    }

    // A fresh process: content cooked again with unchanged partition settings, the save loaded by
    // the engine's driver, the player at the start of the row — twelve cells from the tower.
    QuestWorld after;
    world::SourceId player = world::kInvalidSource;
    world::LoadRequest request;
    request.archive = &archive;
    request.translation = after.translation();
    request.streaming = &after.streaming;
    request.overlay = &after.overlay;
    request.budget = quest_budget();
    world::LoadHooks hooks;
    hooks.user = &player;
    hooks.begin_streaming = stream_from_start;
    world::SaveLoader loader(memory());
    CY_REQUIRE(loader.run(request, hooks).has_value());
    CY_REQUIRE(after.streaming.state_of(after.cell(kQuestRegion)) != world::CellState::Activated);

    // The quest comes back out of the save, not out of this test.
    const save::Fragment* saved_quest =
        loader.saved().find_fragment(save::Scope::Campaign, quest_type().id);
    CY_REQUIRE(saved_quest != nullptr);
    reflect::FieldIndex fields;
    CY_REQUIRE(fields.build(quest_type()).has_value());
    Quest quest;
    CY_REQUIRE(serialize::record_to_object(saved_quest->record, fields, &quest).has_value());
    const GameplayReference target{world::PersistentId{quest.target}};
    const GameplayReference destroyed{world::PersistentId{quest.destroyed}};
    const GameplayReference unknown{world::PersistentId{quest.cut}};

    ReferenceResolver resolver(memory());
    for (i32 x = 0; x < kQuestCells; ++x) {
        CY_REQUIRE(resolver.catalogue(*after.streaming.cooked_of(after.cell(x))).has_value());
        CY_REQUIRE(resolver.track(*after.streaming.activation_of(after.cell(x))).has_value());
    }
    resolver.set_overlay(&after.overlay);

    // Region unloaded: preserved, valid, and not resident — not unknown, not a fault.
    const Resolution waiting = resolver.resolve(target, after.ecs);
    CY_CHECK(waiting.state == ReferenceState::NotResident);
    CY_CHECK(waiting.cell == after.cell(kQuestRegion));
    CY_CHECK_FALSE(waiting.entity.valid());
    CY_CHECK(resolver.resolve(destroyed, after.ecs).state == ReferenceState::Destroyed);
    CY_CHECK(resolver.resolve(unknown, after.ecs).state == ReferenceState::Unknown);

    // The player walks there. The same streaming path loads the region, and the reference resolves
    // to the same object it named when it was saved.
    CY_REQUIRE(after.streaming.sources()
                   .move_to(player, quest_cell_centre(kQuestRegion), Vec3{})
                   .has_value());
    for (u32 tick = 0; tick < 8; ++tick) {
        CY_REQUIRE(after.streaming.tick(quest_budget()).has_value());
    }
    CY_REQUIRE(after.streaming.state_of(after.cell(kQuestRegion)) == world::CellState::Activated);
    const Resolution arrived = resolver.resolve(target, after.ecs);
    CY_REQUIRE(arrived.state == ReferenceState::Resolved);
    const Marker* object = marker_of(after.ecs, arrived.entity, after.marker);
    CY_REQUIRE(object != nullptr);
    CY_CHECK_EQ(static_cast<u64>(object->kind), tower.value);
    CY_CHECK_EQ(object->strength, 101U);
    // The destroyed gate was never published in the region that loaded.
    CY_CHECK(resolver.resolve(destroyed, after.ecs).state == ReferenceState::Destroyed);
    CY_CHECK_EQ(after.streaming.entities_of(after.cell(kQuestRegion)).size(), 2U);
}
