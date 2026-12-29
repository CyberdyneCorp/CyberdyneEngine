// SPDX-License-Identifier: MIT
// integration.game_backend_navigation — `NavigationAdapter` against a real navigation mesh, path
// queue and crowd, through the ABI table. `add-swift-game-api`, task 2.3.
//
// The unit suite (src/abi/tests/test_game_navigation.cpp) proves the thunks; this proves the
// adapter's determinism claims — a synchronous path is the same bytes twice, an asynchronous one
// completes on the same tick on two runs, the order a tick's scripts issue moves in cannot change
// where agents end up — and the agent lifecycle: COMPUTING, FOLLOWING, then ARRIVED with the event
// flag for exactly one tick; stop is IDLE; the first configure is structural.

#include <cy/abi/cy_abi.h>
#include <cy/abi/errors.h>
#include <cy/abi/game/services.h>
#include <cy/abi/host.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/ecs/world.h>
#include <cy/game_backend/navigation_backend.h>
#include <cy/navigation/components.h>
#include <cy/navigation/flow_field.h>
#include <cy/navigation/navmesh.h>
#include <cy/navigation/query.h>
#include <cy/test/quiet_host.h>
#include <cy/test/test.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <span>
#include <vector>

namespace {

using namespace cy;
using namespace cy::navigation;

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::World);
}

const CyInterface& table() noexcept {
    const CyInterface* iface = cy_get_interface(CY_ABI_MAJOR, CY_ABI_MINOR);
    CY_REQUIRE(iface != nullptr);
    return *iface;
}

/// Bit-for-bit equality. The determinism claims are about bytes, not values within a tolerance,
/// so this compares object representations on purpose.
bool same_bytes(const void* a, const void* b, std::size_t size) noexcept {
    return std::memcmp(a, b, size) == 0;
}

constexpr f32 kTileSize = 16.0F;
constexpr u32 kCells = 8;
constexpr u32 kLatency = 3;
constexpr f32 kDelta = 1.0F / 60.0F;

/// One flat tile of `cells` x `cells` quads, wound counter-clockwise from above so the internal
/// edges match. The same construction as src/navigation/tests/nav_fixture.h, which this suite
/// cannot include.
///
/// `open(row, column)` says which quads there are, and `rise` how much each metre east is higher.
template <class Open>
NavTileData grid_of(u32 cells, const Open& open, TileCoord coord = {}, f32 rise = 0.0F) noexcept {
    NavTileData data(allocator());
    data.coord = coord;
    const Vec3 corner_of_tile{static_cast<f32>(coord.x) * kTileSize, 0.0F,
                              static_cast<f32>(coord.z) * kTileSize};
    const f32 step = kTileSize / static_cast<f32>(cells);
    for (u32 row = 0; row <= cells; ++row) {
        for (u32 column = 0; column <= cells; ++column) {
            const f32 east = static_cast<f32>(column) * step;
            CY_REQUIRE(data.vertices()
                           .push_back(corner_of_tile +
                                      Vec3{east, east * rise, static_cast<f32>(row) * step})
                           .has_value());
        }
    }
    const auto vertex_of = [cells](u32 row, u32 column) noexcept {
        return (row * (cells + 1U)) + column;
    };
    for (u32 row = 0; row < cells; ++row) {
        for (u32 column = 0; column < cells; ++column) {
            if (!open(row, column)) {
                continue;
            }
            NavPoly poly;
            poly.first_corner = static_cast<u32>(data.corners().size());
            poly.corner_count = 4;
            poly.cost = 1.0F;
            CY_REQUIRE(data.polys().push_back(poly).has_value());
            const u32 corner[4] = {vertex_of(row, column), vertex_of(row, column + 1U),
                                   vertex_of(row + 1U, column + 1U), vertex_of(row + 1U, column)};
            for (const u32 index : corner) {
                CY_REQUIRE(data.corners().push_back(index).has_value());
            }
        }
    }
    data.finalise();
    return data;
}

/// With `walled`, the quads of two columns are left out except in the last two rows: a wall with a
/// way round it at one end.
NavTileData grid_tile(bool walled = false) noexcept {
    return grid_of(kCells, [walled](u32 row, u32 column) noexcept {
        return !walled || (column != 3U && column != 4U) || row >= kCells - 2U;
    });
}

/// An ECS world, a mesh, its queue, the registry, a host with the adapter bound, and a clock.
struct Level {
    ecs::World world{allocator()};
    NavComponents components;
    NavMesh mesh{allocator(), Name::intern("game-backend.nav"), kTileSize};
    PathQueue queue{allocator(), mesh, kLatency};
    NavWorlds worlds{allocator()};
    abi::Host host{system_allocator(MemoryDomain::Scripting)};
    abi::World binding{allocator(), world};
    game_backend::NavigationAdapter* adapter = nullptr;
    alignas(game_backend::NavigationAdapter) unsigned char storage[sizeof(
        game_backend::NavigationAdapter)] = {};

    explicit Level(bool walled = false, bool carving = false) noexcept {
        mesh.set_carving(carving);
        CY_REQUIRE(mesh.add_tile(grid_tile(walled)).has_value());
        start({});
    }

    /// One tile that `rise`s to the east.
    explicit Level(f32 rise) noexcept {
        const auto open = [](u32 /*row*/, u32 /*column*/) noexcept { return true; };
        CY_REQUIRE(mesh.add_tile(grid_of(kCells, open, {}, rise)).has_value());
        start({});
    }

    /// Open ground of `side` by `side` tiles, each of `cells` by `cells` quads, whose fields have
    /// cells of 0.4 m.
    Level(u32 side, u32 cells, const game_backend::NavigationAdapter::Config& config) noexcept {
        for (u32 index = 0; index < side * side; ++index) {
            const TileCoord at{static_cast<i32>(index % side), static_cast<i32>(index / side), 0};
            const auto open = [](u32 /*row*/, u32 /*column*/) noexcept { return true; };
            CY_REQUIRE(mesh.add_tile(grid_of(cells, open, at)).has_value());
        }
        AgentProfile profile;
        profile.radius = 0.3F;
        profile.cell_size = 0.4F;
        mesh.set_profile(profile);
        start(config);
    }

    void start(const game_backend::NavigationAdapter::Config& config) noexcept {
        CY_REQUIRE(world.initialize().has_value());
        const Expected<NavComponents, Error> ids = NavComponents::register_all(world);
        CY_REQUIRE(ids.has_value());
        components = *ids;
        CY_REQUIRE(worlds.bind(0, mesh, queue).has_value());
        adapter = new (storage) game_backend::NavigationAdapter(allocator(), world, components,
                                                                worlds, host.game.clock, config);
        game_backend::bind(host, adapter);
        host.bind_world(&binding);
        host.game.clock.tick = 1;
    }

    ~Level() {
        game_backend::bind(host, nullptr);
        host.bind_world(nullptr);
        adapter->~NavigationAdapter();
    }

    Level(const Level&) = delete;
    Level& operator=(const Level&) = delete;

    [[nodiscard]] CyEngine engine() noexcept { return &host; }

    /// A live entity with a `NavAgent` at `position`, configured through the table.
    CyEntity agent(Vec3 position, f32 radius = 0.0F) noexcept {
        const Expected<ecs::Entity, Error> entity = world.create();
        CY_REQUIRE(entity.has_value());
        NavAgent initial;
        initial.position = position;
        CY_REQUIRE(world.add(*entity, components.agent, &initial).has_value());
        CyNavAgentParams params{};
        params.struct_size = sizeof(CyNavAgentParams);
        params.max_speed = 4.0F;
        params.radius = radius;
        params.arrival_distance = 0.25F;
        CY_REQUIRE(table().nav_agent_configure(engine(), entity->bits(), &params) == CY_RESULT_OK);
        return entity->bits();
    }

    /// One fixed tick: the scripts' calls (`scripts`) in F, then the navigation update.
    template <class Scripts>
    void tick(Scripts&& scripts) noexcept {
        {
            const abi::game::PhaseScope fixed(host.game.clock, CY_PHASE_FIXED_UPDATE);
            scripts();
        }
        CY_REQUIRE(adapter->update(kDelta).has_value());
        ++host.game.clock.tick;
    }

    void tick() noexcept {
        tick([] {});
    }

    [[nodiscard]] CyNavAgentState state(CyEntity entity) noexcept {
        CyNavAgentState out{};
        out.struct_size = sizeof(CyNavAgentState);
        CY_REQUIRE(table().nav_agent_state(engine(), entity, &out) == CY_RESULT_OK);
        return out;
    }
};

CyNavPathRequest request(Vec3 start, Vec3 end) noexcept {
    CyNavPathRequest value{};
    value.struct_size = sizeof(CyNavPathRequest);
    value.start[0] = start.x;
    value.start[1] = start.y;
    value.start[2] = start.z;
    value.end[0] = end.x;
    value.end[1] = end.y;
    value.end[2] = end.z;
    return value;
}

CyNavPathResult result() noexcept {
    CyNavPathResult value{};
    value.struct_size = sizeof(CyNavPathResult);
    return value;
}

void move_to(Level& level, CyEntity entity, Vec3 target) noexcept {
    const float xyz[3] = {target.x, target.y, target.z};
    CY_REQUIRE(table().nav_agent_move_to(level.engine(), entity, xyz) == CY_RESULT_OK);
}

}  // namespace

