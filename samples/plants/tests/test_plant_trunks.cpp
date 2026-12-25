// SPDX-License-Identifier: MIT
// integration.plant_trunks — the trees' trunks as the solver has them: that each declared trunk is
// the model's, that it stands where the tree is drawn, and that balls, rays and bodies that arrive
// fast meet it while a bush stops nothing.
//
// CY_TRUNK_COST=1 prints what a dense forest's trunks cost to make, to hold and to step.

#include <cy/backends/physics/jolt/server.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/servers/physics/body.h>
#include <cy/servers/physics/queries.h>
#include <cy/servers/physics/shapes.h>
#include <cy/test/test.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

#if defined(__GLIBC__)
#    include <malloc.h>
#endif

#include "plant_look.h"
#include "plant_set.h"
#include "plant_trunks.h"

namespace {

namespace physics = cy::physics;
namespace plants = sample::plants;
using cy::f32;
using cy::f64;
using cy::u32;
using cy::u64;
using cy::usize;
using cy::Vec3;
using cy::game_backend::TrunkColliders;
using cy::game_backend::TrunkStand;
using plants::StandingPlant;

constexpr f32 kStep = 1.0F / 60.0F;
const std::string kNames[] = {"fir", "broadleaf", "shrub", "fern"};
enum Plant : u32 { Fir = 0, Broadleaf, Shrub, Fern };
/// What a hit on each of them reports.
constexpr u64 kOwners[] = {101, 102, 103, 104};

[[nodiscard]] TrunkStand stand_of(const std::vector<StandingPlant>& standing) {
    return plants::trunks_of({standing.data(), standing.size()}, {kNames, 4});
}

/// A solver, a floor at zero, and the trunks of some plants.
class Forest {
public:
    explicit Forest(const TrunkStand& stand, u32 capacity = 256) {
        const auto made =
            physics::jolt::create_server(cy::system_allocator(cy::MemoryDomain::World), nullptr);
        CY_REQUIRE(made.has_value());
        server = *made;
        CY_REQUIRE(server->initialize().has_value());
        physics::WorldDescription description;
        description.body_capacity = capacity + stand.bodies();
        const auto created = server->create_world(description);
        CY_REQUIRE(created.has_value());
        world = *created;
        physics::ShapeDescription floor;
        floor.type = physics::ShapeType::Box;
        floor.half_extents = Vec3{200.0F, 0.5F, 200.0F};
        (void)add(floor, Vec3{0.0F, -0.5F, 0.0F}, physics::MotionType::Static);
        CY_REQUIRE(trunks.start(*server, world, stand, Vec3{}, {kOwners, 4}).has_value());
    }
    ~Forest() {
        trunks.stop();
        server->shutdown();
        physics::jolt::destroy_server(server, cy::system_allocator(cy::MemoryDomain::World));
    }
    Forest(const Forest&) = delete;
    Forest& operator=(const Forest&) = delete;
    Forest(Forest&&) = delete;
    Forest& operator=(Forest&&) = delete;

    [[nodiscard]] physics::BodyHandle add(const physics::ShapeDescription& form, Vec3 at,
                                          physics::MotionType motion, Vec3 velocity = {},
                                          bool continuous = false) const {
        const auto shape = server->create_shape(form);
        CY_REQUIRE(shape.has_value());
        physics::ColliderDescription collider;
        collider.shape = *shape;
        physics::BodyDescription body;
        body.motion = motion;
        body.transform = cy::Transform::from_translation(at);
        body.linear_velocity = velocity;
        body.continuous = continuous;
        body.colliders = &collider;
        body.collider_count = 1;
        const auto made = server->create_body(world, body);
        CY_REQUIRE(made.has_value());
        CY_REQUIRE(server->destroy_shape(*shape).has_value());
        return *made;
    }
    [[nodiscard]] physics::BodyHandle ball(Vec3 at, Vec3 velocity, bool continuous = false,
                                           f32 radius = 0.15F) const {
        physics::ShapeDescription sphere;
        sphere.type = physics::ShapeType::Sphere;
        sphere.radius = radius;
        return add(sphere, at, physics::MotionType::Dynamic, velocity, continuous);
    }
    void run(u32 ticks) {
        for (u32 each = 0; each < ticks; ++each) {
            physics::StepInput input;
            input.delta_seconds = kStep;
            input.tick = ++tick;
            CY_REQUIRE(server->step(world, input).has_value());
        }
    }
    [[nodiscard]] physics::BodyState state(physics::BodyHandle body) const {
        const auto found = server->body_state(body);
        CY_REQUIRE(found.has_value());
        return *found;
    }
    [[nodiscard]] physics::RayCastHit ray(Vec3 from, Vec3 towards) const {
        physics::RayCastInput input;
        input.origin = from;
        input.direction = cy::normalize(towards);
        input.max_distance = 50.0F;
        const auto hit = server->raycast(world, input, physics::QueryFilter{});
        CY_REQUIRE(hit.has_value());
        return *hit;
    }

