// SPDX-License-Identifier: MIT
// The load pipeline: a save loaded into a large streaming world by `world::SaveLoader`.
// `save-and-persistence` — "The load pipeline".
//
// THE WORLD IS 64 x 64 CELLS AND THE SAVE TOUCHES BOTH ENDS OF IT. 4096 cooked cells of four
// persistent rows each, 16 384 objects; the save destroys one object and damages another next to
// the player, and does the same in a cell sixty cells away. The load must stream the cells around
// the player with the deltas applied during their activation, resume play, and leave the far cell
// alone — its deltas waiting in the world overlay — until the player walks there, when the same
// streaming path brings it in already combined with them.
//
// The stages are observed, not assumed: each hook records how many entities the ECS world held when
// it ran, so "construct the session" provably precedes every publication and "restore participants"
// provably follows the initial cells.

#include <cy/test/test.h>

#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/attributes.h>
#include <cy/core/reflect/type_info.h>
#include <cy/ecs/world.h>
#include <cy/save/archive.h>
#include <cy/save/storage.h>
#include <cy/world/cell.h>
#include <cy/world/coordinates.h>
#include <cy/world/overlay.h>
#include <cy/world/partition.h>
#include <cy/world/persistence/load_pipeline.h>
#include <cy/world/persistence/save_translation.h>
#include <cy/world/streaming.h>

#include <cstddef>

namespace {

using namespace cy;

[[nodiscard]] Allocator& memory() noexcept {
    return system_allocator(MemoryDomain::World);
}

constexpr i32 kExtent = 64;
constexpr u32 kRows = 4;
constexpr f32 kCellSize = 100.0f;

/// The one persistent component every cooked row carries. Identifiers in the 9750s, clear of the
/// other world suites' ranges.
struct Structure {
    u32 material = 0;
    u32 integrity = 0;
};

/// A session fragment: what `construct_session` reads before any cell exists.
struct Session {
    u32 difficulty = 0;
};

/// A participant fragment: where the player stood, read by `begin_streaming` and restored last.
struct Player {
    u32 cell_x = 0;
    u32 cell_z = 0;
    u32 health = 0;
};

[[nodiscard]] reflect::FieldInfo persistent_u32(const char* name, u32 id, u32 offset) noexcept {
    reflect::FieldInfo field;
    field.name = name;
    field.id = reflect::FieldId(id);
    field.kind = reflect::FieldKind::U32;
    field.offset = offset;
    field.size = sizeof(u32);
    field.attributes.declared = reflect::AttributeKind::Persistence;
    field.attributes.persistence = reflect::PersistenceKind::PersistentState;
    return field;
}

template <class T, usize N>
[[nodiscard]] reflect::TypeInfo describe(const char* name, u32 id,
                                         const reflect::FieldInfo (&fields)[N]) noexcept {
    reflect::TypeInfo info;
    info.name = name;
    info.id = reflect::TypeId(id);
    info.size = static_cast<u32>(sizeof(T));
    info.alignment = static_cast<u32>(alignof(T));
    info.trivially_relocatable = true;
    info.fields = fields;
    info.field_count = static_cast<u32>(N);
    return info;
}

[[nodiscard]] const reflect::TypeInfo& structure_type() noexcept {
    static const reflect::FieldInfo fields[] = {
        persistent_u32("material", 1, static_cast<u32>(offsetof(Structure, material))),
        persistent_u32("integrity", 2, static_cast<u32>(offsetof(Structure, integrity))),
    };
    static const reflect::TypeInfo info =
        describe<Structure>("cy::world::test::LoadStructure", 9751, fields);
    return info;
}

[[nodiscard]] const reflect::TypeInfo& session_type() noexcept {
    static const reflect::FieldInfo fields[] = {
        persistent_u32("difficulty", 1, static_cast<u32>(offsetof(Session, difficulty))),
    };
    static const reflect::TypeInfo info =
        describe<Session>("cy::world::test::LoadSession", 9752, fields);
    return info;
}

[[nodiscard]] const reflect::TypeInfo& player_type() noexcept {
    static const reflect::FieldInfo fields[] = {
        persistent_u32("cell_x", 1, static_cast<u32>(offsetof(Player, cell_x))),
        persistent_u32("cell_z", 2, static_cast<u32>(offsetof(Player, cell_z))),
        persistent_u32("health", 3, static_cast<u32>(offsetof(Player, health))),
    };
    static const reflect::TypeInfo info =
        describe<Player>("cy::world::test::LoadPlayer", 9753, fields);
    return info;
}

[[nodiscard]] world::PartitionConfig grid_config() noexcept {
    return world::uniform_grid_config(kCellSize);
}

[[nodiscard]] world::CellCoord coord_of(i32 x, i32 z) noexcept {
    return world::CellCoord{x, 0, z, 0};
}

/// The persistent identity of row `row` of cell (x, z). Unique world-wide, never zero.
[[nodiscard]] world::PersistentId row_id(i32 x, i32 z, u32 row) noexcept {
    return world::PersistentId{(static_cast<u64>((x * kExtent) + z) * 16U) + row + 1U};
}

[[nodiscard]] world::WorldPosition centre_of(i32 x, i32 z) noexcept {
    const f64 half = static_cast<f64>(kCellSize) / 2.0;
    return world::from_absolute(grid_config(),
                                world::WorldVec3d{(x * static_cast<f64>(kCellSize)) + half, half,
                                                  (z * static_cast<f64>(kCellSize)) + half},
                                0);
}

/// One cooked cell: `kRows` structures, row `r` of material `r + 1` at full integrity.
[[nodiscard]] world::CookedCell cook(const world::Partitioner& grid, ecs::ComponentTypeId structure,
                                     i32 x, i32 z) noexcept {
    world::CellBuilder builder(memory(), grid.id_of(coord_of(x, z)), coord_of(x, z));
    const ecs::ComponentTypeId components[] = {structure};
    for (u32 row = 0; row < kRows; ++row) {
        const Structure value{row + 1U, 100U};
        const void* values[] = {&value};
        const u32 sizes[] = {static_cast<u32>(sizeof(Structure))};
        (void)builder.add_entity(row_id(x, z, row), world::kDefaultLayer, components, values,
                                 sizes);
    }
    world::CellPayload payload;
    payload.channel = world::Channel::Geometry;
    payload.size_bytes = 1024;
    (void)builder.add_payload(payload);
    return builder.finish();
}

[[nodiscard]] world::StreamingBudget budget() noexcept {
    world::StreamingBudget out;
    out.io_bytes_per_tick = 1ULL << 30;
    out.entity_memory_bytes = 1ULL << 30;
    out.activation_time_per_tick = 1'000'000'000;
    return out;
}

template <class T>
[[nodiscard]] Span<const u8> bytes_of(const T& value) noexcept {
    return Span<const u8>{reinterpret_cast<const u8*>(&value), sizeof(T)};
}

/// A world: its ECS, its grid and every cooked cell added to streaming.
struct World {
    ecs::World ecs{memory()};
    ecs::ComponentTypeId structure = ecs::kInvalidComponent;
    world::HierarchicalGrid grid{grid_config()};
    world::WorldStreaming streaming{memory(), grid, ecs};
    world::PersistenceOverlay overlay{memory()};

