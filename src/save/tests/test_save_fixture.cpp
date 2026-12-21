// SPDX-License-Identifier: MIT
// Save-as-fixture: a committed save, written by an older build against an older schema, loaded and
// played for a period. `save-and-persistence` — "Save performance and testing":
//
//     Testing SHALL include ... save-as-fixture tests that load a save and run for a period
//     verifying no migration errors and no performance regression.
//
// THE FIXTURE IS FROZEN, NOT REGENERATED. src/save/tests/data/play-campaign/ was written once by
// `write_play_fixture()` below, from a build that called itself 11.4.0 and wrote `Health` at schema
// version 1, with `revives` under the field identifier version 1 used. Unlike inspect-campaign it
// is NOT compared against its generator: a save a player already has on disk does not change when
// the engine does, and the claim under test is that this build still reads it. A container change
// that stops reading it fails here; one that merely writes different bytes does not.
//
// WHAT "NO PERFORMANCE REGRESSION" IS MEASURED IN. Writes and bytes, against the fixture's own
// manifest, not a wall clock: an autosave that changed N regions writes N objects, each no larger
// than the largest region chunk the fixture holds plus the growth of the records written into it.
// A clock threshold in a test is a flake; a write count is what the requirement is about, and an
// autosave that started rewriting unchanged regions breaks it by a factor of six.
//
// Regenerate (only for a deliberate new fixture, never to make this pass):
//   CY_SAVE_WRITE_PLAY_FIXTURE=<empty directory> ctest -R integration.save_fixture

#include <cy/save/archive.h>
#include <cy/save/storage.h>
#include <cy/test/test.h>

#include "fixtures.h"

#include <cstdlib>
#include <string_view>

using namespace cy;
using namespace cy::save;
using namespace cy::save::test;