CY_TEST_CASE("a synchronous path runs from start to end, and is the same bytes twice") {
    Level level;
    // Down the middle of a cell row, the funnel's case: the taut path is the straight line.
    const CyNavPathRequest straight = request(Vec3{1.0F, 0.0F, 7.0F}, Vec3{15.0F, 0.0F, 7.0F});
    float line[3 * 8] = {};
    CyNavPathResult out = result();
    CY_REQUIRE(table().nav_find_path(level.engine(), &straight, line, 8, &out) == CY_RESULT_OK);
    CY_CHECK((out.flags & CY_NAV_PATH_FOUND) != 0U);
    CY_CHECK_EQ(out.flags & CY_NAV_PATH_PARTIAL, 0U);
    CY_CHECK_EQ(out.state, static_cast<u32>(CY_NAV_QUERY_READY));
    CY_REQUIRE(out.point_count == 2U);
    CY_CHECK_NEAR(line[0], 1.0F, 1e-4F);
    CY_CHECK_NEAR(line[3], 15.0F, 1e-4F);
    CY_CHECK_NEAR(line[5], 7.0F, 1e-4F);
    CY_CHECK_NEAR(out.length, 14.0F, 1e-3F);

    // Across the floor: whatever the path is, it starts and ends where asked, and asking again in
    // the same world gives the same bytes.
    const CyNavPathRequest path = request(Vec3{1.0F, 0.0F, 1.0F}, Vec3{14.0F, 0.0F, 13.0F});
    float first[3 * 32] = {};
    CY_REQUIRE(table().nav_find_path(level.engine(), &path, first, 32, &out) == CY_RESULT_OK);
    CY_REQUIRE(out.point_count >= 2U);
    const u32 last = (out.point_count - 1U) * 3U;
    CY_CHECK_NEAR(first[0], 1.0F, 1e-4F);
    CY_CHECK_NEAR(first[last], 14.0F, 1e-4F);
    CY_CHECK_NEAR(first[last + 2U], 13.0F, 1e-4F);
    CY_CHECK_GE(out.length, std::sqrt((13.0F * 13.0F) + (12.0F * 12.0F)) - 1e-3F);

    float second[3 * 32] = {};
    CyNavPathResult again = result();
    CY_REQUIRE(table().nav_find_path(level.engine(), &path, second, 32, &again) == CY_RESULT_OK);
    CY_CHECK(same_bytes(first, second, sizeof(first)));
    CY_CHECK(same_bytes(&out, &again, sizeof(out)));
}

CY_TEST_CASE("a path off the mesh is an answer, and an unbound world is NOT_FOUND") {
    Level level;
    CyNavPathRequest path = request(Vec3{1.0F, 0.0F, 1.0F}, Vec3{90.0F, 0.0F, 90.0F});
    CyNavPathResult out = result();
    CY_REQUIRE(table().nav_find_path(level.engine(), &path, nullptr, 0, &out) == CY_RESULT_OK);
    CY_CHECK_EQ(out.flags & CY_NAV_PATH_FOUND, 0U);
    CY_CHECK_EQ(out.point_count, 0U);

    path.world = 9;
    CY_CHECK_EQ(table().nav_find_path(level.engine(), &path, nullptr, 0, &out),
                CY_RESULT_NOT_FOUND);
    const abi::game::PhaseScope fixed(level.host.game.clock, CY_PHASE_FIXED_UPDATE);
    CyNavQuery query = CY_NAV_QUERY_NULL;
    CY_CHECK_EQ(table().nav_request_path(level.engine(), &path, &query), CY_RESULT_NOT_FOUND);
    abi::clear_last_error();
}

namespace {

/// Request a path on tick 1 and poll every tick; the tick it became READY and the bytes it gave.
struct AsyncRun {
    u64 ready_tick = 0;
    CyNavPathResult result{};
    float points[3 * 32] = {};
};

AsyncRun run_async() noexcept {
    Level level;
    AsyncRun run;
    const CyNavPathRequest path = request(Vec3{1.0F, 0.0F, 1.0F}, Vec3{15.0F, 0.0F, 3.0F});
    CyNavQuery query = CY_NAV_QUERY_NULL;
    level.tick([&] {
        CY_REQUIRE(table().nav_request_path(level.engine(), &path, &query) == CY_RESULT_OK);
    });
    CY_REQUIRE(query != CY_NAV_QUERY_NULL);
    for (u32 guard = 0; guard < 20U && run.ready_tick == 0U; ++guard) {
        level.tick([&] {
            CyNavPathResult out = result();
            CY_REQUIRE(table().nav_poll_path(level.engine(), query, run.points, 32, &out) ==
                       CY_RESULT_OK);
            if (out.state == CY_NAV_QUERY_READY) {
                run.ready_tick = level.host.game.clock.tick;
                run.result = out;
            }
        });
    }
    return run;
}

}  // namespace

CY_TEST_CASE("an asynchronous path completes on the same tick, with the same bytes, every run") {
    const AsyncRun first = run_async();
    const AsyncRun second = run_async();
    // Submitted on tick 1 with a latency of three: the queue delivers it on tick 4's update, so the
    // first poll that sees it is tick 5's — on both runs, whatever the searches cost.
    CY_CHECK_EQ(first.ready_tick, 1U + kLatency + 1U);
    CY_CHECK_EQ(second.ready_tick, first.ready_tick);
    CY_CHECK((first.result.flags & CY_NAV_PATH_FOUND) != 0U);
    CY_CHECK(same_bytes(&first.result, &second.result, sizeof(CyNavPathResult)));
    CY_CHECK(same_bytes(first.points, second.points, sizeof(first.points)));
}

CY_TEST_CASE("a READY path too big for the buffer stays READY until a poll has room for it") {
    Level level;
    // A detour-free path still has two points; a buffer of one cannot hold it.
    const CyNavPathRequest path = request(Vec3{1.0F, 0.0F, 1.0F}, Vec3{15.0F, 0.0F, 3.0F});
    CyNavQuery query = CY_NAV_QUERY_NULL;
    level.tick([&] {
        CY_REQUIRE(table().nav_request_path(level.engine(), &path, &query) == CY_RESULT_OK);
    });
    for (u32 index = 0; index < kLatency; ++index) {
        level.tick();
    }
    const abi::game::PhaseScope fixed(level.host.game.clock, CY_PHASE_FIXED_UPDATE);
    float one[3] = {};
    CyNavPathResult out = result();
    CY_CHECK_EQ(table().nav_poll_path(level.engine(), query, one, 1, &out),
                CY_RESULT_BUFFER_TOO_SMALL);
    CY_CHECK_EQ(out.state, static_cast<u32>(CY_NAV_QUERY_READY));
    CY_REQUIRE(out.point_count >= 2U);
    CY_CHECK_EQ(one[0], 0.0F);  // nothing written

    // A null buffer asks, and still does not consume.
    CY_CHECK_EQ(table().nav_poll_path(level.engine(), query, nullptr, 0, &out), CY_RESULT_OK);
    CY_REQUIRE(out.point_count >= 2U);
    CY_REQUIRE(out.point_count <= 16U);
    const usize needed = std::min<usize>(out.point_count, 16U);
    const usize last_x = needed > 0U ? (needed - 1U) * 3U : 0U;
    float whole[3 * 16] = {};
    CY_CHECK_EQ(table().nav_poll_path(level.engine(), query, whole, static_cast<u32>(needed), &out),
                CY_RESULT_OK);
    CY_CHECK_NEAR(whole[last_x], 15.0F, 1e-4F);

    // Taken: gone.
    CY_CHECK_EQ(table().nav_poll_path(level.engine(), query, whole, static_cast<u32>(needed), &out),
                CY_RESULT_NOT_FOUND);
    CY_CHECK_EQ(table().nav_cancel_path(level.engine(), query), CY_RESULT_NOT_FOUND);
    abi::clear_last_error();
}

CY_TEST_CASE("a path that is found is there to be taken though a house was built since") {
    // REGRESSION. It was kept as polygons until somebody polled. An obstacle that cuts the mesh
    // puts others in their place, and the poll failed.
    Level level(false, true);
    const CyNavPathRequest path = request(Vec3{1.0F, 0.0F, 1.0F}, Vec3{15.0F, 0.0F, 3.0F});
    CyNavQuery query = CY_NAV_QUERY_NULL;
    level.tick([&] {
        CY_REQUIRE(table().nav_request_path(level.engine(), &path, &query) == CY_RESULT_OK);
    });
    for (u32 index = 0; index < kLatency; ++index) {
        level.tick();
    }
    NavObstacleShape house;
    house.bounds = Aabb::from_min_max(Vec3{6.5F, -1.0F, 0.5F}, Vec3{9.5F, 3.0F, 5.5F});
    CY_REQUIRE(level.mesh.add_obstacle(house).has_value());
    const abi::game::PhaseScope fixed(level.host.game.clock, CY_PHASE_FIXED_UPDATE);
    float points[3 * 16] = {};
    CyNavPathResult out = result();
    CY_CHECK_EQ(table().nav_poll_path(level.engine(), query, points, 16, &out), CY_RESULT_OK);
    CY_CHECK_EQ(out.state, static_cast<u32>(CY_NAV_QUERY_READY));
    CY_CHECK_GE(out.point_count, 2U);
    abi::clear_last_error();
}

CY_TEST_CASE("a cancelled query answers CANCELLED once and is then retired") {
    Level level;
    const CyNavPathRequest path = request(Vec3{1.0F, 0.0F, 1.0F}, Vec3{15.0F, 0.0F, 3.0F});
    CyNavQuery query = CY_NAV_QUERY_NULL;
    level.tick([&] {
        CY_REQUIRE(table().nav_request_path(level.engine(), &path, &query) == CY_RESULT_OK);
        CY_REQUIRE(table().nav_cancel_path(level.engine(), query) == CY_RESULT_OK);
    });
    for (u32 index = 0; index < kLatency + 1U; ++index) {
        level.tick();
    }
    const abi::game::PhaseScope fixed(level.host.game.clock, CY_PHASE_FIXED_UPDATE);
    CyNavPathResult out = result();
    CY_CHECK_EQ(table().nav_poll_path(level.engine(), query, nullptr, 0, &out), CY_RESULT_OK);
    CY_CHECK_EQ(out.state, static_cast<u32>(CY_NAV_QUERY_CANCELLED));
    CY_CHECK_EQ(table().nav_poll_path(level.engine(), query, nullptr, 0, &out),
                CY_RESULT_NOT_FOUND);
    abi::clear_last_error();
}