    World() {
        CY_REQUIRE(ecs.initialize().has_value());
        structure = *ecs.components().register_reflected(structure_type());
        for (i32 x = 0; x < kExtent; ++x) {
            for (i32 z = 0; z < kExtent; ++z) {
                CY_REQUIRE(streaming.add_cell(cook(grid, structure, x, z)).has_value());
            }
        }
    }

    [[nodiscard]] world::SaveTranslation translation() const noexcept {
        world::SaveTranslation out;
        out.components = &ecs.components();
        return out;
    }

    [[nodiscard]] world::CellId cell(i32 x, i32 z) const noexcept {
        return grid.id_of(coord_of(x, z));
    }

    /// The structure an object has in the ECS world now, or null when it is not published.
    [[nodiscard]] const Structure* structure_of(i32 x, i32 z, world::PersistentId id) const {
        const world::CellActivation* activation = streaming.activation_of(cell(x, z));
        if (activation == nullptr || !activation->published()) {
            return nullptr;
        }
        const Span<const world::PersistentId> ids = activation->persistent_ids();
        for (usize index = 0; index < ids.size(); ++index) {
            if (ids[index] == id) {
                return ecs.get<Structure>(activation->entities()[index], structure);
            }
        }
        return nullptr;
    }
};

constexpr i32 kFar = 60;

/// Play that happened before the save: what the loaded world must show.
void play(World& source, save::Overlay& out) {
    // Next to the player: row 0 of (0,0) destroyed, row 1 of (1,0) damaged.
    CY_REQUIRE(source.overlay.record_removed(source.cell(0, 0), row_id(0, 0, 0)).has_value());
    CY_REQUIRE(source.overlay
                   .record_component(source.cell(1, 0), row_id(1, 0, 1), source.structure,
                                     bytes_of(Structure{9, 12}))
                   .has_value());
    // Sixty cells away: the same again.
    CY_REQUIRE(
        source.overlay.record_removed(source.cell(kFar, kFar), row_id(kFar, kFar, 2)).has_value());
    CY_REQUIRE(source.overlay
                   .record_component(source.cell(kFar, kFar), row_id(kFar, kFar, 3),
                                     source.structure, bytes_of(Structure{7, 33}))
                   .has_value());
    CY_REQUIRE(world::to_save_overlay(source.overlay, source.translation(), out).has_value());
    const Session session{3};
    CY_REQUIRE(out.record_fragment(save::Scope::Session, session_type(), &session, 1).has_value());
    const Player player{0, 0, 71};
    CY_REQUIRE(
        out.record_fragment(save::Scope::Participant, player_type(), &player, 1).has_value());
    out.set_simulation_point(4242);
}

/// The game side of the load: what each hook saw.
struct Game {
    World* world = nullptr;
    world::SourceId source = world::kInvalidSource;
    u32 difficulty = 0;
    u32 health = 0;
    u32 entities_at_session = 0xFFFF'FFFFU;
    u32 entities_at_participants = 0;
    bool world_scope_at_session = true;
};

template <class T>
[[nodiscard]] Status read_fragment(const save::Overlay& saved, save::Scope scope,
                                   const reflect::TypeInfo& type, T& out) noexcept {
    const save::Fragment* fragment = saved.find_fragment(scope, type.id);
    if (fragment == nullptr) {
        return fail(ErrorCode::NotFound, "the save holds no such fragment");
    }
    reflect::FieldIndex fields;
    if (Status built = fields.build(type); !built) {
        return built;
    }
    return serialize::record_to_object(fragment->record, fields, &out);
}

Status construct_session(void* user, const save::Overlay& scopes) noexcept {
    auto& game = *static_cast<Game*>(user);
    game.entities_at_session = game.world->ecs.entity_count();
    game.world_scope_at_session = scopes.region_count() != 0;
    Session session;
    if (Status read = read_fragment(scopes, save::Scope::Session, session_type(), session); !read) {
        return read;
    }
    game.difficulty = session.difficulty;
    return ok();
}

Status begin_streaming(void* user, world::WorldStreaming& streaming) noexcept {
    auto& game = *static_cast<Game*>(user);
    world::StreamingSource player;
    player.position = centre_of(0, 0);
    player.radius = 150.0f;
    player.activates = true;
    player.klass = world::RequestClass::Gameplay;
    Expected<world::SourceId, Error> added = streaming.sources().add(player);
    if (!added) {
        return make_unexpected(added.error());
    }
    game.source = *added;
    return ok();
}

Status restore_participants(void* user, const save::Overlay& saved) noexcept {
    auto& game = *static_cast<Game*>(user);
    game.entities_at_participants = game.world->ecs.entity_count();
    Player player;
    if (Status read = read_fragment(saved, save::Scope::Participant, player_type(), player);
        !read) {
        return read;
    }
    game.health = player.health;
    return ok();
}

}  // namespace

