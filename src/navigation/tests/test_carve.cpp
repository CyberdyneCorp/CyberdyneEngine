// SPDX-License-Identifier: MIT
// Obstacles that cut the mesh to their outline: `NavMesh::set_carving`. What is under one is
// blocked and nothing else is, every edge still has the polygon across it, over a tile's border
// too, and an obstacle that is taken away leaves the mesh as it was baked.

#include <cy/core/memory/system_allocator.h>
#include <cy/navigation/navmesh.h>
#include <cy/navigation/query.h>
#include <cy/test/test.h>

#include <cmath>
#include <random>
#include <vector>

#include "nav_fixture.h"

using namespace cy;
using namespace cy::navigation;

namespace {

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::World);
}

constexpr f32 kTile = 8.0F;
constexpr f32 kWide = 2.0F * kTile;

/// Open ground of 16 metres, baked as large as polygons come: two tiles a side, of `cells` by
/// `cells` polygons each.
NavMesh open_ground(u32 cells, bool carving) {
    NavMesh mesh(allocator(), Name::intern("test.carve"), kTile);
    mesh.set_carving(carving);
    for (i32 x = 0; x < 2; ++x) {
        for (i32 z = 0; z < 2; ++z) {
            CY_REQUIRE(mesh.add_tile(testing::grid_tile(allocator(), {x, z, 0}, kTile, cells))
                           .has_value());
        }
    }
    return mesh;
}

NavObstacleShape box(f32 x, f32 z, f32 half_x, f32 half_z) {
    NavObstacleShape shape;
    shape.bounds =
        Aabb::from_min_max(Vec3{x - half_x, -1.0F, z - half_z}, Vec3{x + half_x, 2.0F, z + half_z});
    return shape;
}

NavObstacleShape post(f32 x, f32 z, f32 radius) {
    NavObstacleShape shape;
    shape.centre = Vec3{x, -1.0F, z};
    shape.radius = radius;
    shape.height = 3.0F;
    return shape;
}

template <class Visit>
void each_polygon(const NavMesh& mesh, Visit&& visit) {
    for (u32 slot = 0; slot < mesh.tile_capacity(); ++slot) {
        for (u32 index = 0; index < mesh.tile_poly_count(slot); ++index) {
            visit(mesh.tile_poly(slot, index));
        }
    }
}

[[nodiscard]] f32 area_of(const NavMesh& mesh, PolyRef ref) {
    Vec3 corners[kMaxPolyVertices];
    const u32 count = mesh.poly_vertices(ref, corners, kMaxPolyVertices);
    f32 twice = 0.0F;
    for (u32 index = 0; index < count; ++index) {
        const Vec3 a = corners[index];
        const Vec3 b = corners[(index + 1U) % count];
        twice += (a.x * b.z) - (b.x * a.z);
    }
    return std::fabs(twice) * 0.5F;
}

[[nodiscard]] bool on_the_rim(Vec3 a, Vec3 b) {
    const auto rim = [](f32 one, f32 other) {
        return std::fabs(one - other) < 0.01F &&
               (std::fabs(one) < 0.01F || std::fabs(one - kWide) < 0.01F);
    };
    return rim(a.x, b.x) || rim(a.z, b.z);
}

/// The area of all polygons, and of those that are blocked; and how many edges inside the ground
/// have nobody across them, or somebody who does not know of them.
struct Survey {
    f32 whole = 0.0F;
    f32 blocked = 0.0F;
    u32 torn = 0;
};

[[nodiscard]] Survey survey(const NavMesh& mesh) {
    Survey out;
    each_polygon(mesh, [&](PolyRef ref) {
        const f32 area = area_of(mesh, ref);
        out.whole += area;
        out.blocked += mesh.effective_area(ref) == kAreaNull ? area : 0.0F;
        Vec3 corners[kMaxPolyVertices];
        const u32 count = mesh.poly_vertices(ref, corners, kMaxPolyVertices);
        const Span<const PolyRef> beside = mesh.poly_neighbours(ref);
        for (u32 edge = 0; edge < count; ++edge) {
            const Vec3 next = corners[(edge + 1U) % count];
            // What is shorter than two tiles' corners may be apart joins nobody.
            if (on_the_rim(corners[edge], next) || length(next - corners[edge]) < 0.01F) {
                continue;
            }
            bool known = false;
            for (const PolyRef back : mesh.poly_neighbours(beside[edge])) {
                known = known || back == ref;
            }
            out.torn += known ? 0U : 1U;
        }
    });
    return out;
}