CY_TEST_CASE("a moved agent computes, follows, and arrives with the event for exactly one tick") {
    Level level;
    const CyEntity unit = level.agent(Vec3{1.0F, 0.0F, 1.0F});
    CY_CHECK_EQ(level.state(unit).status, static_cast<u32>(CY_NAV_PATH_STATUS_IDLE));

    level.tick([&] { move_to(level, unit, Vec3{12.0F, 0.0F, 6.0F}); });
    CY_CHECK_EQ(level.state(unit).status, static_cast<u32>(CY_NAV_PATH_STATUS_COMPUTING));
    CY_CHECK(level.state(unit).remaining_distance > 10.0F);

    u32 arrived_on = 0;
    u32 following_seen = 0;
    for (u32 tick = 0; tick < 600U && arrived_on == 0U; ++tick) {
        level.tick();
        const CyNavAgentState now = level.state(unit);
        following_seen += now.status == CY_NAV_PATH_STATUS_FOLLOWING ? 1U : 0U;
        if (now.status == CY_NAV_PATH_STATUS_ARRIVED) {
            arrived_on = tick;
            CY_CHECK_EQ(now.flags & CY_NAV_AGENT_EVENT, CY_NAV_AGENT_EVENT);
            CY_CHECK_NEAR(now.position[0], 12.0F, 0.3F);
            CY_CHECK_NEAR(now.position[2], 6.0F, 0.3F);
            CY_CHECK_EQ(now.remaining_distance, 0.0F);
        }
    }
    CY_REQUIRE(arrived_on != 0U);
    CY_CHECK(following_seen > 0U);

    // The next tick: still ARRIVED, the event gone.
    level.tick();
    const CyNavAgentState after = level.state(unit);
    CY_CHECK_EQ(after.status, static_cast<u32>(CY_NAV_PATH_STATUS_ARRIVED));
    CY_CHECK_EQ(after.flags & CY_NAV_AGENT_EVENT, 0U);
}

CY_TEST_CASE("a stopped agent is IDLE where it stood, and stays there") {
    Level level;
    const CyEntity unit = level.agent(Vec3{1.0F, 0.0F, 1.0F});
    level.tick([&] { move_to(level, unit, Vec3{14.0F, 0.0F, 1.0F}); });
    for (u32 tick = 0; tick < 30U; ++tick) {
        level.tick();
    }
    CY_REQUIRE(level.state(unit).status == CY_NAV_PATH_STATUS_FOLLOWING);
    level.tick([&] { CY_REQUIRE(table().nav_agent_stop(level.engine(), unit) == CY_RESULT_OK); });
    const CyNavAgentState stopped = level.state(unit);
    CY_CHECK_EQ(stopped.status, static_cast<u32>(CY_NAV_PATH_STATUS_IDLE));
    for (u32 tick = 0; tick < 30U; ++tick) {
        level.tick();
    }
    const CyNavAgentState later = level.state(unit);
    CY_CHECK_EQ(later.status, static_cast<u32>(CY_NAV_PATH_STATUS_IDLE));
    CY_CHECK_EQ(later.position[0], stopped.position[0]);
    CY_CHECK_EQ(later.position[2], stopped.position[2]);
}

namespace {

/// Two agents ordered across each other in one tick, in the given order; every tick's state.
struct CrowdRun {
    CyNavAgentState states[2][360] = {};
};

void run_crowd(bool a_first, CrowdRun& run) noexcept {
    Level level;
    // Opposite directions down neighbouring lanes, a body width apart, so the crowd has to
    // resolve them. The lanes run down the middle of cell rows: a line along a grid edge is a
    // degenerate funnel.
    const CyEntity a = level.agent(Vec3{2.0F, 0.0F, 7.0F});
    const CyEntity b = level.agent(Vec3{14.0F, 0.0F, 7.6F});
    level.tick([&] {
        if (a_first) {
            move_to(level, a, Vec3{14.0F, 0.0F, 7.0F});
            move_to(level, b, Vec3{2.0F, 0.0F, 7.6F});
        } else {
            move_to(level, b, Vec3{2.0F, 0.0F, 7.6F});
            move_to(level, a, Vec3{14.0F, 0.0F, 7.0F});
        }
    });
    for (u32 tick = 0; tick < 360U; ++tick) {
        level.tick();
        run.states[0][tick] = level.state(a);
        run.states[1][tick] = level.state(b);
    }
}

}  // namespace

CY_TEST_CASE(
    "agents crossing are deterministic, and the order moves were issued in is irrelevant") {
    static CrowdRun first;
    static CrowdRun second;
    static CrowdRun swapped;
    run_crowd(true, first);
    run_crowd(true, second);
    run_crowd(false, swapped);
    CY_CHECK(same_bytes(&first, &second, sizeof(CrowdRun)));
    CY_CHECK(same_bytes(&first, &swapped, sizeof(CrowdRun)));
    // And they did get where they were going.
    CY_CHECK_EQ(first.states[0][359].status, static_cast<u32>(CY_NAV_PATH_STATUS_ARRIVED));
    CY_CHECK_EQ(first.states[1][359].status, static_cast<u32>(CY_NAV_PATH_STATUS_ARRIVED));
}

CY_TEST_CASE("configure is structural once, and refuses what is not an entity") {
    Level level;
    const Expected<ecs::Entity, Error> bare = level.world.create();
    CY_REQUIRE(bare.has_value());
    const u64 before = level.binding.epoch;
    CyNavAgentParams params{};
    params.struct_size = sizeof(CyNavAgentParams);
    CY_CHECK_EQ(table().nav_agent_configure(level.engine(), bare->bits(), &params), CY_RESULT_OK);
    CY_CHECK(level.world.has(*bare, level.components.agent));
    CY_CHECK_EQ(level.binding.epoch, before + 1U);
    params.max_speed = 9.0F;
    CY_CHECK_EQ(table().nav_agent_configure(level.engine(), bare->bits(), &params), CY_RESULT_OK);
    CY_CHECK_EQ(level.binding.epoch, before + 1U);
    CY_CHECK_EQ(level.world.get<NavAgent>(*bare, level.components.agent)->avoidance.max_speed,
                9.0F);
    CY_CHECK_EQ(level.adapter->agent_count(), 1U);

    CY_CHECK_EQ(table().nav_agent_configure(level.engine(), CY_ENTITY_NULL, &params),
                CY_RESULT_NOT_FOUND);
    params.world = 4;
    CY_CHECK_EQ(table().nav_agent_configure(level.engine(), bare->bits(), &params),
                CY_RESULT_NOT_FOUND);

    // Not an agent: NOT_FOUND from every agent entry.
    const Expected<ecs::Entity, Error> other = level.world.create();
    CY_REQUIRE(other.has_value());
    CyNavAgentState state{};
    CY_CHECK_EQ(table().nav_agent_state(level.engine(), other->bits(), &state),
                CY_RESULT_NOT_FOUND);
    const abi::game::PhaseScope fixed(level.host.game.clock, CY_PHASE_FIXED_UPDATE);
    const float target[3] = {1.0F, 0.0F, 1.0F};
    CY_CHECK_EQ(table().nav_agent_move_to(level.engine(), other->bits(), target),
                CY_RESULT_NOT_FOUND);
    CY_CHECK_EQ(table().nav_agent_stop(level.engine(), other->bits()), CY_RESULT_NOT_FOUND);
    abi::clear_last_error();
}

CY_TEST_CASE("an agent whose entity dies is dropped by the next update") {
    Level level;
    const CyEntity unit = level.agent(Vec3{1.0F, 0.0F, 1.0F});
    CY_CHECK_EQ(level.adapter->agent_count(), 1U);
    CY_REQUIRE(level.world.destroy(ecs::Entity::from_bits(unit)).has_value());
    level.tick();
    CY_CHECK_EQ(level.adapter->agent_count(), 0U);
    CyNavAgentState state{};
    CY_CHECK_EQ(table().nav_agent_state(level.engine(), unit, &state), CY_RESULT_NOT_FOUND);
    abi::clear_last_error();
}

CY_TEST_CASE("an agent sent somewhere else every tick still gets its turn") {
    Level level;
    level.queue.set_update_budget(1);  // one search an update
    const CyEntity chaser = level.agent(Vec3{1.0F, 0.0F, 1.0F});
    const CyEntity other = level.agent(Vec3{1.0F, 0.0F, 9.0F});
    u32 started = 0;
    for (u32 tick = 1; tick <= kLatency + 2U && started == 0U; ++tick) {
        level.tick([&] {
            move_to(level, chaser, Vec3{14.0F, 0.0F, 1.0F + (0.1F * static_cast<f32>(tick))});
            move_to(level, other, Vec3{14.0F, 0.0F, 9.0F});
        });
        started = level.state(chaser).status == CY_NAV_PATH_STATUS_FOLLOWING ? tick : 0U;
    }
    CY_CHECK_EQ(started, kLatency + 1U);
}

namespace {

constexpr u32 kGroup = 40;
/// Where the wall is, in from the edges of its quads by less than one cell of the field.
constexpr Vec3 kWallFrom{6.5F, 0.0F, 0.0F};
constexpr Vec3 kWallTo{9.5F, 0.0F, 11.5F};

/// `kGroup` agents left of the wall, in five columns.
struct Troop {
    CyEntity members[kGroup] = {};

    /// `shuffle` moves each by centimetres, in a way of its own.
    explicit Troop(Level& level, u32 shuffle = 0, f32 radius = 0.35F) noexcept {
        for (u32 index = 0; index < kGroup; ++index) {
            const u32 row = index / 5U;
            const f32 off = 0.01F * static_cast<f32>((index * 7U * shuffle) % 11U);
            members[index] = level.agent(Vec3{0.5F + (static_cast<f32>(index % 5U) * 0.9F) + off,
                                              0.0F, 0.7F + (static_cast<f32>(row) * 0.9F)},
                                         radius);
        }
    }

