// SPDX-License-Identifier: MIT
// Obstacles that cut the mesh to their outline: `NavMesh::set_carving`. What is under one is
// blocked and nothing else is, every edge still has the polygon across it, over a tile's border
// too, and an obstacle that is taken away leaves the mesh as it was baked.

#include <cy/core/memory/system_allocator.h>
#include <cy/navigation/navmesh.h>
#include <cy/navigation/query.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <random>
#include <utility>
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

/// The least that `keep_obstacles` asks of an archive: values one after another, as they are.
class Tape {
public:
    void rewind() { reading_ = true; }
    [[nodiscard]] bool reading() const { return reading_; }
    static void refuse() { CY_CHECK_MESSAGE(false, "the mesh refused its own obstacles"); }

    template <class... T>
    void operator()(T&... values) {
        (one(values), ...);
    }

    template <class T, class Blank, class Each>
    void list(Array<T>& values, const Blank& blank, const Each& each) {
        auto count = static_cast<u32>(values.size());
        one(count);
        if (reading_) {
            values.clear();
            while (values.size() < count) {
                CY_REQUIRE(values.push_back(blank()).has_value());
            }
        }
        for (T& value : values) {
            each(value);
        }
    }

private:
    template <class T>
    void one(T& value) {
        if (!reading_) {
            const auto* const from = reinterpret_cast<const u8*>(&value);
            bytes_.insert(bytes_.end(), from, from + sizeof(T));
            return;
        }
        CY_REQUIRE(place_ + sizeof(T) <= bytes_.size());
        std::copy_n(bytes_.data() + place_, sizeof(T), reinterpret_cast<u8*>(&value));
        place_ += sizeof(T);
    }

    std::vector<u8> bytes_;
    usize place_ = 0;
    bool reading_ = false;
};