    physics::PhysicsServer* server = nullptr;
    physics::WorldHandle world;
    TrunkColliders trunks;
    u64 tick = 0;
};

/// One loop of a shape's bark cut across at a height.
struct Ring {
    Vec3 middle;
    f32 radius = 0.0F;
};

/// The bark's cut at `height` whose points are within `reach` of `near`.
[[nodiscard]] Ring cut(const plants::Species& species, const plants::Shape& shape, f32 height,
                       Vec3 near, f32 reach) {
    std::vector<Vec3> points;
    for (const plants::Part& part : shape.levels.front().parts) {
        if (species.materials[part.material].name != "bark") {
            continue;
        }
        for (u32 index = 0; index < part.index_count; ++index) {
            const u32 next = index % 3U == 2U ? index - 2U : index + 1U;
            const Vec3 a = species.vertices[species.indices[part.first_index + index]].position;
            const Vec3 b = species.vertices[species.indices[part.first_index + next]].position;
            if ((a.y < height) == (b.y < height)) {
                continue;
            }
            const Vec3 at = a + ((b - a) * ((height - a.y) / (b.y - a.y)));
            if (std::hypot(at.x - near.x, at.z - near.z) < reach) {
                points.push_back(at);
            }
        }
    }
    CY_REQUIRE_FALSE(points.empty());
    Vec3 low = points.front();
    Vec3 high = points.front();
    for (const Vec3 point : points) {
        low = cy::cwise_min(low, point);
        high = cy::cwise_max(high, point);
    }
    Ring out;
    out.middle = (low + high) * 0.5F;
    for (const Vec3 point : points) {
        out.radius += std::hypot(point.x - out.middle.x, point.z - out.middle.z);
    }
    out.radius /= static_cast<f32>(points.size());
    return out;
}

/// `count` plants on a square `metres` wide, a third of them bushes, as a hillside has them.
[[nodiscard]] std::vector<StandingPlant> dense(u32 count, f32 metres) {
    std::vector<StandingPlant> out;
    u32 seed = 7;
    const auto unit = [&seed] {
        seed = (seed * 1'664'525U) + 1'013'904'223U;
        return static_cast<f32>(seed >> 8U) / 16'777'216.0F;
    };
    for (u32 index = 0; index < count; ++index) {
        const f32 x = (unit() - 0.5F) * metres;
        const f32 z = (unit() - 0.5F) * metres;
        const u32 kind = index % 3U == 2U ? u32{Shrub} : index % 3U;
        out.push_back({kind, Vec3{x, 0.0F, z}, 0.0F, 0.0F, unit() * 6.28F, 0.9F + (0.7F * unit())});
    }
    return out;
}

/// The same trunks, a body a tree.
[[nodiscard]] TrunkStand body_a_tree(const TrunkStand& stand) {
    TrunkStand out = stand;
    out.cells.clear();
    for (const auto& cell : stand.cells) {
        const auto parts = static_cast<u32>(plants::trunk_of(kNames[cell.species]).size()) - 1U;
        for (u32 at = 0; at < cell.count; at += parts) {
            out.cells.push_back({cell.species, cell.first + at, parts});
        }
    }
    return out;
}

[[nodiscard]] f64 held_bytes() noexcept {
#if defined(__GLIBC__)
    const struct mallinfo2 now = ::mallinfo2();
    return static_cast<f64>(now.uordblks) + static_cast<f64>(now.hblkhd);
#else
    return 0.0;
#endif
}

[[nodiscard]] f64 since(std::chrono::steady_clock::time_point start) noexcept {
    return std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - start).count();
}

