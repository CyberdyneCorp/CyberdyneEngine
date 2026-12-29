// Flow fields: one field for many agents, incremental regeneration, reference counting and
// determinism. M8.b task 6.2.
//
// INTEGRATION, and deliberately: the determinism case integrates a Dijkstra field over a hundred
// and twenty-eight cells TWICE and compares every cell of the two, and the cache case builds three
// fields. The subject is the integration, so making it fit the unit tier's millisecond would mean
// measuring something else. Hard rule 7 of this milestone's brief.

#include <cy/core/memory/system_allocator.h>
#include <cy/navigation/components.h>
#include <cy/navigation/crowd.h>
#include <cy/navigation/flow_field.h>
#include <cy/navigation/group_move.h>
#include <cy/test/test.h>

#include <cmath>
#include <random>
#include <vector>

#include "nav_fixture.h"

using namespace cy;
using namespace cy::navigation;
using cy::navigation::testing::cpu_millis;

namespace {

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::World);
}

[[nodiscard]] FlowFieldParams params() noexcept {
    FlowFieldParams p;
    p.region = Aabb{Vec3{0.0F, -1.0F, 0.0F}, Vec3{16.0F, 1.0F, 8.0F}};
    p.cell_size = 1.0F;
    p.sample_height = 2.0F;
    return p;
}

[[nodiscard]] NavMesh two_tile_mesh() noexcept {
    NavMesh mesh(allocator(), Name::intern("test.nav"), 8.0F);
    const Expected<TileChange, Error> first =
        mesh.add_tile(testing::grid_tile(allocator(), TileCoord{0, 0, 0}, 8.0F, 8));
    CY_REQUIRE(first.has_value());
    const Expected<TileChange, Error> second =
        mesh.add_tile(testing::grid_tile(allocator(), TileCoord{1, 0, 0}, 8.0F, 8));
    CY_REQUIRE(second.has_value());
    return mesh;
}

/// A square of `tiles` x `tiles` tiles, each `cells` quads a side, published into one mesh.
[[nodiscard]] NavMesh square_mesh(u32 tiles, f32 tile_size, u32 cells) noexcept {
    NavMesh mesh(allocator(), Name::intern("test.nav"), tile_size);
    for (u32 z = 0; z < tiles; ++z) {
        for (u32 x = 0; x < tiles; ++x) {
            const TileCoord coord{static_cast<i32>(x), static_cast<i32>(z), 0};
            CY_REQUIRE(mesh.add_tile(testing::grid_tile(allocator(), coord, tile_size, cells))
                           .has_value());
        }
    }
    return mesh;
}

/// Agent `index` of `count`, spread over a `side`-metre square in a lattice that avoids cell edges.
[[nodiscard]] Vec3 lattice_position(u32 index, u32 count, f32 side) noexcept {
    u32 columns = 1;
    while (columns * columns < count) {
        ++columns;
    }
    const f32 spacing = side / static_cast<f32>(columns);
    const u32 row = index / columns;
    return Vec3{(static_cast<f32>(index % columns) + 0.37F) * spacing, 0.0F,
                (static_cast<f32>(row) + 0.61F) * spacing};
}

}  // namespace