/// The length of the way round, or zero when a point of it, looked at each 5 cm, is in `shape`.
[[nodiscard]] f32 way_round(const NavMesh& mesh, Vec3 from, Vec3 to,
                            const NavObstacleShape& shape) {
    PathCorridor corridor(allocator());
    const Vec3 reach{1.0F, 1.0F, 1.0F};
    const PathResult found = find_path(mesh, from, to, reach, PathFilter{}, corridor);
    CY_REQUIRE(found.found);
    CY_REQUIRE_FALSE(found.partial);
    Array<PathPoint> points(allocator());
    CY_REQUIRE(straighten(mesh, corridor, from, to, points).has_value());
    const Aabb within = shape.extent().expanded(-0.02F);
    f32 length_walked = 0.0F;
    for (usize index = 1; index < points.size(); ++index) {
        const Vec3 leg = points[index].position - points[index - 1U].position;
        length_walked += length(leg);
        const u32 looks = 1U + static_cast<u32>(length(leg) / 0.05F);
        for (u32 look = 0; look < looks; ++look) {
            const f32 share = static_cast<f32>(look) / static_cast<f32>(looks);
            if (within.contains(points[index - 1U].position + (leg * share))) {
                return 0.0F;
            }
        }
    }
    return length_walked;
}

}  // namespace

CY_TEST_CASE("a house on open ground is walked round, along its own walls") {
    // REGRESSION. An obstacle marked the polygons whose centre it covered. Recast makes them larger
    // than a house on open ground, so one beside their middle blocked nothing.
    const NavObstacleShape house = box(5.5F, 5.0F, 1.2F, 1.0F);
    const Vec3 from{1.0F, 0.0F, 5.0F};
    const Vec3 to{10.0F, 0.0F, 5.0F};
    NavMesh marked = open_ground(1, false);
    CY_REQUIRE(marked.add_obstacle(house).has_value());
    CY_CHECK_EQ(way_round(marked, from, to, house), 0.0F);

    NavMesh mesh = open_ground(1, true);
    const Expected<ObstacleId, Error> id = mesh.add_obstacle(house);
    CY_REQUIRE(id.has_value());
    // Nine metres straight on, and not much more: by its corners and not by a polygon's.
    const f32 walked = way_round(mesh, from, to, house);
    CY_CHECK_GT(walked, 9.0F);
    CY_CHECK_LT(walked, 11.5F);
    CY_CHECK_NEAR(survey(mesh).blocked, 2.4F * 2.0F, 0.01F);
    CY_CHECK_EQ(survey(mesh).torn, 0U);

    CY_REQUIRE(mesh.remove_obstacle(*id).has_value());
    CY_CHECK_EQ(mesh.stats().polys, 4U);
    CY_CHECK_EQ(survey(mesh).blocked, 0.0F);
    CY_CHECK_EQ(survey(mesh).torn, 0U);
}

CY_TEST_CASE("a post that only touches a polygon leaves nothing of itself on its edges") {
    // REGRESSION. The sides of one that a polygon turned out not to be in had put corners on its
    // edges by then, which the next one cut along: polygons of no area, joined to nobody.
    NavMesh mesh = open_ground(1, true);
    for (const NavObstacleShape& shape :
         {post(0.0F, 15.0F, 1.3F), post(2.5F, 7.0F, 1.3F), box(9.5F, 15.0F, 2.5F, 3.0F),
          box(3.5F, 9.0F, 1.0F, 1.0F), post(2.5F, 8.5F, 1.3F)}) {
        CY_REQUIRE(mesh.add_obstacle(shape).has_value());
        CY_CHECK_EQ(survey(mesh).torn, 0U);
    }
}

CY_TEST_CASE("a side from corner to corner of a polygon cuts it in two") {
    // It puts no corner on any edge, and the tile is another one all the same.
    NavMesh mesh = open_ground(1, true);
    NavObstacleShape round = post(4.0F, 4.0F, 1.0F);
    // One of its slanted sides through (0, 8) and (8, 0), and the others past the ground.
    round.centre = Vec3{-20.0F, -1.0F, -20.0F};
    round.radius = 48.0F * 0.70710678F;
    CY_REQUIRE(mesh.add_obstacle(round).has_value());
    CY_CHECK_NEAR(survey(mesh).blocked, 32.0F, 0.1F);
    CY_CHECK_EQ(survey(mesh).torn, 0U);
}

CY_TEST_CASE("one that stands where four tiles meet cuts them all, and they stay joined") {
    NavMesh mesh = open_ground(1, true);
    const NavObstacleShape house = box(8.3F, 7.6F, 2.0F, 1.5F);
    CY_REQUIRE(mesh.add_obstacle(house).has_value());
    const Survey seen = survey(mesh);
    CY_CHECK_NEAR(seen.whole, kWide * kWide, 0.05F);
    CY_CHECK_NEAR(seen.blocked, 4.0F * 3.0F, 0.02F);
    CY_CHECK_EQ(seen.torn, 0U);
    CY_CHECK_GT(way_round(mesh, Vec3{4.0F, 0.0F, 7.6F}, Vec3{13.0F, 0.0F, 7.6F}, house), 9.0F);
}