    CyResult send(Level& level, Vec3 target, f32 spacing = 0.9F) const noexcept {
        const float xyz[3] = {target.x, target.y, target.z};
        return table().nav_group_move_to(level.engine(), members, kGroup, xyz, spacing);
    }
};

[[nodiscard]] bool in_the_wall(const float (&at)[3]) noexcept {
    return at[0] > kWallFrom.x && at[0] < kWallTo.x && at[2] < kWallTo.z;
}

/// Send the troop round the wall and wait for all of it. Where everybody stood at the end.
void march(Level& level, float (&ends)[kGroup][3]) noexcept {
    const Troop troop(level);
    level.tick([&] { CY_REQUIRE(troop.send(level, Vec3{13.0F, 0.0F, 4.0F}) == CY_RESULT_OK); });
    CY_CHECK_EQ(level.adapter->field_count(), 1U);
    u32 arrived = 0;
    bool through_the_wall = false;
    for (u32 tick = 0; tick < 60U * 30U && arrived < kGroup; ++tick) {
        level.tick();
        for (const CyEntity member : troop.members) {
            const CyNavAgentState state = level.state(member);
            arrived += (state.flags & CY_NAV_AGENT_EVENT) != 0U ? 1U : 0U;
            CY_REQUIRE(state.status != static_cast<u32>(CY_NAV_PATH_STATUS_FAILED));
            through_the_wall |= in_the_wall(state.position);
        }
    }
    for (const CyEntity member : troop.members) {
        const CyNavAgentState state = level.state(member);
        if (state.status != static_cast<u32>(CY_NAV_PATH_STATUS_ARRIVED)) {
            CY_TEST_MESSAGE("still walking at ", state.position[0], ", ", state.position[2], " to ",
                            state.target[0], ", ", state.target[2]);
        }
    }
    CY_CHECK_EQ(arrived, kGroup);
    CY_CHECK(!through_the_wall);
    for (u32 index = 0; index < kGroup; ++index) {
        std::memcpy(ends[index], level.state(troop.members[index]).position, sizeof(ends[index]));
    }
}

}  // namespace

CY_TEST_CASE("a group walks round a wall on one field, without a path search for anybody") {
    Level level(true);
    float ends[kGroup][3] = {};
    march(level, ends);
    CY_CHECK_EQ(level.adapter->agent_paths(), 0U);
    CY_CHECK_EQ(level.adapter->field_count(), 0U);
    // Each has a place of its own, on the far side of the wall and near where it was sent.
    for (u32 a = 0; a < kGroup; ++a) {
        CY_CHECK_GT(ends[a][0], kWallTo.x - 0.5F);
        CY_CHECK_LT(std::hypot(ends[a][0] - 13.0F, ends[a][2] - 4.0F), 9.0F);
        for (u32 b = a + 1U; b < kGroup; ++b) {
            // The spacing, less how far from its place each may count as arrived.
            CY_CHECK_GT(std::hypot(ends[a][0] - ends[b][0], ends[a][2] - ends[b][2]), 0.4F);
        }
    }
}

namespace {

/// Longer than any march through the doorway should take: the worst of 300 took 1,725 ticks.
constexpr u32 kLongestMarch = 2300;

/// How long a troop, each of it moved by centimetres in the way of `shuffle`, takes until all of it
/// stands about `middle`. `kLongestMarch` when somebody still does not.
u32 ticks_to_stand(u32 shuffle, f32 radius, Vec3 middle) noexcept {
    Level level(true);
    const Troop troop(level, shuffle, radius);
    const Vec3 target{middle.x + (0.03F * static_cast<f32>(shuffle % 7U)), 0.0F,
                      middle.z + (0.05F * static_cast<f32>(shuffle % 5U))};
    level.tick([&] { CY_REQUIRE(troop.send(level, target) == CY_RESULT_OK); });
    const auto walks = [&level](CyEntity member) {
        return level.state(member).status != static_cast<u32>(CY_NAV_PATH_STATUS_ARRIVED);
    };
    u32 ticks = 0;
    while (ticks < kLongestMarch && std::ranges::any_of(troop.members, walks)) {
        level.tick();
        ++ticks;
    }
    CY_TEST_MESSAGE("march ", shuffle, " took ", ticks, " ticks");
    return ticks;
}

}  // namespace

// REGRESSION, five marches, each a case of its own for its budget. In which march somebody was late
// hung on centimetres, and so on the machine: 11 of 40 of the first kind.
//
// The last one walked at the others for ever when they stopped it a little farther out than the
// group reaches.
CY_TEST_CASE("nobody of a group cuts the end of a wall") {
    // REGRESSION. The field's cells lay across those of the mesh, and what each of the two may be
    // off by added up: of a crowd at the end of a wall some were pressed into it.
    constexpr u32 kFine = 40;
    constexpr f32 kStep = kTileSize / static_cast<f32>(kFine);
    constexpr f32 kRadius = 0.4F;
    const auto from_the_wall = [](f32 x, f32 z) noexcept {
        return std::hypot(std::max({6.2F - x, x - 7.1F, 0.0F}), std::max(z - 11.7F, 0.0F));
    };
    Level level;
    // As a bake leaves it: without the cells whose middle is nearer to the wall than the radius.
    level.mesh.set_profile({Name::intern("walker"), kRadius, 1.8F, 0.4F, 45.0F, kStep});
    CY_REQUIRE(level.mesh
                   .add_tile(grid_of(
                       kFine,
                       [&](u32 row, u32 column) noexcept {
                           return from_the_wall((static_cast<f32>(column) + 0.5F) * kStep,
                                                (static_cast<f32>(row) + 0.5F) * kStep) > kRadius;
                       }))
                   .has_value());
    const Troop troop(level);
    level.tick([&] { CY_REQUIRE(troop.send(level, Vec3{13.0F, 0.0F, 4.0F}) == CY_RESULT_OK); });
    f32 nearest = kRadius;
    u32 past = 0;
    for (u32 tick = 0; tick < 700U; ++tick) {
        level.tick();
        past = 0;
        for (const CyEntity member : troop.members) {
            const CyNavAgentState state = level.state(member);
            nearest = std::min(nearest, from_the_wall(state.position[0], state.position[2]));
            past += state.position[0] > 7.1F ? 1U : 0U;
        }
    }
    CY_CHECK_GT(past, kGroup / 2U);
    // The corner of a cell is so much nearer than its middle.
    CY_CHECK_GT(nearest, kRadius - (kStep * 0.7072F));
}

CY_TEST_CASE("the last through a doorway the others fill stands") {
    CY_CHECK_LT(ticks_to_stand(3U, 0.45F, Vec3{10.0F, 0.0F, 14.5F}), kLongestMarch);
}

CY_TEST_CASE("the last through a doorway the others fill stands, started a little differently") {
    CY_CHECK_LT(ticks_to_stand(6U, 0.45F, Vec3{10.0F, 0.0F, 14.5F}), kLongestMarch);
}

CY_TEST_CASE("the last through a doorway the others fill stands, started differently again") {
    CY_CHECK_LT(ticks_to_stand(7U, 0.45F, Vec3{10.0F, 0.0F, 14.5F}), kLongestMarch);
}

// Shoulder to shoulder counted as inside another, so it was given 32 places instead of four, and
// waited a second for each.
CY_TEST_CASE("one that touches another does not wait for places it cannot get to") {
    CY_CHECK_LT(ticks_to_stand(11U, 0.35F, Vec3{11.0F, 0.0F, 13.0F}), kLongestMarch);
}

CY_TEST_CASE("one in a crowd without room soon stops trying places") {
    CY_CHECK_LT(ticks_to_stand(6U, 0.45F, Vec3{10.0F, 0.0F, 11.0F}), kLongestMarch);
}

CY_TEST_CASE("one sent where another stands goes to the place beside it, and pushes at nobody") {
    // REGRESSION. It walked at the other until it had got no nearer for a second, and a creep of
    // centimetres counted as nearer: the last of two hundred took forty seconds to stand.
    Level level(true);
    const CyEntity standing = level.agent(Vec3{13.0F, 0.0F, 4.0F}, 0.35F);
    const CyEntity sent = level.agent(Vec3{13.0F, 0.0F, 9.0F}, 0.35F);
    level.tick();
    const float target[3] = {13.0F, 0.0F, 4.0F};
    level.tick([&] {
        CY_REQUIRE(table().nav_group_move_to(level.engine(), &sent, 1U, target, 0.9F) ==
                   CY_RESULT_OK);
    });
    f32 nearest = math::kInfinity;
    u32 ticks = 0;
    while (level.state(sent).status != static_cast<u32>(CY_NAV_PATH_STATUS_ARRIVED) &&
           ticks < 600U) {
        level.tick();
        ++ticks;
        const CyNavAgentState one = level.state(standing);
        const CyNavAgentState other = level.state(sent);
        nearest = std::min(nearest, std::hypot(one.position[0] - other.position[0],
                                               one.position[2] - other.position[2]));
    }
    CY_CHECK_LT(ticks, 60U * 3U);
    // Never in one another.
    CY_CHECK_GT(nearest, 0.7F);
}

CY_TEST_CASE("one whose place is taken as it comes stands beside whoever took it") {
    // REGRESSION. A place was looked at once, from afar. Whoever stopped in it after that was stood
    // in.
    Level level(true);
    const CyEntity late = level.agent(Vec3{13.0F, 0.0F, 9.0F}, 0.35F);
    const CyEntity taker = level.agent(Vec3{14.0F, 0.0F, 4.0F}, 0.35F);
    level.tick();
    const float target[3] = {13.0F, 0.0F, 4.0F};
    level.tick([&] {
        CY_REQUIRE(table().nav_group_move_to(level.engine(), &late, 1U, target, 0.9F) ==
                   CY_RESULT_OK);
    });
    while (level.state(late).position[2] > 6.5F) {
        level.tick();
    }
    level.tick([&] {
        CY_REQUIRE(table().nav_agent_move_to(level.engine(), taker, target) == CY_RESULT_OK);
    });
    const auto stands = [&level](CyEntity entity) {
        return level.state(entity).status == static_cast<u32>(CY_NAV_PATH_STATUS_ARRIVED);
    };
    for (u32 tick = 0; tick < 600U && !(stands(late) && stands(taker)); ++tick) {
        level.tick();
    }
    CY_REQUIRE(stands(late));
    CY_REQUIRE(stands(taker));
    const CyNavAgentState one = level.state(late);
    const CyNavAgentState other = level.state(taker);
    CY_CHECK_GT(
        std::hypot(one.position[0] - other.position[0], one.position[2] - other.position[2]),
        0.69F);
}