namespace {

constexpr u32 kRegions = 64;
constexpr u32 kPerRegion = 4;
constexpr u32 kHealthRecords = kRegions * kPerRegion;
/// The identifier version 1 of `Health` wrote `revives` under.
constexpr u32 kOldRevives = 6;
/// The four regions the fixture's journal entry changed after its base. A journal entry carries its
/// whole region, so all of their records come back through it, at version 1 like the base.
constexpr u32 kJournalled = 4;
constexpr u32 kTicks = 600;
constexpr u32 kAutosaveEvery = 10;
constexpr u32 kCompactEvery = 200;

constexpr const char* kFixtureBuild = "11.4.0+play-fixture";
constexpr const char* kThisBuild = "11.5.0+play";

[[nodiscard]] RegionKey region_key(u32 region) noexcept {
    return RegionKey(0x0B00'0000'0000'0000ULL + region);
}

[[nodiscard]] PersistentId unit(u32 region, u32 index) noexcept {
    return entity((static_cast<u64>(region) << 8U) | index);
}

// --- The generator: what the older build wrote ---------------------------------------------------

Status record_v1(Overlay& overlay, u32 region, u32 index, u32 revives) noexcept {
    serialize::ValueRecord record(overlay.allocator());
    record.set_type(reflect::TypeId(kHealthTypeId));
    record.set_schema_version(1);
    if (Status set = record.set_scalar(reflect::FieldId(kOldRevives), serialize::WireType::U32,
                                       &revives, sizeof(revives));
        !set) {
        return set;
    }
    return overlay.record_component(region_key(region), unit(region, index),
                                    reflect::TypeId(kHealthTypeId), 1, record);
}

[[nodiscard]] u32 authored_revives(u32 region, u32 index) noexcept {
    return (region * kPerRegion) + index;
}

[[nodiscard]] u32 journalled_revives(u32 region) noexcept {
    return 500U + region;
}

Status write_play_fixture(SaveBackend& backend) noexcept {
    SaveArchive archive(test_allocator());
    if (Status opened = archive.open(backend); !opened) {
        return opened;
    }
    Overlay overlay(test_allocator());
    for (u32 region = 0; region < kRegions; ++region) {
        for (u32 index = 0; index < kPerRegion; ++index) {
            if (Status recorded =
                    record_v1(overlay, region, index, authored_revives(region, index));
                !recorded) {
                return recorded;
            }
        }
    }
    if (Status destroyed = overlay.destroy_entity(region_key(0), unit(0, 99)); !destroyed) {
        return destroyed;
    }
    Settings settings;
    settings.language = 3;
    if (Status recorded = overlay.record_fragment(Scope::Profile, settings_type(), &settings, 1);
        !recorded) {
        return recorded;
    }
    overlay.set_simulation_point(9000);
    SaveIdentity identity;
    identity.build_id = kFixtureBuild;
    identity.project = AssetId(0xF1, 1);
    if (Expected<u32, Error> committed = archive.commit(overlay, identity); !committed) {
        return make_unexpected(committed.error());
    }
    overlay.clear_dirty();
    for (u32 region = 0; region < kJournalled; ++region) {
        if (Status recorded = record_v1(overlay, region * 16U, 1, journalled_revives(region * 16U));
            !recorded) {
            return recorded;
        }
    }
    return archive.append_journal(overlay);
}

// --- This build ----------------------------------------------------------------------------------

Status rename_revives(serialize::ValueRecord& record, void* context) noexcept {
    (void)context;
    return record.retarget(reflect::FieldId(kOldRevives), reflect::FieldId(kHealthRevives));
}

Status this_builds_schemas(serialize::SchemaRegistry& schemas) noexcept {
    if (Status declared = schemas.declare(reflect::TypeId(kHealthTypeId), 2); !declared) {
        return declared;
    }
    serialize::Migration step;
    step.type = reflect::TypeId(kHealthTypeId);
    step.from_version = 1;
    step.to_version = 2;
    step.kind = serialize::MigrationClass::Automatic;
    step.name = "health.revives-renamed";
    step.apply = rename_revives;
    return schemas.add_migration(step);
}

[[nodiscard]] u32 revives_of(const Overlay& overlay, u32 region, u32 index) noexcept {
    const ComponentDelta* delta = overlay.find_component(region_key(region), unit(region, index),
                                                         reflect::TypeId(kHealthTypeId));
    u32 value = 0xFFFF'FFFFU;
    if (delta != nullptr) {
        const Span<const u8> bytes = delta->record.bytes(reflect::FieldId(kHealthRevives));
        (void)serialize::decode_scalar(serialize::WireType::U32, bytes.data(),
                                       static_cast<u32>(bytes.size()), &value);
    }
    return value;
}

/// The committed directory, copied object by object into memory so writes can be counted and the
/// committed files are never touched.
Status copy_fixture(MemoryBackend& out) noexcept {
    FilesystemBackend committed;
    if (Expected<usize, Error> opened = committed.open(CY_SAVE_FIXTURE_DIR "/play-campaign");
        !opened) {
        return make_unexpected(opened.error());
    }
    struct Copy {
        const SaveBackend* from = nullptr;
        MemoryBackend* to = nullptr;
        Status status = ok();
    };
    Copy copy{&committed, &out};
    const auto visit = [](void* user, std::string_view key) noexcept {
        auto& state = *static_cast<Copy*>(user);
        Array<u8> bytes(test_allocator());
        state.status = state.from->read(key, bytes);
        state.status = state.status ? state.to->write(key, bytes.span()) : state.status;
        return state.status.has_value();
    };
    if (Status listed = committed.list("", visit, &copy); !listed) {
        return listed;
    }
    return copy.status;
}

/// What the game holds: the value it believes each unit has, to compare every reload against.
struct Shadow {
    u32 revives[kRegions][kPerRegion] = {};
};

void expect_matches(const Overlay& loaded, const Shadow& shadow) {
    u32 mismatches = 0;
    for (u32 region = 0; region < kRegions; ++region) {
        for (u32 index = 0; index < kPerRegion; ++index) {
            mismatches +=
                revives_of(loaded, region, index) == shadow.revives[region][index] ? 0U : 1U;
        }
    }
    CY_CHECK_EQ(mismatches, 0U);
}

[[nodiscard]] LoadPolicy play_policy(const serialize::SchemaRegistry& schemas) noexcept {
    LoadPolicy policy;
    policy.compatibility = Compatibility::Migratable;
    policy.build_id = kThisBuild;
    policy.schemas = &schemas;
    return policy;
}

/// The largest region chunk the fixture's manifest names: the unit an autosave's bytes are
/// measured in.
[[nodiscard]] u32 largest_region_chunk(SaveArchive& archive) {
    Manifest manifest(test_allocator());
    LoadReport report;
    CY_REQUIRE(archive.read_manifest(1, manifest, report).has_value());
    u32 largest = 0;
    for (const ChunkRef& chunk : manifest.chunks) {
        largest = chunk.scope == Scope::World && chunk.size > largest ? chunk.size : largest;
    }
    return largest;
}

}  // namespace

CY_TEST_CASE("a committed save from an older build loads, migrates, and plays for 600 ticks") {
    const char* regenerate = std::getenv("CY_SAVE_WRITE_PLAY_FIXTURE");
    if (regenerate != nullptr && regenerate[0] != '\0') {
        FilesystemBackend target;
        CY_REQUIRE(target.open(regenerate).has_value());
        CY_REQUIRE(write_play_fixture(target).has_value());
    }

    MemoryBackend store(test_allocator());
    CY_REQUIRE(copy_fixture(store).has_value());
    SaveArchive archive(test_allocator());
    CY_REQUIRE(archive.open(store).has_value());
    serialize::SchemaRegistry schemas(test_allocator());
    CY_REQUIRE(this_builds_schemas(schemas).has_value());
    const LoadPolicy policy = play_policy(schemas);

    // Load: every record the older build wrote is carried to version 2 on the way in.
    Overlay live(test_allocator());
    LoadReport loaded;
    CY_REQUIRE(archive.load(policy, live, loaded).has_value());
    CY_CHECK(loaded.failure == LoadFailure::None);
    CY_CHECK_EQ(loaded.generation, 1U);
    CY_CHECK_EQ(loaded.records_migrated, kHealthRecords + (kJournalled * kPerRegion));
    CY_CHECK_EQ(live.simulation_point(), 9000U);
    CY_CHECK(live.find_fragment(Scope::Profile, reflect::TypeId(kSettingsTypeId)) != nullptr);
    CY_CHECK(live.find_entry(region_key(0), unit(0, 99))->kind == EntryKind::Tombstone);

    Shadow shadow;
    for (u32 region = 0; region < kRegions; ++region) {
        for (u32 index = 0; index < kPerRegion; ++index) {
            shadow.revives[region][index] = (index == 1 && region % 16U == 0)
                                                ? journalled_revives(region)
                                                : authored_revives(region, index);
        }
    }
    expect_matches(live, shadow);
    live.clear_dirty();

    // Play. One unit changes per tick, an autosave appends every ten ticks, and every two hundred
    // the journal is compacted into a new generation and the whole save is reloaded and compared.
    const u32 chunk_budget = largest_region_chunk(archive) + 64U;
    u32 autosaves = 0;
    u32 worst_writes = 0;
    u64 worst_bytes = 0;
    u32 migration_failures = 0;
    for (u32 tick = 1; tick <= kTicks; ++tick) {
        const u32 region = (tick * 7U) % kRegions;
        const u32 index = tick % kPerRegion;
        Health health;
        health.revives = 1000U + tick;
        CY_REQUIRE(live.record_component(region_key(region), unit(region, index), health_type(),
                                         &health, 2)
                       .has_value());
        shadow.revives[region][index] = health.revives;
        live.set_simulation_point(9000U + tick);

        if (tick % kAutosaveEvery == 0) {
            const u32 dirty = static_cast<u32>(live.dirty_region_count());
            const u32 writes_before = store.writes();
            const u64 bytes_before = store.total_bytes();
            CY_REQUIRE(archive.append_journal(live).has_value());
            live.clear_dirty();
            const u32 writes = store.writes() - writes_before;
            const u64 bytes = store.total_bytes() - bytes_before;
            CY_CHECK_EQ(writes, dirty);
            CY_CHECK_LE(bytes, static_cast<u64>(dirty) * chunk_budget);
            worst_writes = writes > worst_writes ? writes : worst_writes;
            worst_bytes = bytes > worst_bytes ? bytes : worst_bytes;
            ++autosaves;
        }
        if (tick % kCompactEvery == 0) {
            SaveIdentity identity;
            identity.build_id = kThisBuild;
            identity.project = AssetId(0xF1, 1);
            CY_REQUIRE(archive.compact(identity).has_value());
            Overlay reloaded(test_allocator());
            LoadReport report;
            CY_REQUIRE(archive.load(policy, reloaded, report).has_value());
            migration_failures += report.failure == LoadFailure::MigrationFailed ? 1U : 0U;
            expect_matches(reloaded, shadow);
            CY_CHECK_EQ(reloaded.simulation_point(), 9000U + tick);
        }
    }
    CY_CHECK_EQ(autosaves, kTicks / kAutosaveEvery);
    CY_CHECK_EQ(migration_failures, 0U);
    // Ten ticks change at most ten regions; no autosave ever wrote the world.
    CY_CHECK_LE(worst_writes, kAutosaveEvery);
    CY_CHECK_LE(worst_bytes, static_cast<u64>(kAutosaveEvery) * chunk_budget);

    // The generations retained are the policy's, and the newest still says it came from here.
    Array<u32> generations(test_allocator());
    CY_REQUIRE(archive.generations(generations).has_value());
    CY_CHECK_LE(generations.size(), 3U);
    Overlay final_state(test_allocator());
    LoadReport final_report;
    CY_REQUIRE(archive.load(policy, final_state, final_report).has_value());
    CY_CHECK_EQ(final_report.generation, 1U + (kTicks / kCompactEvery));
    expect_matches(final_state, shadow);
}