/// Every polygon in its place: its corners, and which polygon of which tile is across each edge.
[[nodiscard]] std::vector<f32> laid_out(const NavMesh& mesh) {
    std::vector<f32> out;
    each_polygon(mesh, [&](PolyRef ref) {
        Vec3 corners[kMaxPolyVertices];
        const u32 count = mesh.poly_vertices(ref, corners, kMaxPolyVertices);
        const Span<const PolyRef> beside = mesh.poly_neighbours(ref);
        out.push_back(static_cast<f32>(mesh.effective_area(ref)));
        for (u32 edge = 0; edge < count; ++edge) {
            const PolyRef next = beside[edge];
            out.insert(out.end(), {corners[edge].x, corners[edge].y, corners[edge].z,
                                   next.valid() ? static_cast<f32>(next.tile()) : -1.0F,
                                   next.valid() ? static_cast<f32>(next.poly()) : -1.0F});
        }
    });
    return out;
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

namespace {

constexpr u32 kSide = 3;

/// Ground of three tiles a side, of `cells` by `cells` polygons, with holes in it.
[[nodiscard]] NavTileData holed_tile(TileCoord at, u32 cells) {
    return testing::grid_tile_where(allocator(), at, kTile, cells, [&](u32 row, u32 column) {
        return (((row * 7U) + (column * 5U) + static_cast<u32>(at.x + (3 * at.z))) % 13U) != 0U;
    });
}

void add_ground(NavMesh& mesh, u32 cells) {
    for (u32 index = 0; index < kSide * kSide; ++index) {
        const TileCoord at{static_cast<i32>(index % kSide), static_cast<i32>(index / kSide), 0};
        CY_REQUIRE(mesh.add_tile(holed_tile(at, cells)).has_value());
    }
}

/// What a tile holds, bit for bit, but for how often it was made: that is in every reference.
[[nodiscard]] bool same_tile(const NavMesh& a, const NavMesh& b, u32 slot) {
    const Span<const Vec3> places = a.tile_vertices(slot);
    const Span<const u32> corners = a.tile_corners(slot);
    if (a.tile_poly_count(slot) != b.tile_poly_count(slot) ||
        !std::ranges::equal(places, b.tile_vertices(slot)) ||
        !std::ranges::equal(corners, b.tile_corners(slot))) {
        return false;
    }
    const auto same_neighbour = [](PolyRef one, PolyRef other) {
        return one.valid() == other.valid() && one.tile() == other.tile() &&
               one.poly() == other.poly();
    };
    for (u32 index = 0; index < a.tile_poly_count(slot); ++index) {
        const PolyRef one = a.tile_poly(slot, index);
        const PolyRef other = b.tile_poly(slot, index);
        if (a.poly(one)->first_corner != b.poly(other)->first_corner ||
            a.poly(one)->corner_count != b.poly(other)->corner_count ||
            !(a.poly(one)->centre == b.poly(other)->centre) ||
            a.effective_area(one) != b.effective_area(other) ||
            !std::ranges::equal(a.poly_neighbours(one), b.poly_neighbours(other), same_neighbour)) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] u32 differing(const NavMesh& a, const NavMesh& b) {
    u32 differ = 0;
    for (u32 slot = 0; slot < a.tile_capacity(); ++slot) {
        differ += same_tile(a, b, slot) ? 0U : 1U;
    }
    return differ;
}

/// A mesh of that ground that had the obstacles of `mesh` before it had any tile.
[[nodiscard]] NavMesh made_anew(const NavMesh& mesh, u32 cells) {
    NavMesh out(allocator(), Name::intern("test.carve.anew"), kTile);
    out.set_carving(true);
    for (u32 id = 0; id < mesh.obstacle_capacity(); ++id) {
        if (mesh.obstacle(id) != nullptr) {
            CY_REQUIRE(out.add_obstacle(*mesh.obstacle(id)).has_value());
        }
    }
    add_ground(out, cells);
    return out;
}

/// The polygons of `mesh` as they are, given to a mesh that joins every edge of them itself.
[[nodiscard]] NavMesh joined_anew(const NavMesh& mesh) {
    NavMesh out(allocator(), Name::intern("test.carve.joined"), kTile);
    for (u32 slot = 0; slot < mesh.tile_capacity(); ++slot) {
        NavTileData data(allocator());
        data.coord = mesh.tile_coord(slot);
        CY_REQUIRE(data.vertices().append(mesh.tile_vertices(slot)).has_value());
        CY_REQUIRE(data.corners().append(mesh.tile_corners(slot)).has_value());
        for (u32 index = 0; index < mesh.tile_poly_count(slot); ++index) {
            CY_REQUIRE(data.polys().push_back(*mesh.poly(mesh.tile_poly(slot, index))).has_value());
        }
        CY_REQUIRE(out.add_tile(std::move(data)).has_value());
    }
    return out;
}

[[nodiscard]] f64 cheapest(u32 times, const auto& work) {
    f64 least = 1e9;
    for (u32 time = 0; time < times; ++time) {
        const f64 before = testing::cpu_millis();
        work();
        least = std::min(least, testing::cpu_millis() - before);
    }
    return least;
}

}  // namespace

CY_TEST_CASE("whatever came and went, the mesh is the one made with what stands there now") {
    std::mt19937 random(20261228U);  // NOLINT(bugprone-random-generator-seed)
    const auto any = [&random](u32 below) { return static_cast<u32>(random() % below); };
    constexpr f32 kWhole = static_cast<f32>(kSide) * kTile;
    for (u32 round = 0; round < 4U; ++round) {
        CY_TEST_INFO("round ", round);
        const u32 cells = 1U + (3U * (round % 3U));
        const f32 grid = round % 2U == 0U ? 0.5F : 0.0371F;
        const auto place = [&](f32 low, f32 high) {
            return low + (static_cast<f32>(any(static_cast<u32>((high - low) / grid))) * grid);
        };
        NavMesh mesh(allocator(), Name::intern("test.carve"), kTile);
        mesh.set_carving(true);
        add_ground(mesh, cells);
        for (u32 step = 0; step < 25U; ++step) {
            const u32 gone = any(9U);
            if (mesh.obstacle(gone) != nullptr) {
                CY_REQUIRE(mesh.remove_obstacle(gone).has_value());
            } else {
                const f32 x = place(0.0F, kWhole);
                const f32 z = place(0.0F, kWhole);
                CY_REQUIRE(mesh.add_obstacle(any(4U) == 0U
                                                 ? post(x, z, 1.3F)
                                                 : box(x, z, place(0.5F, 4.0F), place(0.5F, 4.0F)))
                               .has_value());
            }
            CY_REQUIRE_EQ(differing(mesh, made_anew(mesh, cells)), 0U);
        }
    }
}

CY_TEST_CASE("a tile cut again takes the same corners from one that is not") {
    // Six on one edge of the middle tile, from the houses on the right, which touch it. Then the
    // house on the left has the middle one cut again and leaves the right one alone.
    NavMesh mesh(allocator(), Name::intern("test.carve"), kTile);
    mesh.set_carving(true);
    add_ground(mesh, 1);
    CY_REQUIRE(mesh.add_obstacle(box(18.0F, 10.1F, 2.0F, 0.53F)).has_value());
    CY_REQUIRE(mesh.add_obstacle(box(18.0F, 14.1F, 2.0F, 0.71F)).has_value());
    CY_REQUIRE(mesh.add_obstacle(box(18.0F, 12.2F, 2.0F, 0.37F)).has_value());
    CY_REQUIRE(mesh.add_obstacle(box(6.0F, 12.3F, 1.2F, 1.17F)).has_value());
    CY_CHECK_EQ(differing(mesh, made_anew(mesh, 1)), 0U);
}

CY_TEST_CASE("a cut tile is joined as one whose every edge is looked at") {
    NavMesh mesh(allocator(), Name::intern("test.carve"), kTile);
    mesh.set_carving(true);
    add_ground(mesh, 10);
    for (const NavObstacleShape& shape :
         {box(8.3F, 7.6F, 3.0F, 2.5F), post(12.1F, 12.0F, 1.7F), box(16.0F, 4.0F, 1.0F, 1.0F),
          box(9.0F, 9.0F, 0.1F, 6.0F), post(3.03F, 20.0F, 0.2F)}) {
        CY_REQUIRE(mesh.add_obstacle(shape).has_value());
        const NavMesh joined = joined_anew(mesh);
        for (u32 slot = 0; slot < mesh.tile_capacity(); ++slot) {
            for (u32 index = 0; index < mesh.tile_poly_count(slot); ++index) {
                const auto ours = mesh.poly_neighbours(mesh.tile_poly(slot, index));
                const auto theirs = joined.poly_neighbours(joined.tile_poly(slot, index));
                CY_REQUIRE(std::ranges::equal(ours, theirs, {}, &PolyRef::poly, &PolyRef::poly));
                CY_REQUIRE(std::ranges::equal(ours, theirs, {}, &PolyRef::valid, &PolyRef::valid));
            }
        }
    }
}

CY_TEST_CASE("a house that comes or goes costs what lies along its walls, not its tiles") {
    // REGRESSION. The four tiles that it touches were taken apart, put together and joined anew,
    // with 1,600 polygons each: 7 ms of a tick for a barracks on the strategy game's map.
    // Against the time that adding those tiles takes, for any machine.
    constexpr u32 kFine = 40;
    NavMesh plain = open_ground(kFine, false);
    const f64 tiles = cheapest(3, [&] {
        for (i32 index = 0; index < 4; ++index) {
            CY_REQUIRE(plain
                           .add_tile(testing::grid_tile(allocator(), {index % 2, index / 2, 0},
                                                        kTile, kFine))
                           .has_value());
        }
    });
    NavMesh mesh = open_ground(kFine, true);
    const f64 house = cheapest(3, [&] {
        const auto id = mesh.add_obstacle(box(8.1F, 7.9F, 2.25F, 2.0F));
        CY_REQUIRE(id.has_value());
        CY_REQUIRE(mesh.remove_obstacle(*id).has_value());
    });
    CY_TEST_MESSAGE("a house there and back ", house, " ms, its four tiles ", tiles, " ms");
    CY_CHECK_LT(house, tiles);
}

CY_TEST_CASE("a clear line is one that never leaves the mesh, over tiles, holes and areas") {
    // Two tiles of 8 x 8 quads with holes in them. Whatever the line, it is clear only when every
    // point of it is on the mesh, and refused only when some point is off it or at a hole's edge.
    NavMesh mesh(allocator(), Name::intern("test.nav"), 8.0F);
    const auto holed = [](u32 row, u32 column) noexcept {
        return ((row * 5U) + (column * 3U)) % 11U != 0U;
    };
    for (const i32 x : {0, 1}) {
        CY_REQUIRE(mesh.add_tile(testing::grid_tile_where(allocator(), {x, 0, 0}, 8.0F, 8, holed)));
    }
    constexpr Vec3 kHere{0.001F, 1.0F, 0.001F};
    const auto point = [](u32 index) noexcept {
        return Vec3{0.05F + (static_cast<f32>((index * 7919U) % 1590U) * 0.01F), 0.0F,
                    0.05F + (static_cast<f32>((index * 104729U) % 790U) * 0.01F)};
    };
    u32 clear = 0;
    u32 refused = 0;
    for (u32 index = 0; index < 400; ++index) {
        const Vec3 from = point(index);
        const Vec3 to = point((index * 31U) + 5U);
        Vec3 end;
        const bool granted = clear_line(mesh, from, to, kHere, kAllAreas, end);
        bool on = true;
        bool well_on = true;
        for (u32 step = 0; step <= 160; ++step) {
            const Vec3 at = from + ((to - from) * (static_cast<f32>(step) / 160.0F));
            Vec3 nearest;
            on = on && mesh.find_nearest(at, kHere, kAllAreas, nearest).valid();
            for (const Vec3 beside : {Vec3{0.02F, 0.0F, 0.02F}, Vec3{-0.02F, 0.0F, 0.02F},
                                      Vec3{0.02F, 0.0F, -0.02F}, Vec3{-0.02F, 0.0F, -0.02F}}) {
                well_on =
                    well_on && mesh.find_nearest(at + beside, kHere, kAllAreas, nearest).valid();
            }
        }
        const bool wrongly_granted = granted && !on;
        const bool wrongly_refused = !granted && well_on;
        CY_CHECK_FALSE(wrongly_granted);
        CY_CHECK_FALSE(wrongly_refused);
        clear += granted ? 1U : 0U;
        refused += granted ? 0U : 1U;
    }
    CY_CHECK(clear > 40);
    CY_CHECK(refused > 40);

    // An area that the walker may not enter is as good as a hole.
    NavMesh open(allocator(), Name::intern("test.nav"), 8.0F);
    for (const i32 x : {0, 1}) {
        CY_REQUIRE(open.add_tile(testing::grid_tile(allocator(), {x, 0, 0}, 8.0F, 4)));
    }
    Vec3 end;
    const Vec3 from{1.0F, 0.0F, 1.0F};
    const Vec3 to{15.0F, 0.0F, 6.0F};
    CY_CHECK(clear_line(open, from, to, kHere, kAllAreas, end));
    CY_CHECK_FALSE(clear_line(open, from, to, kHere, kAllAreas & ~area_bit(kAreaGround), end));
}

CY_TEST_CASE("a mesh that is given its obstacles back is the one it was, polygon for polygon") {
    // A path among several as short as each other is the one whose polygons come first, so an
    // agent on a mesh that is only as good goes another way.
    std::mt19937 dice(7);  // NOLINT(bugprone-random-generator-seed)
    std::uniform_real_distribution<f32> place(1.0F, kWide - 1.0F);
    std::uniform_real_distribution<f32> half(0.3F, 2.0F);
    for (u32 round = 0; round < 12; ++round) {
        CY_TEST_INFO("round ", round);
        NavMesh first = open_ground(1U + (round % 3U), true);
        std::vector<ObstacleId> there;
        for (u32 step = 0; step < 10; ++step) {
            if (step % 4U == 3U) {
                CY_REQUIRE(first.remove_obstacle(there.front()).has_value());
                there.erase(there.begin());
                continue;
            }
            const auto added = first.add_obstacle(
                step % 3U == 2U ? post(place(dice), place(dice), half(dice))
                                : box(place(dice), place(dice), half(dice), half(dice)));
            CY_REQUIRE(added.has_value());
            there.push_back(*added);
        }
        Tape tape;
        first.keep_obstacles(tape);
        tape.rewind();
        NavMesh second = open_ground(1U + (round % 3U), true);
        second.keep_obstacles(tape);
        CY_CHECK_EQ(second.version(), first.version());
        CY_CHECK(laid_out(second) == laid_out(first));
    }
}