CY_TEST_CASE("a group's walk is the same bytes on every run") {
    Level first(true);
    Level second(true);
    float a[kGroup][3] = {};
    float b[kGroup][3] = {};
    march(first, a);
    march(second, b);
    CY_CHECK(same_bytes(a, b, sizeof(a)));
}

CY_TEST_CASE("a group order goes to everybody or to nobody, and a later order takes one out") {
    Level level(true);
    Troop troop(level);
    const CyEntity last = troop.members[kGroup - 1U];
    troop.members[kGroup - 1U] = 0xDEAD'BEEFULL;
    level.tick(
        [&] { CY_CHECK_EQ(troop.send(level, Vec3{13.0F, 0.0F, 4.0F}), CY_RESULT_NOT_FOUND); });
    CY_CHECK_EQ(level.state(troop.members[0]).status, static_cast<u32>(CY_NAV_PATH_STATUS_IDLE));
    CY_CHECK_EQ(level.adapter->field_count(), 0U);

    troop.members[kGroup - 1U] = last;
    level.tick([&] { CY_CHECK_EQ(troop.send(level, Vec3{13.0F, 0.0F, 4.0F}), CY_RESULT_OK); });
    CY_CHECK_EQ(level.state(last).status, static_cast<u32>(CY_NAV_PATH_STATUS_FOLLOWING));
    CY_CHECK_GT(level.state(last).remaining_distance, 5.0F);
    level.tick([&] {
        for (const CyEntity member : troop.members) {
            CY_CHECK_EQ(table().nav_agent_stop(level.engine(), member), CY_RESULT_OK);
        }
    });
    CY_CHECK_EQ(level.adapter->field_count(), 0U);
}

CY_TEST_CASE("a group sent beside the mesh goes to the nearest of it, and far from it fails") {
    Level level;
    const Troop troop(level);
    level.tick([&] { CY_REQUIRE(troop.send(level, Vec3{20.0F, 0.0F, 8.0F}) == CY_RESULT_OK); });
    CY_CHECK_EQ(level.state(troop.members[0]).status,
                static_cast<u32>(CY_NAV_PATH_STATUS_FOLLOWING));
    level.tick([&] { CY_REQUIRE(troop.send(level, Vec3{200.0F, 0.0F, 8.0F}) == CY_RESULT_OK); });
    for (const CyEntity member : troop.members) {
        CY_CHECK_EQ(level.state(member).status, static_cast<u32>(CY_NAV_PATH_STATUS_FAILED));
    }
    CY_CHECK_EQ(level.adapter->field_count(), 0U);
}

CY_TEST_CASE("an agent that stands is walked round as one that stands") {
    // One with a velocity it does not move by is expected to do its half of getting out of the way.
    Level level;
    const CyEntity standing = level.agent(Vec3{8.0F, 0.0F, 8.0F});
    const CyEntity passing = level.agent(Vec3{3.0F, 0.0F, 8.0F});
    level.tick([&] { move_to(level, passing, Vec3{13.0F, 0.0F, 8.0F}); });
    f32 nearest = 100.0F;
    for (u32 tick = 0; tick < 240U; ++tick) {
        level.tick();
        const CyNavAgentState still = level.state(standing);
        const CyNavAgentState walker = level.state(passing);
        nearest = std::min(nearest, std::hypot(still.position[0] - walker.position[0],
                                               still.position[2] - walker.position[2]));
    }
    CY_CHECK_GT(nearest, 0.2F);
}

namespace {

/// Two rows of agents that stand from one end of the mesh to the other, a metre apart: nobody finds
/// a gap there.
void stand_across(Level& level, f32 x) noexcept {
    for (u32 row = 0; row < 16U; ++row) {
        (void)level.agent(Vec3{x, 0.0F, 0.5F + static_cast<f32>(row)});
        (void)level.agent(Vec3{x + 1.0F, 0.0F, 0.5F + static_cast<f32>(row)});
    }
}

/// Ticks until `walker` has arrived at `target`, up to `most`.
u32 ticks_to_arrive(Level& level, CyEntity walker, Vec3 target, u32 most) noexcept {
    level.tick([&] { move_to(level, walker, target); });
    u32 ticks = 0;
    while (ticks < most && level.state(walker).status != CY_NAV_PATH_STATUS_ARRIVED) {
        level.tick();
        ++ticks;
    }
    return ticks;
}

}  // namespace

CY_TEST_CASE("one that yields to nobody passes through a crowd that stands across its way") {
    // Ten metres at four a second. The ordinary one stops at them first.
    u32 taken[2] = {};
    for (const bool yields : {false, true}) {
        Level level;
        stand_across(level, 8.0F);
        const CyEntity walker = level.agent(Vec3{3.0F, 0.0F, 8.0F});
        CyNavAgentParams params{};
        params.struct_size = sizeof(CyNavAgentParams);
        params.max_speed = 4.0F;
        params.arrival_distance = 0.25F;
        params.priority = yields ? 0U : CY_NAV_PRIORITY_UNYIELDING;
        CY_REQUIRE(table().nav_agent_configure(level.engine(), walker, &params) == CY_RESULT_OK);
        taken[yields ? 1 : 0] = ticks_to_arrive(level, walker, Vec3{13.0F, 0.0F, 8.0F}, 600U);
        // And it may be made one that yields again.
        params.priority = 0;
        CY_REQUIRE(table().nav_agent_configure(level.engine(), walker, &params) == CY_RESULT_OK);
        const auto* agent =
            level.world.get<NavAgent>(ecs::Entity::from_bits(walker), level.components.agent);
        CY_CHECK_EQ(agent->avoidance.max_neighbours, navigation::AvoidanceParams{}.max_neighbours);
    }
    CY_CHECK_LT(taken[0], 200U);
    CY_CHECK_GT(taken[1], taken[0] + 30U);
}

CY_TEST_CASE("one a standing crowd has stopped passes through it, then avoids others again") {
    // REGRESSION. It stood before them for ever, still on its way: a recruit whose rally point was
    // behind the army never got there.
    Level level;
    stand_across(level, 4.0F);
    // One more in its way beyond them, with room to go round.
    const Vec3 post{12.0F, 0.0F, 8.0F};
    (void)level.agent(post);
    const CyEntity walker = level.agent(Vec3{1.5F, 0.0F, 8.0F});
    level.tick([&] { move_to(level, walker, Vec3{14.5F, 0.0F, 8.0F}); });
    f32 nearest = math::kInfinity;
    u32 ticks = 0;
    while (ticks < 900U && level.state(walker).status != CY_NAV_PATH_STATUS_ARRIVED) {
        level.tick();
        ++ticks;
        const CyNavAgentState state = level.state(walker);
        nearest =
            std::min(nearest, std::hypot(state.position[0] - post.x, state.position[2] - post.z));
    }
    CY_CHECK_LT(ticks, 900U);
    CY_CHECK_GT(nearest, 0.1F);
    CY_TEST_MESSAGE("arrived after ", ticks, " ticks, ", nearest, " m from the last who stood");
}

CY_TEST_CASE("a group that a standing crowd has stopped passes through it") {
    // REGRESSION, as above: they never got past it.
    Level level;
    stand_across(level, 6.0F);
    CyEntity walkers[6] = {};
    for (u32 index = 0; index < 6U; ++index) {
        const u32 row = index / 2U;
        walkers[index] = level.agent(
            Vec3{1.5F + static_cast<f32>(index % 2U), 0.0F, 7.0F + static_cast<f32>(row)}, 0.35F);
    }
    const float target[3] = {12.5F, 0.0F, 8.0F};
    level.tick([&] {
        CY_REQUIRE(table().nav_group_move_to(level.engine(), walkers, 6U, target, 0.9F) ==
                   CY_RESULT_OK);
    });
    for (u32 tick = 0; tick < 900U; ++tick) {
        level.tick();
    }
    for (const CyEntity walker : walkers) {
        const CyNavAgentState state = level.state(walker);
        CY_CHECK_EQ(state.status, static_cast<u32>(CY_NAV_PATH_STATUS_ARRIVED));
        CY_CHECK_GT(state.position[0], 9.0F);
    }
}

CY_TEST_CASE("one sent to where another of a crowd stands does not go into it") {
    Level level;
    stand_across(level, 8.0F);
    const CyEntity walker = level.agent(Vec3{3.0F, 0.0F, 8.5F});
    level.tick([&] { move_to(level, walker, Vec3{8.0F, 0.0F, 8.5F}); });
    for (u32 tick = 0; tick < 600U; ++tick) {
        level.tick();
        CY_REQUIRE(level.state(walker).position[0] < 7.7F);
    }
}

// --- Sides, and those who leave the way to fight
// --------------------------------------------------

namespace {

/// Whoever stands in the row `stand_across` makes, and whoever comes at them, by side.
struct Clash {
    Level level;
    std::vector<CyEntity> standing;
    CyEntity walkers[6] = {};

    explicit Clash(u32 walkers_side, u32 priority = 0) {
        for (u32 index = 0; index < 23U; ++index) {
            standing.push_back(
                level.agent(Vec3{6.0F, 0.0F, 0.3F + (0.7F * static_cast<f32>(index))}, 0.35F));
            level.adapter->set_side(standing.back(), 1U);
        }
        for (u32 index = 0; index < 6U; ++index) {
            const u32 row = index / 2U;
            walkers[index] = level.agent(
                Vec3{1.5F + static_cast<f32>(index % 2U), 0.0F, 7.0F + static_cast<f32>(row)},
                0.35F);
            CyNavAgentParams params{};
            params.struct_size = sizeof(params);
            params.max_speed = 4.0F;
            params.radius = 0.35F;
            params.priority = priority;
            CY_REQUIRE(table().nav_agent_configure(level.engine(), walkers[index], &params) ==
                       CY_RESULT_OK);
            level.adapter->set_side(walkers[index], walkers_side);
        }
    }