void print_cost(const char* name, const TrunkStand& stand) {
    // The solver's own buffers are sized by its capacity, so every row has the same one.
    Forest forest(TrunkStand{}, 4096);
    const f64 before = held_bytes();
    const auto start = std::chrono::steady_clock::now();
    CY_REQUIRE(
        forest.trunks.start(*forest.server, forest.world, stand, Vec3{}, {kOwners, 4}).has_value());
    const f64 make_ms = since(start);
    const f64 kib = (held_bytes() - before) / 1024.0;
    for (u32 index = 0; index < 100; ++index) {
        const u32 row = index / 10U;
        const f32 x = (static_cast<f32>(index % 10U) * 12.0F) - 54.0F;
        const f32 z = (static_cast<f32>(row) * 12.0F) - 54.0F;
        (void)forest.ball(Vec3{x, 0.15F, z}, Vec3{6.0F, 0.0F, 3.0F});
    }
    std::vector<f64> steps;
    for (u32 each = 0; each < 600; ++each) {
        const auto at = std::chrono::steady_clock::now();
        forest.run(1);
        steps.push_back(since(at));
    }
    std::ranges::sort(steps);
    std::printf("%-16s %5u bodies  make %6.2f ms  hold %7.0f KiB  step median %.3f p99 %.3f ms\n",
                name, stand.bodies(), make_ms, kib, steps[steps.size() / 2],
                steps[(steps.size() * 99) / 100]);
}

}  // namespace

CY_TEST_CASE("a declared trunk is the model's, and what has no trunk declares none") {
    for (const u32 kind : {u32{Fir}, u32{Broadleaf}}) {
        plants::Species species;
        std::vector<cy::u8> bytes;
        CY_REQUIRE(
            plants::read_file(std::string(CY_PLANT_SOURCE) + "/" + kNames[kind] + ".plant", bytes)
                .has_value());
        CY_REQUIRE(plants::read_plant({bytes.data(), bytes.size()}, species).has_value());
        const cy::Span<const plants::TrunkPoint> line = plants::trunk_of(kNames[kind]);
        CY_REQUIRE(line.size() >= 2U);
        for (const plants::Shape& shape : species.shapes) {
            for (const plants::TrunkPoint& point : line) {
                // The models' trunks start a little above the ground they are planted in.
                const f32 height = std::max(point.at.y, 0.25F);
                const Ring ring = cut(species, shape, height, point.at, 2.0F * point.radius);
                CY_TEST_INFO(kNames[kind]);
                CY_TEST_INFO(height);
                CY_CHECK_NEAR(ring.middle.x, point.at.x, 0.03F);
                CY_CHECK_NEAR(ring.middle.z, point.at.z, 0.03F);
                CY_CHECK_NEAR(ring.radius, point.radius, 0.015F);
            }
        }
    }
    for (const char* passable : {"shrub", "fern", "grass", "unheard-of"}) {
        CY_CHECK(plants::trunk_of(passable).empty());
    }
}

CY_TEST_CASE("a ray hits a trunk where the tree is drawn, and is told the kind of tree") {
    // Turned, leaning and grown, so that each of them has to be applied.
    const StandingPlant oak{Broadleaf, Vec3{3.0F, 0.0F, -2.0F}, 0.12F, -0.08F, 2.1F, 1.5F};
    const StandingPlant fir{Fir, Vec3{-4.0F, 0.0F, 1.0F}, 0.0F, 0.0F, 0.0F, 1.0F};
    const Forest forest(stand_of({oak, fir, {Shrub, Vec3{0.0F, 0.0F, 8.0F}}}));
    CY_CHECK_EQ(forest.trunks.count(), 2U);
    const cy::Mat4 placed =
        plants::plant_placement(oak.position, oak.tilt_x, oak.tilt_z, oak.yaw, oak.scale);
    for (const plants::TrunkPoint& point : plants::kBroadleafTrunk) {
        if (point.at.y == 0.0F) {
            continue;
        }
        const Vec3 at = cy::transform_point(placed, point.at);
        const physics::RayCastHit hit =
            forest.ray(at + Vec3{5.0F, 0.0F, 0.0F}, {-1.0F, 0.0F, 0.0F});
        CY_CHECK_EQ(hit.user_data, kOwners[Broadleaf]);
        CY_CHECK_NEAR(hit.distance, 5.0F - (point.radius * oak.scale), 0.05F);
        CY_CHECK(hit.normal.x > 0.7F);
    }
    CY_CHECK_EQ(forest.ray({-4.0F, 1.0F, 5.0F}, {0.0F, 0.0F, -1.0F}).user_data, kOwners[Fir]);
    // Through the middle of the bush.
    CY_CHECK(forest.ray({-5.0F, 0.5F, 8.0F}, {1.0F, 0.0F, 0.0F}).body.is_null());
}

CY_TEST_CASE("a grown tree's trunk is thicker by as much as it is taller") {
    // Half way up the fir's first segment, along x through its middle.
    const plants::TrunkPoint& foot = plants::kFirTrunk[0];
    const Vec3 middle = (foot.at + plants::kFirTrunk[1].at) * 0.5F;
    for (const f32 scale : {1.0F, 4.0F}) {
        const Forest forest(stand_of({{Fir, Vec3{}, 0.0F, 0.0F, 0.0F, scale}}));
        const Vec3 at = middle * scale;
        const physics::RayCastHit hit =
            forest.ray(at + Vec3{5.0F, 0.0F, 0.0F}, {-1.0F, 0.0F, 0.0F});
        CY_CHECK_NEAR(5.0F - hit.distance, foot.radius * scale, 0.01F);
    }
}