CY_TEST_CASE("twenty thousand agents ordered to one destination are guided by one field") {
    // `navigation` — "Many agents, one field": "WHEN 20,000 agents are ordered to the same
    // destination THEN one flow field SHALL guide them, rather than 20,000 individual path
    // queries". Four halves, each of which a different deletion turns red: the agents issue no
    // query, the cache hands every one of them the same field, the field actually carries each of
    // them to the destination, and the one field is MEASURED to cost less than the queries it
    // replaces would have.
    constexpr u32 kAgents = 20000;
    constexpr u32 kTiles = 4;
    constexpr f32 kTileSize = 16.0F;
    constexpr f32 kSide = static_cast<f32>(kTiles) * kTileSize;
    NavMesh mesh = square_mesh(kTiles, kTileSize, 16);
    const Vec3 destination{kSide - 2.5F, 0.0F, kSide - 2.5F};

    // 1. Twenty thousand field-following agents ordered to one place issue no path query at all.
    ecs::WorldConfig config;
    config.name = "navigation.fields";
    ecs::World world(allocator(), config);
    CY_REQUIRE(world.initialize().has_value());
    const Expected<NavComponents, Error> ids = NavComponents::register_all(world);
    CY_REQUIRE(ids.has_value());
    for (u32 index = 0; index < kAgents; ++index) {
        const ComponentTypeId components[1] = {ids->agent};
        const Expected<Entity, Error> entity = world.create({components, 1});
        CY_REQUIRE(entity.has_value());
        NavAgent agent;
        agent.position = lattice_position(index, kAgents, kSide);
        agent.target = destination;
        agent.follows_field = true;
        CY_REQUIRE(world.set(*entity, ids->agent, agent).has_value());
    }
    PathQueue queue(allocator(), mesh, 1);
    NavAgentReport report;
    CY_REQUIRE(update_agents(world, *ids, mesh, queue, 7, 30, report).has_value());
    CY_CHECK_EQ(report.agents, kAgents);
    CY_CHECK_EQ(report.repaths_issued, 0U);
    CY_CHECK_EQ(queue.pending(), 0U);

    // 2. Every one of them acquires the SAME field: one build, twenty thousand users.
    FlowFieldParams field_params;
    field_params.region = Aabb{Vec3{0.0F, -1.0F, 0.0F}, Vec3{kSide, 1.0F, kSide}};
    field_params.cell_size = 1.0F;
    field_params.sample_height = 2.0F;
    FlowFieldCache cache(allocator(), field_params);
    const f64 build_started = cpu_millis();
    const Expected<FlowField*, Error> shared = cache.acquire(mesh, destination);
    const f64 build_ms = cpu_millis() - build_started;
    CY_REQUIRE(shared.has_value());
    u32 same_field = 1;
    for (u32 index = 1; index < kAgents; ++index) {
        const Expected<FlowField*, Error> field = cache.acquire(mesh, destination);
        CY_REQUIRE(field.has_value());
        same_field += (*field == *shared) ? 1U : 0U;
    }
    CY_CHECK_EQ(same_field, kAgents);
    CY_CHECK_EQ(cache.size(), 1U);
    CY_CHECK_EQ((*shared)->users(), kAgents);
    const FlowField& field = **shared;

    // 3. The field carries every agent to the destination. Each walks the field's direction at
    // half a cell per step, which is the whole of its guidance — no agent holds a path.
    constexpr u32 kSteps = 280;
    constexpr f32 kStride = 0.5F;
    constexpr f32 kArrival = 1.5F;
    u32 arrived = 0;
    u64 agent_steps = 0;
    const f64 guide_started = cpu_millis();
    for (u32 index = 0; index < kAgents; ++index) {
        Vec3 position = lattice_position(index, kAgents, kSide);
        for (u32 step = 0; step < kSteps && distance(position, destination) > kArrival; ++step) {
            position += follow_field(field, position, kStride);
            ++agent_steps;
        }
        arrived += (distance(position, destination) <= kArrival) ? 1U : 0U;
    }
    const f64 guide_ms = cpu_millis() - guide_started;
    CY_CHECK_EQ(arrived, kAgents);

    // 4. AND IT IS CHEAPER THAN WHAT IT REPLACES, MEASURED. A sample of the individual queries the
    // field stands in for — A* and the funnel from an agent's own start — is timed and scaled to
    // twenty thousand. Running all twenty thousand would cost the tier's whole budget, and the
    // sample is spread over the same lattice so it is not the short end of the distribution.
    constexpr u32 kSampled = 64;
    PathCorridor corridor(allocator());
    Array<PathPoint> points(allocator());
    u32 found = 0;
    const f64 queries_started = cpu_millis();
    for (u32 sample = 0; sample < kSampled; ++sample) {
        const Vec3 start = lattice_position(sample * (kAgents / kSampled), kAgents, kSide);
        const PathResult result =
            find_path(mesh, start, destination, Vec3{1.0F, 2.0F, 1.0F}, PathFilter{}, corridor);
        found += result.found ? 1U : 0U;
        CY_REQUIRE(straighten(mesh, corridor, start, destination, points).has_value());
    }
    const f64 queries_ms = cpu_millis() - queries_started;
    CY_CHECK_EQ(found, kSampled);
    const f64 per_query_ms = queries_ms / static_cast<f64>(kSampled);
    const f64 replaced_ms = per_query_ms * static_cast<f64>(kAgents);
    const f64 step_ms = guide_ms / static_cast<f64>(agent_steps);
    const f64 field_ms = build_ms + (step_ms * static_cast<f64>(kAgents));
    CY_TEST_MESSAGE("one field for "
                    << kAgents << " agents: build " << build_ms << " ms, " << step_ms * 1000.0
                    << " us per agent-step of guidance; one A* + funnel " << per_query_ms
                    << " ms, so " << kAgents << " queries ~ " << replaced_ms << " ms");
    // THE BOUND: the field and one tick of guidance for every agent cost under a tenth of the
    // queries it replaces. Measured on this host at about a hundredth in Development, so the
    // threshold is a regression detector — a field that stopped being shared, or a build that
    // became per-agent, crosses it — rather than a benchmark of the machine. It is a RATIO of two
    // CPU times taken in the same process, so a slow host or an unoptimised build scales both.
    CY_CHECK_LT(field_ms * 10.0, replaced_ms);

    for (u32 index = 0; index < kAgents; ++index) {
        cache.release(*shared);
    }
    CY_CHECK_EQ(cache.collect(), 1U);
}