    [[nodiscard]] Vec3 at(CyEntity entity) {
        const CyNavAgentState state = level.state(entity);
        return {state.position[0], state.position[1], state.position[2]};
    }
    /// The nearest that a walker is to one that stands.
    [[nodiscard]] f32 nearest() {
        f32 found = math::kInfinity;
        for (const CyEntity walker : walkers) {
            for (const CyEntity other : standing) {
                found = std::min(found, length(at(walker) - at(other)));
            }
        }
        return found;
    }
    /// How many walkers have got past the row.
    [[nodiscard]] u32 past() {
        return static_cast<u32>(
            std::ranges::count_if(walkers, [this](CyEntity each) { return at(each).x > 7.0F; }));
    }
    /// Send them through the row for ten seconds. The nearest that anybody came to one of it.
    f32 press(bool together) {
        const float target[3] = {12.5F, 0.0F, 8.0F};
        level.tick([&] {
            if (together) {
                CY_REQUIRE(table().nav_group_move_to(level.engine(), walkers, 6U, target, 0.9F) ==
                           CY_RESULT_OK);
                return;
            }
            for (const CyEntity walker : walkers) {
                move_to(level, walker, Vec3{12.5F, 0.0F, 8.0F});
            }
        });
        f32 found = math::kInfinity;
        for (u32 tick = 0; tick < 600U; ++tick) {
            level.tick();
            found = std::min(found, nearest());
        }
        return found;
    }
};

}  // namespace

CY_TEST_CASE("nobody passes through a row of enemies, together, alone or in a hurry") {
    for (const bool together : {true, false}) {
        for (const u32 priority : {0U, CY_NAV_PRIORITY_UNYIELDING}) {
            Clash clash(2U, priority);
            CY_CHECK_GT(clash.press(together), 0.7F - 1e-3F);
            CY_CHECK_EQ(clash.past(), 0U);
        }
    }
}

CY_TEST_CASE("those of one side pass through the same row") {
    Clash clash(1U);
    CY_CHECK_LT(clash.press(true), 0.6F);
    CY_CHECK_EQ(clash.past(), 6U);
}

CY_TEST_CASE("one that begins inside an enemy gets out, and one that has gone is in nobody's way") {
    Clash clash(2U);
    const CyEntity inside = clash.level.agent(Vec3{5.8F, 0.0F, 8.0F}, 0.35F);
    clash.level.adapter->set_side(inside, 2U);
    clash.level.tick([&] { move_to(clash.level, inside, Vec3{2.0F, 0.0F, 14.0F}); });
    for (u32 tick = 0; tick < 300U; ++tick) {
        clash.level.tick();
    }
    CY_CHECK_LT(length(clash.at(inside) - Vec3{2.0F, 0.0F, 14.0F}), 0.5F);

    // Three of the row fall: there is a gap, and everybody is soon through it.
    for (const usize fallen : {10U, 11U, 12U}) {
        clash.level.adapter->retire(clash.standing[fallen]);
        game_backend::NavigationAdapter::Body gone;
        CY_CHECK_FALSE(clash.level.adapter->body(clash.standing[fallen], gone));
        clash.standing[fallen] = clash.standing[0];
    }
    CY_CHECK_GT(clash.press(true), 0.7F - 1e-3F);
    CY_CHECK_EQ(clash.past(), 6U);
}

CY_TEST_CASE("one that is pressed at the edge of the mesh stays on it") {
    // REGRESSION. An agent on a path of its own went where the crowd pushed it, off the mesh too.
    Level level;
    const CyEntity walker = level.agent(Vec3{1.0F, 0.0F, 0.1F}, 0.45F);
    CyEntity others[8] = {};
    for (u32 index = 0; index < 8U; ++index) {
        others[index] = level.agent(Vec3{4.0F + static_cast<f32>(index), 0.0F, 0.5F}, 0.45F);
    }
    level.tick([&] {
        move_to(level, walker, Vec3{15.0F, 0.0F, 0.1F});
        for (const CyEntity other : others) {
            move_to(level, other, Vec3{1.0F, 0.0F, 0.1F});
        }
    });
    f32 lowest = 0.0F;
    for (u32 tick = 0; tick < 600U; ++tick) {
        level.tick();
        lowest = std::min(lowest, level.state(walker).position[2]);
        for (const CyEntity other : others) {
            lowest = std::min(lowest, level.state(other).position[2]);
        }
    }
    CY_CHECK_GT(lowest, -0.011F);
    CY_CHECK_GT(level.state(walker).position[0], 14.0F);
}

CY_TEST_CASE("one that is not quite on the ground of a slope walks on over it") {
    // REGRESSION. The nearest place to one that is above a slope, or below, is not straight under
    // it, so it was held to be off the mesh, and one that came to an edge of a polygon was led back
    // to it for ever: gatherers of samples/12-rts stood on open ground.
    for (const f32 height : {1.0F, -1.0F}) {
        Level level(0.25F);
        CyEntity walkers[7] = {};
        for (u32 index = 0; index < 7U; ++index) {
            const f32 east = 2.0F * static_cast<f32>(index + 1U);
            walkers[index] = level.agent(
                Vec3{east, (east * 0.25F) + height, 1.0F + (2.0F * static_cast<f32>(index))});
        }
        level.tick([&] {
            for (u32 index = 0; index < 7U; ++index) {
                move_to(level, walkers[index],
                        Vec3{7.0F, 1.75F, 1.0F + (2.0F * static_cast<f32>(index))});
            }
        });
        for (u32 tick = 0; tick < 200U; ++tick) {
            level.tick();
        }
        for (const CyEntity walker : walkers) {
            CY_CHECK_NEAR(level.state(walker).position[0], 7.0F, 0.5F);
        }
    }
}

CY_TEST_CASE("one that leaves its group's way to pursue goes on with it after") {
    Level level(true);
    const Troop troop(level);
    const CyEntity one = troop.members[7];
    level.tick([&] { CY_REQUIRE(troop.send(level, Vec3{13.0F, 0.0F, 4.0F}) == CY_RESULT_OK); });
    for (u32 tick = 0; tick < 30U; ++tick) {
        level.tick();
    }
    // Straight there: the mesh is open between.
    const Vec3 lure{1.0F, 0.0F, 15.0F};
    game_backend::NavigationAdapter::Body body;
    const auto pursue_for = [&](Vec3 point, u32 ticks) {
        for (u32 tick = 0; tick < ticks; ++tick) {
            if (tick % 15U == 0U) {
                level.adapter->pursue(one, point, true);
            }
            level.tick();
            CY_REQUIRE(level.adapter->body(one, body));
            CY_CHECK(body.away);
        }
    };
    pursue_for(lure, 420U);
    CY_CHECK_LT(length(body.position - lure), 0.6F);
    CY_CHECK_EQ(level.adapter->agent_paths(), 0U);

    // It stands while the others arrive, and the field waits for it.
    level.adapter->stand_by(one, true);
    for (u32 tick = 0; tick < 1200U; ++tick) {
        level.tick();
    }
    CY_REQUIRE(level.adapter->body(one, body));
    CY_CHECK_EQ(static_cast<u32>(body.status), static_cast<u32>(NavPathStatus::Idle));
    CY_CHECK_LT(length(body.position - lure), 0.6F);
    CY_CHECK_EQ(level.adapter->field_count(), 1U);

    // Behind the wall there is no straight line: a path of its own, asked for four times a second,
    // and it does not stand between two of them.
    level.adapter->pursue(one, Vec3{12.0F, 0.0F, 1.0F}, true);
    for (u32 tick = 0; tick < 30U; ++tick) {
        level.tick();
    }
    Vec3 last = level.adapter->body(one, body) ? body.position : Vec3{};
    for (u32 tick = 0; tick < 60U; ++tick) {
        if (tick % 15U == 0U) {
            level.adapter->pursue(one, Vec3{12.0F, 0.0F, 1.0F}, true);
        }
        level.tick();
        CY_REQUIRE(level.adapter->body(one, body));
        CY_CHECK_GT(length(body.position - last), 0.02F);
        last = body.position;
    }
    CY_CHECK_GT(level.adapter->agent_paths(), 0U);

    level.adapter->go_on(one);
    for (u32 tick = 0; tick < 1200U; ++tick) {
        level.tick();
    }
    CY_REQUIRE(level.adapter->body(one, body));
    CY_CHECK_FALSE(body.away);
    CY_CHECK_EQ(static_cast<u32>(body.status), static_cast<u32>(NavPathStatus::Arrived));
    CY_CHECK_LT(length(body.position - Vec3{13.0F, 0.0F, 4.0F}), 9.0F);
    CY_CHECK_EQ(level.adapter->field_count(), 0U);
}

CY_TEST_CASE("one that pursues while its group's way is searched for joins it when it goes on") {
    Level level(8, 20, {.cells_per_update = 512});
    const CyEntity one = level.agent(Vec3{3.0F, 0.0F, 3.0F});
    const float target[3] = {120.0F, 0.0F, 120.0F};
    level.tick([&] {
        CY_REQUIRE(table().nav_group_move_to(level.engine(), &one, 1U, target, 0.9F) ==
                   CY_RESULT_OK);
    });
    game_backend::NavigationAdapter::Body body;
    for (u32 tick = 0; tick < 400U; ++tick) {
        level.adapter->pursue(one, Vec3{6.0F, 0.0F, 3.0F}, true);
        level.tick();
    }
    CY_REQUIRE(level.adapter->body(one, body));
    CY_CHECK_LT(length(body.position - Vec3{6.0F, 0.0F, 3.0F}), 0.6F);
    level.adapter->go_on(one);
    for (u32 tick = 0; tick < 120U; ++tick) {
        level.tick();
    }
    CY_REQUIRE(level.adapter->body(one, body));
    CY_CHECK_GT(body.position.x + body.position.z, 9.0F + 7.0F);
    CY_CHECK_EQ(static_cast<u32>(body.status), static_cast<u32>(NavPathStatus::Following));

    // And another order is the end of whatever it was after.
    level.adapter->pursue(one, Vec3{2.0F, 0.0F, 2.0F}, true);
    level.tick();
    level.tick([&] {
        CY_REQUIRE(table().nav_group_move_to(level.engine(), &one, 1U, target, 0.9F) ==
                   CY_RESULT_OK);
    });
    CY_REQUIRE(level.adapter->body(one, body));
    CY_CHECK_FALSE(body.away);
}