CY_TEST_CASE("a rolling ball is turned by a trunk and rolls through a bush") {
    const auto rolled = [](u32 plant) {
        Forest forest(stand_of({{plant, Vec3{0.0F, 0.0F, 0.0F}}}));
        // A little off the trunk's middle, so that it glances.
        const physics::BodyHandle ball = forest.ball({-2.0F, 0.15F, 0.06F}, {4.0F, 0.0F, 0.0F});
        forest.run(60);
        return forest.state(ball);
    };
    const physics::BodyState past_bush = rolled(Shrub);
    CY_CHECK(past_bush.transform.translation.x > 0.5F);
    CY_CHECK_NEAR(past_bush.transform.translation.z, 0.06F, 0.01F);
    const physics::BodyState off_trunk = rolled(Broadleaf);
    CY_CHECK(std::abs(off_trunk.transform.translation.z - 0.06F) > 0.2F);
}

CY_TEST_CASE("a fast body meets a trunk far from where anything has been") {
    Forest forest(stand_of({{Broadleaf, Vec3{150.0F, 0.0F, 0.0F}}}));
    const physics::BodyHandle shot =
        forest.ball({-150.0F, 1.0F, 0.0F}, {450.0F, 0.0F, 0.0F}, true, 0.1F);
    // It arrives in the fortieth tick, at 7.5 m a tick, and glances off the near side.
    forest.run(42);
    CY_CHECK_NEAR(forest.state(shot).transform.translation.x, 149.85F, 0.05F);
    forest.run(18);
    CY_CHECK(forest.state(shot).transform.translation.x < 155.0F);
}

CY_TEST_CASE("the trunks are the same in any order, and nothing is left when they go") {
    const std::vector<StandingPlant> standing = dense(300, 60.0F);
    const TrunkStand stand = stand_of(standing);
    CY_CHECK_EQ(stand.trees, 200U);
    CY_CHECK(stand.bodies() <= 2U * 5U * 5U);
    const auto after = [&stand] {
        Forest forest(stand);
        const physics::BodyHandle ball = forest.ball({-25.0F, 0.15F, 0.0F}, {9.0F, 0.0F, 1.0F});
        forest.run(120);
        return forest.state(ball).transform.translation;
    };
    const Vec3 first = after();
    const Vec3 second = after();
    CY_CHECK_EQ(first.x, second.x);
    CY_CHECK_EQ(first.y, second.y);
    CY_CHECK_EQ(first.z, second.z);

    Forest forest(stand);
    const auto live = [&forest] {
        forest.run(1);
        const auto counted = forest.server->statistics(forest.world);
        CY_REQUIRE(counted.has_value());
        return counted->body_count;
    };
    const auto with = live();
    const u32 bodies = forest.trunks.count();
    for (u32 again = 0; again < 3; ++again) {
        CY_REQUIRE(forest.trunks.start(*forest.server, forest.world, stand, Vec3{}, {kOwners, 4})
                       .has_value());
        CY_CHECK_EQ(live(), with);
    }
    forest.trunks.stop();
    CY_CHECK_EQ(live(), with - bodies);
    CY_CHECK(forest.ray({-30.0F, 1.0F, 0.0F}, {1.0F, 0.0F, 0.0F}).body.is_null());
}

CY_TEST_CASE("a stand that names what it does not hold is refused and leaves nothing") {
    TrunkStand stand = stand_of(dense(30, 30.0F));
    stand.cells.back().count += 1;
    Forest forest(TrunkStand{});
    CY_CHECK_FALSE(
        forest.trunks.start(*forest.server, forest.world, stand, Vec3{}, {kOwners, 4}).has_value());
    CY_CHECK_EQ(forest.trunks.count(), 0U);
}

CY_TEST_CASE("what a dense forest's trunks cost") {
    if (std::getenv("CY_TRUNK_COST") == nullptr) {
        return;
    }
    const TrunkStand cells = stand_of(dense(2271, 128.0F));
    std::printf("2271 plants, %u with a trunk, 100 balls\n", cells.trees);
    for (u32 round = 0; round < 3; ++round) {
        print_cost("no trunks", TrunkStand{});
        print_cost("a body a cell", cells);
        print_cost("a body a tree", body_a_tree(cells));
    }
}