CY_TEST_CASE("a field points every navigable cell toward the destination") {
    NavMesh mesh = two_tile_mesh();
    FlowField field(allocator(), params());
    const Vec3 destination{15.0F, 0.0F, 4.0F};
    const Expected<FlowFieldUpdate, Error> built = field.build(mesh, {&destination, 1});
    CY_REQUIRE(built.has_value());
    CY_CHECK(built->full_rebuild);
    CY_CHECK_GT(built->cells_visited, 0U);
    CY_CHECK_EQ(field.mesh_version(), mesh.version());

    CY_CHECK(field.reachable_at(Vec3{1.0F, 0.0F, 4.0F}));
    const Vec3 near_start = field.direction_at(Vec3{1.0F, 0.0F, 4.0F});
    // Downhill in integrated cost is eastward, toward the destination.
    CY_CHECK_GT(near_start.x, 0.5F);
    CY_CHECK_GT(field.cost_at(Vec3{1.0F, 0.0F, 4.0F}), field.cost_at(Vec3{13.0F, 0.0F, 4.0F}));
}

CY_TEST_CASE("flow-field generation is deterministic") {
    NavMesh mesh = two_tile_mesh();
    const Vec3 destination{15.0F, 0.0F, 4.0F};

    FlowField first(allocator(), params());
    FlowField second(allocator(), params());
    CY_REQUIRE(first.build(mesh, {&destination, 1}).has_value());
    CY_REQUIRE(second.build(mesh, {&destination, 1}).has_value());

    for (u32 cell = 0; cell < first.cell_count(); ++cell) {
        const Vec3 centre = first.cell_centre(cell);
        CY_REQUIRE_EQ(first.cost_at(centre), second.cost_at(centre));
        CY_REQUIRE_EQ(first.direction_at(centre).x, second.direction_at(centre).x);
        CY_REQUIRE_EQ(first.direction_at(centre).z, second.direction_at(centre).z);
    }
}

CY_TEST_CASE("regeneration touches a fraction of the field") {
    NavMesh mesh = two_tile_mesh();
    FlowField field(allocator(), params());
    const Vec3 destination{15.0F, 0.0F, 4.0F};
    const Expected<FlowFieldUpdate, Error> built = field.build(mesh, {&destination, 1});
    CY_REQUIRE(built.has_value());

    Vec3 nearest;
    const PolyRef under =
        mesh.find_nearest(Vec3{8.0F, 0.0F, 2.0F}, Vec3{1.0F, 2.0F, 1.0F}, kAllAreas, nearest);
    CY_REQUIRE(under.valid());
    NavObstacleShape crate;
    crate.centre = nearest;
    crate.radius = 1.0F;
    crate.height = 2.0F;
    const Expected<ObstacleId, Error> id = mesh.add_obstacle(crate);
    CY_REQUIRE(id.has_value());

    const Aabb dirty{Vec3{6.0F, -1.0F, 0.0F}, Vec3{10.0F, 1.0F, 4.0F}};
    const Expected<FlowFieldUpdate, Error> patched = field.regenerate(mesh, dirty);
    CY_REQUIRE(patched.has_value());
    CY_CHECK_FALSE(patched->full_rebuild);
    // `navigation`: "the affected region of the field SHALL be regenerated incrementally rather
    // than the whole field recomputed" — a measurement, not a claim.
    CY_CHECK_LT(patched->cells_visited, built->cells_visited);
}