CY_TEST_CASE("a post blocks its round and not the corners of the square about it") {
    NavMesh mesh = open_ground(1, true);
    CY_REQUIRE(mesh.add_obstacle(post(4.0F, 4.0F, 1.0F)).has_value());
    // An octagon about it: 3.31 square metres, for a circle of 3.14 and a square of 4.
    CY_CHECK_NEAR(survey(mesh).blocked, 3.314F, 0.02F);
    CY_CHECK_EQ(survey(mesh).torn, 0U);

    // REGRESSION. A small piece in a corner of the octagon has its centre out of the round, and
    // was left to be walked on.
    NavMesh finer = open_ground(3, true);
    CY_REQUIRE(finer.add_obstacle(post(1.5953F, 2.1518F, 1.3F)).has_value());
    CY_CHECK_NEAR(survey(finer).blocked, 3.314F * 1.3F * 1.3F, 0.02F);
}

CY_TEST_CASE("a link over a tile that is cut still leads where it did") {
    NavMesh mesh = open_ground(1, true);
    NavLink jump;
    jump.from = Vec3{1.0F, 0.0F, 1.0F};
    jump.to = Vec3{15.0F, 0.0F, 15.0F};
    const Expected<LinkId, Error> id = mesh.add_link(jump, Vec3{0.5F, 0.5F, 0.5F});
    CY_REQUIRE(id.has_value());
    CY_REQUIRE(mesh.add_obstacle(box(4.0F, 4.0F, 1.0F, 1.0F)).has_value());
    const PolyRef end = mesh.link(*id)->from_poly;
    CY_REQUIRE(mesh.poly(end) != nullptr);
    CY_CHECK_EQ(mesh.links_from(end).size(), usize{1});
}

CY_TEST_CASE("obstacles that come and go anywhere leave no torn edge and no wrong ground") {
    // Any number, over one another, on the borders, on lines that others cut: whatever a player
    // builds. By whole and by odd places, as a grid of half a metre puts sides on one line.
    std::mt19937 random(20261227U);  // NOLINT(bugprone-random-generator-seed)
    const auto any = [&random](u32 below) { return static_cast<u32>(random() % below); };
    for (u32 round = 0; round < 24U; ++round) {
        CY_TEST_INFO("round ", round);
        const u32 cells = 1U + any(3U);
        NavMesh mesh = open_ground(cells, true);
        const f32 grid = round % 2U == 0U ? 0.5F : 0.0371F;
        const auto place = [&](f32 low, f32 high) {
            const auto steps = static_cast<u32>((high - low) / grid);
            return low + (static_cast<f32>(any(steps)) * grid);
        };
        std::vector<ObstacleId> ids;
        std::vector<NavObstacleShape> shapes;
        for (u32 step = 0; step < 6U; ++step) {
            if (!ids.empty() && any(4U) == 0U) {
                CY_REQUIRE(mesh.remove_obstacle(ids.back()).has_value());
                ids.pop_back();
                shapes.pop_back();
            } else {
                shapes.push_back(any(4U) == 0U ? post(place(0.0F, kWide), place(0.0F, kWide), 1.3F)
                                               : box(place(0.0F, kWide), place(0.0F, kWide),
                                                     place(0.5F, 4.0F), place(0.5F, 4.0F)));
                const Expected<ObstacleId, Error> id = mesh.add_obstacle(shapes.back());
                CY_REQUIRE(id.has_value());
                ids.push_back(*id);
            }
            const Survey seen = survey(mesh);
            CY_CHECK_NEAR(seen.whole, kWide * kWide, 0.2F);
            CY_CHECK_EQ(seen.torn, 0U);
            // Each point of the ground is blocked when it is in one of them, and only then.
            for (u32 sample = 0; sample < 40U; ++sample) {
                const Vec3 at{place(0.0F, kWide) + 0.013F, 0.0F, place(0.0F, kWide) + 0.017F};
                bool in = false;
                bool near = false;
                for (const NavObstacleShape& shape : shapes) {
                    const f32 off = std::hypot(at.x - shape.centre.x, at.z - shape.centre.z);
                    const bool round_one = shape.radius > 0.0F;
                    in = in || shape.contains(at);
                    near = near || (round_one ? off > shape.radius - 0.03F &&
                                                    off < (shape.radius * 1.09F) + 0.03F
                                              : shape.bounds.expanded(0.03F).contains(at) &&
                                                    !shape.bounds.expanded(-0.03F).contains(at));
                }
                // What is blocked is of no area that anybody looks for.
                Vec3 nearest;
                const bool open =
                    mesh.find_nearest(at, Vec3{0.02F, 0.5F, 0.02F}, kAllAreas, nearest).valid();
                if (!near) {
                    CY_CHECK_EQ(open, !in);
                }
            }
        }
        for (const ObstacleId id : ids) {
            CY_REQUIRE(mesh.remove_obstacle(id).has_value());
        }
        CY_CHECK_EQ(mesh.stats().polys, 4U * cells * cells);
    }
}