CY_TEST_CASE("a save loads into a large world by streaming, with deltas applied on activation") {
    save::MemoryBackend store(memory());
    save::SaveArchive archive(memory());
    CY_REQUIRE(archive.open(store).has_value());
    {
        World before;
        save::Overlay saved(memory());
        play(before, saved);
        save::SaveIdentity identity;
        identity.build_id = "load-pipeline-test";
        CY_REQUIRE(archive.commit(saved, identity).has_value());
    }

    World after;
    Game game;
    game.world = &after;
    world::LoadRequest request;
    request.archive = &archive;
    request.translation = after.translation();
    request.streaming = &after.streaming;
    request.overlay = &after.overlay;
    request.budget = budget();
    world::LoadHooks hooks;
    hooks.user = &game;
    hooks.construct_session = construct_session;
    hooks.begin_streaming = begin_streaming;
    hooks.restore_participants = restore_participants;

    world::SaveLoader loader(memory());
    CY_REQUIRE(loader.run(request, hooks).has_value());
    const world::LoadSummary& summary = loader.summary();

    // The specification's order, every stage, once.
    const world::LoadStage expected[] = {
        world::LoadStage::ReadManifest,
        world::LoadStage::ValidateCompatibility,
        world::LoadStage::LoadScopes,
        world::LoadStage::ConstructSession,
        world::LoadStage::LoadWorldIndex,
        world::LoadStage::BeginStreaming,
        world::LoadStage::StreamInitialCells,
        world::LoadStage::RestoreParticipants,
        world::LoadStage::Resumed,
    };
    CY_REQUIRE_EQ(summary.stage_count, static_cast<u32>(sizeof(expected) / sizeof(expected[0])));
    for (u32 index = 0; index < summary.stage_count; ++index) {
        CY_CHECK_EQ(static_cast<int>(summary.stages[index]), static_cast<int>(expected[index]));
    }
    CY_CHECK(loader.stage() == world::LoadStage::Resumed);

    // The session was built from its scopes before the world scope was read and before any entity
    // existed; participants were restored with the initial cells already in.
    CY_CHECK_EQ(game.entities_at_session, 0U);
    CY_CHECK_FALSE(game.world_scope_at_session);
    CY_CHECK_EQ(game.difficulty, 3U);
    CY_CHECK_GT(game.entities_at_participants, 0U);
    CY_CHECK_EQ(game.health, 71U);
    CY_CHECK_EQ(summary.save.generation, 1U);
    CY_CHECK_EQ(loader.saved().simulation_point(), 4242U);

    // Not the whole world: the cells the player's source needs, and nothing else.
    const u32 world_objects = static_cast<u32>(kExtent * kExtent) * kRows;
    CY_CHECK_GT(summary.cells_activated, 0U);
    CY_CHECK_LE(summary.cells_activated, 9U);
    CY_CHECK_EQ(summary.entities_published, after.ecs.entity_count());
    CY_CHECK_LT(summary.entities_published * 100U, world_objects);
    CY_CHECK(after.streaming.state_of(after.cell(kFar, kFar)) != world::CellState::Activated);

    // Deltas combined during activation: the destroyed row was never published, and the damaged
    // one came in damaged.
    CY_CHECK(after.structure_of(0, 0, row_id(0, 0, 0)) == nullptr);
    const Structure* intact = after.structure_of(0, 0, row_id(0, 0, 1));
    CY_REQUIRE(intact != nullptr);
    CY_CHECK_EQ(intact->material, 2U);
    const Structure* damaged = after.structure_of(1, 0, row_id(1, 0, 1));
    CY_REQUIRE(damaged != nullptr);
    CY_CHECK_EQ(damaged->material, 9U);
    CY_CHECK_EQ(damaged->integrity, 12U);

    // The far cell's deltas wait in the overlay, and the same streaming path applies them when the
    // player walks there.
    CY_CHECK(after.overlay.is_removed(after.cell(kFar, kFar), row_id(kFar, kFar, 2)));
    CY_REQUIRE(
        after.streaming.sources().move_to(game.source, centre_of(kFar, kFar), Vec3{}).has_value());
    for (u32 tick = 0; tick < 8; ++tick) {
        CY_REQUIRE(after.streaming.tick(budget()).has_value());
    }
    CY_REQUIRE(after.streaming.state_of(after.cell(kFar, kFar)) == world::CellState::Activated);
    CY_CHECK(after.structure_of(kFar, kFar, row_id(kFar, kFar, 2)) == nullptr);
    const Structure* far_damaged = after.structure_of(kFar, kFar, row_id(kFar, kFar, 3));
    CY_REQUIRE(far_damaged != nullptr);
    CY_CHECK_EQ(far_damaged->material, 7U);
    CY_CHECK_EQ(far_damaged->integrity, 33U);
    CY_CHECK(after.streaming.state_of(after.cell(0, 0)) != world::CellState::Activated);
}