CY_TEST_CASE("a cache shares one field and releases it when the last user leaves") {
    NavMesh mesh = two_tile_mesh();
    FlowFieldCache cache(allocator(), params());

    const Expected<FlowField*, Error> first = cache.acquire(mesh, Vec3{15.0F, 0.0F, 4.0F});
    const Expected<FlowField*, Error> second = cache.acquire(mesh, Vec3{15.0F, 0.0F, 4.0F});
    CY_REQUIRE(first.has_value());
    CY_REQUIRE(second.has_value());
    // Twenty thousand agents ordered to one place share one field, not twenty thousand queries.
    CY_CHECK_EQ(*first, *second);
    CY_CHECK_EQ(cache.size(), 1U);
    CY_CHECK_EQ((*first)->users(), 2U);

    const Expected<FlowField*, Error> other = cache.acquire(mesh, Vec3{1.0F, 0.0F, 1.0F});
    CY_REQUIRE(other.has_value());
    CY_CHECK_EQ(cache.size(), 2U);

    cache.release(*first);
    cache.release(*second);
    CY_CHECK_EQ(cache.collect(), 1U);
    CY_CHECK_EQ(cache.size(), 1U);
}

CY_TEST_CASE("a field over cell centres never steps between two cells that touch at a corner") {
    // The two halves of the mesh meet at one point, which nothing with a width can walk through.
    NavTileData tile = testing::grid_tile(allocator(), TileCoord{0, 0, 0}, 8.0F, 8);
    Array<NavPoly> kept(allocator());
    for (u32 index = 0; index < tile.polys().size(); ++index) {
        const u32 row = index / 8U;
        const u32 column = index % 8U;
        if ((row < 4U) == (column < 4U)) {
            CY_REQUIRE(kept.push_back(tile.polys()[index]).has_value());
        }
    }
    tile.polys() = std::move(kept);
    tile.finalise();
    NavMesh mesh(allocator(), Name::intern("test.nav"), 8.0F);
    CY_REQUIRE(mesh.add_tile(std::move(tile)).has_value());

    FlowFieldParams centres = params();
    centres.region.max.x = 8.0F;
    centres.centres_only = true;
    FlowField field(allocator(), centres);
    const Vec3 target{6.5F, 0.0F, 6.5F};
    CY_REQUIRE(field.build(mesh, {&target, 1}).has_value());
    CY_CHECK(field.reachable_at(Vec3{4.5F, 0.0F, 4.5F}));
    CY_CHECK(!field.reachable_at(Vec3{3.5F, 0.0F, 3.5F}));
    CY_CHECK(!field.clear_line(Vec3{4.5F, 0.0F, 4.5F}, Vec3{3.5F, 0.0F, 3.5F}));
    CY_CHECK(field.clear_line(Vec3{4.5F, 0.0F, 7.2F}, Vec3{7.9F, 0.0F, 4.1F}));
}