// --- A mesh that changes under them -------------------------------------------------------------

namespace {

/// Two columns of the mesh, up to its last row but one: a wall with a way round its end.
NavObstacleShape barrier() noexcept {
    NavObstacleShape shape;
    shape.bounds = Aabb::from_min_max(Vec3{6.0F, -1.0F, -1.0F}, Vec3{10.0F, 3.0F, 12.0F});
    return shape;
}

/// By more than half a cell of a group's field, which is as near as a member walks past a corner.
bool inside(const NavObstacleShape& shape, const float (&at)[3]) noexcept {
    return shape.bounds.expanded(-0.4F).contains(Vec3{at[0], 0.0F, at[2]});
}

/// Ticks until everybody stands, up to `most`. `entered` when one of them was ever in `shape`.
u32 walk_all(Level& level, std::span<const CyEntity> walkers, const NavObstacleShape& shape,
             u32 most, bool& entered) noexcept {
    entered = false;
    for (u32 tick = 0; tick < most; ++tick) {
        level.tick();
        bool walking = false;
        for (const CyEntity walker : walkers) {
            const CyNavAgentState state = level.state(walker);
            CY_REQUIRE(state.status != static_cast<u32>(CY_NAV_PATH_STATUS_FAILED));
            walking |= state.status != static_cast<u32>(CY_NAV_PATH_STATUS_ARRIVED);
            entered |= inside(shape, state.position);
        }
        if (!walking) {
            return tick;
        }
    }
    return most;
}

}  // namespace

CY_TEST_CASE("one on its way goes round an obstacle put across its path") {
    // REGRESSION. An agent on a path of its own never looked at the mesh again.
    Level level;
    const CyEntity walker = level.agent(Vec3{2.0F, 0.0F, 3.0F}, 0.3F);
    level.tick([&] { move_to(level, walker, Vec3{14.0F, 0.0F, 3.0F}); });
    for (u32 tick = 0; tick < 30; ++tick) {
        level.tick();
    }
    CY_REQUIRE(level.state(walker).position[0] < 5.0F);
    const Expected<ObstacleId, Error> placed = level.mesh.add_obstacle(barrier());
    CY_REQUIRE(placed.has_value());
    bool entered = false;
    CY_CHECK_LT(walk_all(level, {&walker, 1}, barrier(), 900U, entered), 900U);
    CY_CHECK_FALSE(entered);
    CY_CHECK_NEAR(level.state(walker).position[0], 14.0F, 0.5F);
    CY_CHECK_EQ(level.adapter->agent_paths(), 2U);

    // Taken away again, the way back is straight: twelve metres at four a second.
    CY_REQUIRE(level.mesh.remove_obstacle(*placed).has_value());
    level.tick([&] { move_to(level, walker, Vec3{2.0F, 0.0F, 3.0F}); });
    CY_CHECK_LT(walk_all(level, {&walker, 1}, barrier(), 900U, entered), 240U);
    CY_CHECK(entered);
}

CY_TEST_CASE("an obstacle that is not in the way asks nobody for a new path") {
    Level level;
    const CyEntity walker = level.agent(Vec3{2.0F, 0.0F, 3.0F}, 0.3F);
    level.tick([&] { move_to(level, walker, Vec3{14.0F, 0.0F, 3.0F}); });
    for (u32 tick = 0; tick < 30; ++tick) {
        level.tick();
    }
    NavObstacleShape aside;
    aside.bounds = Aabb::from_min_max(Vec3{6.0F, -1.0F, 10.0F}, Vec3{10.0F, 3.0F, 14.0F});
    CY_REQUIRE(level.mesh.add_obstacle(aside).has_value());
    level.tick();
    CY_CHECK_EQ(level.adapter->agent_paths(), 1U);
    CY_CHECK_EQ(level.state(walker).status, static_cast<u32>(CY_NAV_PATH_STATUS_FOLLOWING));
}

CY_TEST_CASE("a group on its way goes round an obstacle, and one put on its target beside it") {
    // REGRESSION. The field was built again to the same place, and with that covered it led
    // nowhere: everybody stopped where they were, or walked into it alone.
    Level level;
    CyEntity walkers[6] = {};
    for (u32 index = 0; index < 6U; ++index) {
        const u32 row = index / 2U;
        walkers[index] = level.agent(
            Vec3{1.5F + static_cast<f32>(index % 2U), 0.0F, 2.0F + static_cast<f32>(row)}, 0.3F);
    }
    const float target[3] = {13.0F, 0.0F, 3.0F};
    level.tick();
    level.tick([&] {
        CY_REQUIRE(table().nav_group_move_to(level.engine(), walkers, 6U, target, 1.0F) ==
                   CY_RESULT_OK);
    });
    for (u32 tick = 0; tick < 20; ++tick) {
        level.tick();
    }
    CY_REQUIRE(level.mesh.add_obstacle(barrier()).has_value());
    NavObstacleShape house;
    house.bounds = Aabb::from_min_max(Vec3{12.0F, -1.0F, 2.0F}, Vec3{14.0F, 3.0F, 4.0F});
    CY_REQUIRE(level.mesh.add_obstacle(house).has_value());
    bool entered = false;
    CY_CHECK_LT(walk_all(level, walkers, barrier(), 1500U, entered), 1500U);
    CY_CHECK_FALSE(entered);
    for (const CyEntity walker : walkers) {
        const CyNavAgentState state = level.state(walker);
        CY_CHECK_FALSE(inside(house, state.position));
        CY_CHECK_GT(state.position[0], 10.0F);
    }
    // On one field, and nobody was given a path of their own for it.
    CY_CHECK_EQ(level.adapter->agent_paths(), 0U);
}

CY_TEST_CASE("a group on its way round a building goes through where it was once it is gone") {
    const auto walked = [](bool falls) {
        Level level;
        const Expected<ObstacleId, Error> placed = level.mesh.add_obstacle(barrier());
        CY_REQUIRE(placed.has_value());
        CyEntity walkers[6] = {};
        for (u32 index = 0; index < 6U; ++index) {
            const u32 row = index / 2U;
            walkers[index] = level.agent(
                Vec3{1.5F + static_cast<f32>(index % 2U), 0.0F, 2.0F + static_cast<f32>(row)},
                0.3F);
        }
        const float target[3] = {13.0F, 0.0F, 3.0F};
        level.tick();
        level.tick([&] {
            CY_REQUIRE(table().nav_group_move_to(level.engine(), walkers, 6U, target, 1.0F) ==
                       CY_RESULT_OK);
        });
        for (u32 tick = 0; tick < 40; ++tick) {
            level.tick();
        }
        // They are on the way round.
        CY_REQUIRE(level.state(walkers[0]).position[0] < 6.0F);
        if (falls) {
            CY_REQUIRE(level.mesh.remove_obstacle(*placed).has_value());
        }
        bool entered = false;
        const u32 ticks = walk_all(level, walkers, barrier(), 1500U, entered);
        CY_CHECK_LT(ticks, 1500U);
        CY_CHECK_EQ(entered, falls);
        return ticks;
    };
    CY_CHECK_LT(walked(true) + 60U, walked(false));
}

CY_TEST_CASE("the query of an agent that is gone is taken back") {
    Level level;
    const CyEntity walker = level.agent(Vec3{2.0F, 0.0F, 3.0F}, 0.3F);
    level.tick([&] { move_to(level, walker, Vec3{14.0F, 0.0F, 3.0F}); });
    CY_REQUIRE_EQ(level.queue.pending(), 1U);
    CY_REQUIRE(level.world.destroy(ecs::Entity::from_bits(walker)).has_value());
    level.tick();
    CY_CHECK_EQ(level.queue.pending(), 0U);
}

// --- Orders over a large map ---------------------------------------------------------------------

namespace {

using Squad = std::array<CyEntity, 6>;

/// Six in two rows, the first at `corner`.
Squad squad_at(Level& level, Vec3 corner) noexcept {
    Squad squad{};
    for (u32 index = 0; index < squad.size(); ++index) {
        const u32 row = index / 3U;
        squad[index] = level.agent(
            corner + Vec3{static_cast<f32>(index % 3U), 0.0F, static_cast<f32>(row)}, 0.3F);
    }
    return squad;
}

void send(Level& level, const Squad& squad, Vec3 target) noexcept {
    const float xyz[3] = {target.x, target.y, target.z};
    CY_REQUIRE(table().nav_group_move_to(level.engine(), squad.data(), 6U, xyz, 1.0F) ==
               CY_RESULT_OK);
}

[[nodiscard]] bool all_are(Level& level, const Squad& squad, u32 status) noexcept {
    return std::ranges::all_of(squad,
                               [&](CyEntity one) { return level.state(one).status == status; });
}

/// Ticks until all of `squad` have `status`, or `most`.
u32 ticks_until(Level& level, const Squad& squad, u32 status, u32 most) noexcept {
    u32 ticks = 0;
    while (ticks < most && !all_are(level, squad, status)) {
        level.tick();
        ++ticks;
    }
    return ticks;
}

[[nodiscard]] f64 cpu_millis() noexcept {
    return static_cast<f64>(cy::test::thread_cpu_ns()) / 1e6;
}

constexpr auto kComputing = static_cast<u32>(CY_NAV_PATH_STATUS_COMPUTING);
constexpr auto kFollowing = static_cast<u32>(CY_NAV_PATH_STATUS_FOLLOWING);
constexpr auto kArrived = static_cast<u32>(CY_NAV_PATH_STATUS_ARRIVED);

/// The 57,600 cells of the strategy game's map, which the mesh here has fewer polygons over: tiles
/// of 16 m by quads of 2 m.
constexpr u32 kMapSide = 6;
constexpr u32 kMapQuads = 8;
constexpr Vec3 kHere{2.0F, 0.0F, 2.0F};
constexpr Vec3 kFarOff{90.0F, 0.0F, 90.0F};

}  // namespace