CY_TEST_CASE("a load that fails names its stage and applies nothing to the world") {
    // A save from a build this policy refuses: stopped at ValidateCompatibility, before a chunk is
    // read, with the build named and the world overlay and the ECS world untouched.
    save::MemoryBackend store(memory());
    save::SaveArchive archive(memory());
    CY_REQUIRE(archive.open(store).has_value());
    {
        World before;
        save::Overlay saved(memory());
        play(before, saved);
        save::SaveIdentity identity;
        identity.build_id = "2.0.0+old";
        CY_REQUIRE(archive.commit(saved, identity).has_value());
    }

    World after;
    world::LoadRequest request;
    request.archive = &archive;
    request.policy.compatibility = save::Compatibility::SameMajorVersion;
    request.policy.build_id = "3.0.0+new";
    request.translation = after.translation();
    request.streaming = &after.streaming;
    request.overlay = &after.overlay;
    request.budget = budget();

    world::SaveLoader loader(memory());
    CY_CHECK_FALSE(loader.run(request, world::LoadHooks{}).has_value());
    CY_CHECK(loader.stage() == world::LoadStage::Failed);
    const world::LoadSummary& summary = loader.summary();
    CY_REQUIRE(summary.stage_count > 0U);
    CY_CHECK(summary.stages[summary.stage_count - 1] == world::LoadStage::ValidateCompatibility);
    CY_CHECK(summary.save.failure == save::LoadFailure::IncompatibleBuild);
    CY_CHECK_EQ(summary.save.chunks_read, 0U);
    CY_CHECK_EQ(after.overlay.cell_count(), 0U);
    CY_CHECK_EQ(after.ecs.entity_count(), 0U);
}