CY_TEST_CASE("a group's slots are near the target, apart, and each taken once") {
    const NavMesh mesh = two_tile_mesh();
    FlowFieldParams centres = params();
    centres.centres_only = true;
    FlowField field(allocator(), centres);
    const Vec3 target{12.5F, 0.0F, 4.5F};
    CY_REQUIRE(field.build(mesh, {&target, 1}).has_value());
    Array<Vec3> slots(allocator());
    CY_REQUIRE(group_slots(field, target, 1.0F, 20, slots).has_value());
    CY_REQUIRE(slots.size() == 20U);
    Array<Vec3> members(allocator());
    for (u32 index = 0; index < 20U; ++index) {
        CY_CHECK(field.reachable_at(slots[index]));
        for (u32 other = 0; other < index; ++other) {
            CY_CHECK_GE(length(slots[index] - slots[other]), 0.99F);
        }
        const u32 row = index / 4U;
        CY_REQUIRE(members
                       .push_back(Vec3{0.5F + static_cast<f32>(index % 4U), 0.0F,
                                       0.5F + static_cast<f32>(row)})
                       .has_value());
    }
    Array<u32> taken(allocator());
    CY_REQUIRE(assign_slots(members.span(), slots.span(), target, taken).has_value());
    u32 seen = 0;
    for (const u32 slot : taken) {
        seen |= 1U << slot;
    }
    CY_CHECK_EQ(seen, (1U << 20U) - 1U);
}

// --- A little at a time --------------------------------------------------------------------------

namespace {

[[nodiscard]] FlowFieldParams centred(f32 side) noexcept {
    FlowFieldParams p;
    p.region = Aabb{Vec3{0.0F, -1.0F, 0.0F}, Vec3{side, 1.0F, side}};
    p.cell_size = 0.5F;
    p.sample_height = 2.0F;
    p.centres_only = true;
    return p;
}

/// Cells of which `field` does not say what `whole` says.
[[nodiscard]] u32 differing(const FlowField& field, const FlowField& whole) noexcept {
    u32 differ = 0;
    for (u32 cell = 0; cell < whole.cell_count(); ++cell) {
        const Vec3 at = whole.cell_centre(cell);
        const bool same =
            field.reachable_at(at) == whole.reachable_at(at) &&
            (!whole.reachable_at(at) || std::fabs(field.cost_at(at) - whole.cost_at(at)) < 0.01F);
        differ += same ? 0U : 1U;
    }
    return differ;
}

[[nodiscard]] FlowField built(const NavMesh& mesh, const FlowFieldParams& params,
                              Vec3 destination) noexcept {
    FlowField field(allocator(), params);
    CY_REQUIRE(field.build(mesh, {&destination, 1}).has_value());
    return field;
}

[[nodiscard]] FlowGround ground_of(const NavMesh& mesh, const FlowFieldParams& params,
                                   u32 at_once) noexcept {
    FlowGround ground(allocator(), params);
    while (!ground.complete()) {
        CY_REQUIRE(ground.advance(mesh, at_once).has_value());
    }
    return ground;
}

/// A house of `size` by `size` whose corner is at `x`, `z`.
[[nodiscard]] NavObstacleShape house_at(f32 x, f32 z, f32 size) noexcept {
    NavObstacleShape shape;
    shape.bounds = Aabb{Vec3{x, -1.0F, z}, Vec3{x + size, 2.0F, z + size}};
    return shape;
}

}  // namespace

CY_TEST_CASE("a field searched a little at a time is the field searched at once") {
    NavMesh mesh = square_mesh(2, 8.0F, 16);
    CY_REQUIRE(mesh.add_obstacle(house_at(6.0F, 0.0F, 7.0F)).has_value());
    const Vec3 destination{14.25F, 0.0F, 2.25F};
    const FlowField whole = built(mesh, centred(16.0F), destination);

    const FlowGround ground = ground_of(mesh, centred(16.0F), 1);
    FlowField field(allocator(), centred(16.0F));
    CY_REQUIRE(field.begin(ground, {&destination, 1}).has_value());
    const Vec3 near{12.25F, 0.0F, 14.25F};
    CY_CHECK_FALSE(field.covers(near));
    while (!field.covers(near)) {
        const Expected<u32, Error> searched = field.advance(37, &near);
        CY_REQUIRE(searched.has_value());
        CY_REQUIRE(*searched <= 37U);
    }
    // As far as it has come it says what it will say at the end, and nothing of the rest.
    CY_CHECK_FALSE(field.complete());
    CY_CHECK_EQ(field.cost_at(near), whole.cost_at(near));
    CY_CHECK_FALSE(field.reachable_at(Vec3{0.25F, 0.0F, 0.25F}));
    while (!field.complete()) {
        CY_REQUIRE(field.advance(37).has_value());
    }
    for (u32 cell = 0; cell < whole.cell_count(); ++cell) {
        const Vec3 at = whole.cell_centre(cell);
        CY_REQUIRE_EQ(field.cost_at(at), whole.cost_at(at));
        CY_REQUIRE(field.direction_at(at) == whole.direction_at(at));
    }
}