CY_TEST_CASE("an order across a large map holds no update up") {
    // REGRESSION. The whole field was searched in the update of the order: 11 to 14 ms of a frame's
    // 16.7 on the strategy game's map. Against the time that such a search takes, for any machine.
    f64 longest = 1e9;
    f64 whole = 1e9;
    for (u32 round = 0; round < 3U; ++round) {
        Level level(kMapSide, kMapQuads, {});
        const Squad squad = squad_at(level, kHere);
        f64 worst = 0.0;
        for (u32 tick = 0; tick < 24U; ++tick) {
            const f64 before = cpu_millis();
            level.tick([&] {
                if (tick % 12U == 0U) {
                    send(level, squad, tick == 0U ? kHere + Vec3{9.0F, 0.0F, 9.0F} : kFarOff);
                }
            });
            worst = std::max(worst, cpu_millis() - before);
        }
        CY_CHECK(all_are(level, squad, kFollowing));
        longest = std::min(longest, worst);

        FlowFieldParams params;
        params.region = Aabb::from_min_max(Vec3{0.0F, 0.0F, 0.0F}, Vec3{96.0F, 1.0F, 96.0F});
        params.cell_size = 0.4F;
        params.centres_only = true;
        FlowField field(allocator(), params);
        const f64 before = cpu_millis();
        CY_REQUIRE(field.build(level.mesh, {&kFarOff, 1}).has_value());
        whole = std::min(whole, cpu_millis() - before);
    }
    CY_TEST_MESSAGE("longest update ", longest, " ms, the whole field ", whole, " ms");
    CY_CHECK_LT(longest, whole * 0.6);
}

CY_TEST_CASE("however many are ordered at once, an update searches no more than its cells") {
    game_backend::NavigationAdapter::Config config;
    config.cells_per_update = 4000;
    Level level(kMapSide, kMapQuads, config);
    std::array<Squad, 4> squads{};
    for (u32 index = 0; index < squads.size(); ++index) {
        squads[index] = squad_at(level, kHere + Vec3{0.0F, 0.0F, 4.0F * static_cast<f32>(index)});
    }
    level.tick([&] {
        for (const Squad& squad : squads) {
            send(level, squad, kFarOff);
        }
    });
    u32 ticks = 1;
    u32 searched = level.adapter->cells_searched();
    u32 most = searched;
    const auto wait = [&](const Squad& squad) { return !all_are(level, squad, kFollowing); };
    while (ticks < 200U && std::ranges::any_of(squads, wait)) {
        level.tick();
        ++ticks;
        searched += level.adapter->cells_searched();
        most = std::max(most, level.adapter->cells_searched());
    }
    CY_CHECK_LT(ticks, 200U);
    CY_CHECK_LE(most, 4000U);
    // Four times over nearly all of the map, corner to corner.
    CY_CHECK_GT(searched, 4U * 50'000U);
}

CY_TEST_CASE("one sent near by does not wait for the way of one sent far") {
    game_backend::NavigationAdapter::Config config;
    config.cells_per_update = 2000;
    Level level(kMapSide, kMapQuads, config);
    const Squad far = squad_at(level, kHere);
    const Squad near = squad_at(level, kHere + Vec3{0.0F, 0.0F, 8.0F});
    // The ground is sampled for the first order, whoever that is for.
    level.tick([&] { send(level, near, kHere + Vec3{3.0F, 0.0F, 8.0F}); });
    CY_REQUIRE(ticks_until(level, near, kArrived, 400U) < 400U);
    level.tick([&] {
        send(level, far, kFarOff);
        send(level, near, kHere + Vec3{8.0F, 0.0F, 8.0F});
    });
    const u32 soon = ticks_until(level, near, kFollowing, 100U);
    CY_CHECK_LE(soon, 4U);
    CY_CHECK_GT(ticks_until(level, far, kFollowing, 100U), 10U);
}

CY_TEST_CASE("one ordered on its way walks on until the new way is found, and has not arrived") {
    game_backend::NavigationAdapter::Config config;
    config.cells_per_update = 700;
    Level level(kMapSide, kMapQuads, config);
    const Squad squad = squad_at(level, kHere);
    level.tick([&] { send(level, squad, kHere + Vec3{6.0F, 0.0F, 0.5F}); });
    CY_REQUIRE(ticks_until(level, squad, kFollowing, 200U) < 200U);
    for (u32 tick = 0; tick < 30U; ++tick) {
        level.tick();
    }
    level.tick([&] { send(level, squad, kFarOff); });
    const f32 from = level.state(squad[0]).position[0];
    bool told = false;
    bool stopped = false;
    u32 waited = 0;
    // At 700 cells in an update it is 80 updates and more: they come to where they first went.
    for (u32 tick = 0; tick < 200U && level.state(squad[0]).target[0] < 50.0F; ++tick) {
        level.tick();
        ++waited;
        for (const CyEntity one : squad) {
            told |= (level.state(one).flags & CY_NAV_AGENT_EVENT) != 0U;
        }
        stopped |= waited == 5U && level.state(squad[0]).velocity[0] < 1.0F;
    }
    CY_CHECK_GT(waited, 60U);
    CY_CHECK_GT(level.state(squad[0]).position[0], from + 2.0F);
    CY_CHECK_FALSE(stopped);
    CY_CHECK_FALSE(told);
    CY_CHECK(all_are(level, squad, kFollowing));
}

CY_TEST_CASE("one told to stop while its way is searched for stays where it is") {
    game_backend::NavigationAdapter::Config config;
    config.cells_per_update = 2000;
    Level level(kMapSide, kMapQuads, config);
    const Squad squad = squad_at(level, kHere);
    level.tick([&] { send(level, squad, kFarOff); });
    CY_CHECK(all_are(level, squad, kComputing));
    level.tick([&] {
        for (const CyEntity one : squad) {
            CY_REQUIRE(table().nav_agent_stop(level.engine(), one) == CY_RESULT_OK);
        }
    });
    for (u32 tick = 0; tick < 60U; ++tick) {
        level.tick();
    }
    CY_CHECK(all_are(level, squad, static_cast<u32>(CY_NAV_PATH_STATUS_IDLE)));
    CY_CHECK_EQ(level.adapter->field_count(), 0U);
}

CY_TEST_CASE("what is built while a way is searched for is gone round, and one on the target too") {
    game_backend::NavigationAdapter::Config config;
    config.cells_per_update = 300;
    Level level(1U, 40U, config);
    const Squad squad = squad_at(level, Vec3{1.0F, 0.0F, 2.0F});
    const Vec3 target{13.0F, 0.0F, 3.0F};
    level.tick([&] { send(level, squad, target); });
    // One before the search has begun, one while it goes on, and one on the way.
    NavObstacleShape house;
    house.bounds = Aabb::from_min_max(Vec3{12.0F, -1.0F, 2.0F}, Vec3{14.0F, 3.0F, 4.0F});
    NavObstacleShape post;
    post.bounds = Aabb::from_min_max(Vec3{5.0F, -1.0F, 6.0F}, Vec3{6.0F, 3.0F, 7.0F});
    CY_REQUIRE(level.mesh.add_obstacle(post).has_value());
    for (u32 tick = 0; tick < 3U; ++tick) {
        level.tick();
    }
    CY_REQUIRE(level.mesh.add_obstacle(house).has_value());
    CY_REQUIRE(ticks_until(level, squad, kFollowing, 100U) < 100U);
    for (u32 tick = 0; tick < 30U; ++tick) {
        level.tick();
    }
    CY_REQUIRE(level.mesh.add_obstacle(barrier()).has_value());
    bool entered = false;
    CY_CHECK_LT(walk_all(level, squad, barrier(), 1500U, entered), 1500U);
    CY_CHECK_FALSE(entered);
    CY_CHECK(all_are(level, squad, kArrived));
    for (const CyEntity one : squad) {
        CY_CHECK_FALSE(inside(house, level.state(one).position));
        CY_CHECK_GT(level.state(one).position[0], 9.0F);
    }
    CY_CHECK_EQ(level.adapter->agent_paths(), 0U);
}

CY_TEST_CASE("a group whose target is built on walks on while the way beside it is searched for") {
    game_backend::NavigationAdapter::Config config;
    config.cells_per_update = 700;
    Level level(kMapSide, kMapQuads, config);
    const Squad squad = squad_at(level, kHere);
    const Vec3 target{40.0F, 0.0F, 3.0F};
    level.tick([&] { send(level, squad, target); });
    CY_REQUIRE(ticks_until(level, squad, kFollowing, 200U) < 200U);
    for (u32 tick = 0; tick < 30U; ++tick) {
        level.tick();
    }
    NavObstacleShape house;
    house.bounds =
        Aabb::from_min_max(target - Vec3{2.0F, 1.0F, 2.0F}, target + Vec3{2.0F, 3.0F, 2.0F});
    CY_REQUIRE(level.mesh.add_obstacle(house).has_value());
    f32 slowest = 100.0F;
    u32 most_fields = 0;
    for (u32 tick = 0; tick < 100U; ++tick) {
        level.tick();
        slowest = std::min(slowest, level.state(squad[2]).velocity[0]);
        most_fields = std::max(most_fields, level.adapter->field_count());
    }
    CY_CHECK_GT(slowest, 2.0F);
    CY_CHECK_EQ(most_fields, 2U);
    CY_CHECK_LT(ticks_until(level, squad, kArrived, 1200U), 1200U);
    CY_CHECK_EQ(level.adapter->agent_paths(), 0U);
    for (const CyEntity one : squad) {
        CY_CHECK_FALSE(inside(house, level.state(one).position));
    }
}