CY_TEST_CASE("a field that follows a change blocks it at once and is right when it has searched") {
    NavMesh mesh = square_mesh(2, 8.0F, 16);
    const FlowFieldParams params = centred(16.0F);
    const Vec3 destination{14.25F, 0.0F, 8.25F};
    FlowGround ground = ground_of(mesh, params, 1000);
    FlowField field(allocator(), params);
    CY_REQUIRE(field.begin(ground, {&destination, 1}).has_value());
    CY_REQUIRE(field.advance(100'000).has_value());
    const Vec3 beyond{4.25F, 0.0F, 8.25F};
    const f32 straight = field.cost_at(beyond);

    CY_REQUIRE(mesh.add_obstacle(house_at(7.0F, 5.0F, 6.0F)).has_value());
    const Aabb dirty = mesh.changed_since(ground.mesh_version());
    CY_REQUIRE(ground.follow(mesh, dirty).has_value());
    CY_REQUIRE(field.follow(ground, dirty).has_value());
    // Nobody walks into it, and those beyond it still have a way while one round it is searched.
    CY_CHECK_FALSE(field.reachable_at(Vec3{8.25F, 0.0F, 8.25F}));
    CY_CHECK_FALSE(field.clear_line(destination, beyond));
    CY_CHECK_EQ(field.cost_at(beyond), straight);
    CY_CHECK(field.replacing());
    CY_CHECK_FALSE(field.covers(beyond));
    while (!field.complete()) {
        CY_REQUIRE(field.advance(50).has_value());
        CY_CHECK_EQ(field.cost_at(beyond), straight);
    }
    field.take();
    CY_CHECK_GT(field.cost_at(beyond), straight + 1.0F);
    CY_CHECK_EQ(differing(field, built(mesh, params, destination)), 0U);
}

CY_TEST_CASE("a field is right after whatever comes and goes, however far its search was") {
    NavMesh mesh = square_mesh(2, 8.0F, 16);
    const FlowFieldParams params = centred(16.0F);
    const Vec3 destination{3.25F, 0.0F, 8.25F};
    FlowGround ground = ground_of(mesh, params, 1000);
    FlowField field(allocator(), params);
    CY_REQUIRE(field.begin(ground, {&destination, 1}).has_value());
    std::minstd_rand random(7);  // NOLINT(bugprone-random-generator-seed)
    const auto pick = [&random](u32 count) { return static_cast<u32>(random() % count); };
    std::vector<ObstacleId> houses;
    for (u32 step = 0; step < 40U; ++step) {
        if (houses.size() > 3U || (!houses.empty() && pick(3) == 0U)) {
            const u32 gone = pick(static_cast<u32>(houses.size()));
            CY_REQUIRE(mesh.remove_obstacle(houses[gone]).has_value());
            houses.erase(houses.begin() + gone);
        } else {
            const auto placed =
                mesh.add_obstacle(house_at(static_cast<f32>(pick(13)), static_cast<f32>(pick(13)),
                                           1.0F + static_cast<f32>(pick(4))));
            CY_REQUIRE(placed.has_value());
            houses.push_back(*placed);
        }
        const Aabb dirty = mesh.changed_since(ground.mesh_version());
        CY_REQUIRE(ground.follow(mesh, dirty).has_value());
        CY_REQUIRE(field.follow(ground, dirty).has_value());
        // Now and then to the end, and otherwise the next change finds it on its way.
        CY_REQUIRE(field.advance(pick(4) == 0U ? 100'000U : pick(700)).has_value());
        if (field.complete()) {
            field.take();
            CY_REQUIRE_EQ(differing(field, built(mesh, params, destination)), 0U);
        }
    }
}
