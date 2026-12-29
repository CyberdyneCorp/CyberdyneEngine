// Generating a tile from source geometry, over BOTH back ends. M8.b task 6.1.
//
// INTEGRATION, and deliberately: a case here voxelises a sixteen-metre tile at a quarter-metre cell
// twice over, which is four thousand columns and eight thousand triangles per build. The subject IS
// the voxelisation, so making it fit the unit tier's millisecond would mean measuring something
// else. Hard rule 7 of this milestone's brief, and the taxonomy in `testing-and-quality`.
//
// The point of this suite is the comparison. `navigation` fixes what generation must do — erode by
// the agent radius, reject a slope, honour the declared filters — and build.h provides two
// implementations of it. Every case here asks the same question of both, so a difference between
// them is a failure here rather than a surprise in whichever configuration nobody built.

#include <cy/core/memory/system_allocator.h>
#include <cy/navigation/build.h>
#include <cy/navigation/debug.h>
#include <cy/navigation/query.h>
#include <cy/navigation/recast.h>
#include <cy/test/test.h>

#include "nav_fixture.h"

using namespace cy;
using namespace cy::navigation;

namespace {

/// These cases bake as the tools do.
[[maybe_unused]] const bool kBakesWithRecast = (cy::navigation::use_recast(), true);

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::World);
}

constexpr f32 kExtent = 16.0F;
constexpr u32 kCells = 16;
constexpr f32 kStep = kExtent / static_cast<f32>(kCells);

/// A flat 16 m square of triangles at y = 0, with an optional square hole and an optional
/// near-vertical face. One helper so every case builds the same world and differs in one respect.
struct SourceMesh {
    Array<Vec3> vertices;
    Array<u32> indices;
    Array<u8> layer;
    Array<u8> tag;
    Array<AreaType> area;

    explicit SourceMesh(Allocator& alloc) noexcept
        : vertices(alloc), indices(alloc), layer(alloc), tag(alloc), area(alloc) {}

    [[nodiscard]] NavSourceGeometry geometry() const noexcept {
        return NavSourceGeometry{vertices.span(), indices.span(), layer.span(),
                                 tag.span(),      area.span(),    {}};
    }
};

void add_triangle(SourceMesh& mesh, Vec3 a, Vec3 b, Vec3 c, u8 layer, u8 tag,
                  AreaType area) noexcept {
    const u32 base = static_cast<u32>(mesh.vertices.size());
    CY_REQUIRE(mesh.vertices.push_back(a).has_value());
    CY_REQUIRE(mesh.vertices.push_back(b).has_value());
    CY_REQUIRE(mesh.vertices.push_back(c).has_value());
    for (u32 offset = 0; offset < 3; ++offset) {
        CY_REQUIRE(mesh.indices.push_back(base + offset).has_value());
    }
    CY_REQUIRE(mesh.layer.push_back(layer).has_value());
    CY_REQUIRE(mesh.tag.push_back(tag).has_value());
    CY_REQUIRE(mesh.area.push_back(area).has_value());
}

/// `hole` is a cell range that contributes no geometry, so the erosion has something to erode
/// against.
void add_ground(SourceMesh& mesh, u32 hole_first, u32 hole_last, u8 layer, u8 tag) noexcept {
    for (u32 row = 0; row < kCells; ++row) {
        for (u32 column = 0; column < kCells; ++column) {
            const bool in_hole = row >= hole_first && row <= hole_last && column >= hole_first &&
                                 column <= hole_last;
            if (in_hole) {
                continue;
            }
            const f32 x0 = static_cast<f32>(column) * kStep;
            const f32 x1 = x0 + kStep;
            const f32 z0 = static_cast<f32>(row) * kStep;
            const f32 z1 = z0 + kStep;
            // Wound so the normal points up: `cross(b - a, c - a).y > 0`. A ground plane wound the
            // other way is a ceiling, and every triangle of it is "steeper than the limit".
            add_triangle(mesh, Vec3{x0, 0.0F, z0}, Vec3{x1, 0.0F, z1}, Vec3{x1, 0.0F, z0}, layer,
                         tag, kAreaGround);
            add_triangle(mesh, Vec3{x0, 0.0F, z0}, Vec3{x0, 0.0F, z1}, Vec3{x1, 0.0F, z1}, layer,
                         tag, kAreaGround);
        }
    }
}

/// Six faces, wound outwards.
void add_box(SourceMesh& mesh, Vec3 lo, Vec3 hi) noexcept {
    const auto quad = [&mesh](Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
        add_triangle(mesh, a, b, c, 0, 0, kAreaGround);
        add_triangle(mesh, a, c, d, 0, 0, kAreaGround);
    };
    quad({lo.x, hi.y, lo.z}, {lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}, {hi.x, hi.y, lo.z});
    quad({lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z});
    quad({lo.x, lo.y, lo.z}, {lo.x, lo.y, hi.z}, {lo.x, hi.y, hi.z}, {lo.x, hi.y, lo.z});
    quad({hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {hi.x, lo.y, hi.z});
    quad({lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, lo.y, lo.z});
    quad({lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z});
}

[[nodiscard]] Aabb tile_bounds() noexcept {
    return Aabb::from_min_max(Vec3{0.0F, -1.0F, 0.0F}, Vec3{kExtent, 3.0F, kExtent});
}

[[nodiscard]] NavBuildParams params(NavBuildBackend backend, f32 radius) noexcept {
    NavBuildParams out;
    out.backend = backend;
    out.cell_size = 0.25F;
    out.cell_height = 0.2F;
    out.agent_radius = radius;
    out.agent_height = 2.0F;
    out.agent_max_climb = 0.4F;
    out.agent_max_slope_degrees = 45.0F;
    return out;
}

/// Both back ends. Every case asserts `report.backend` beside its own subject, so a failure says
/// which iteration produced it without a message the framework would print as an address.
struct Backend {
    NavBuildBackend value;
};

[[nodiscard]] bool on_mesh(const NavMesh& mesh, Vec3 point) noexcept {
    Vec3 nearest;
    return mesh.find_nearest(point, Vec3{0.4F, 1.0F, 0.4F}, kAllAreas, nearest).valid();
}

[[nodiscard]] NavMesh publish(NavTileData&& tile) noexcept {
    NavMesh mesh(allocator(), Name::intern("test.build"), kExtent);
    CY_REQUIRE(mesh.add_tile(std::move(tile)).has_value());
    return mesh;
}

}  // namespace

CY_TEST_CASE(
    "this build has Recast, and asking for it without it is refused rather than downgraded") {
    // The engine's own back end is always there; Recast is there when `CY_NAVIGATION` is on, which
    // is its default. Whichever this build is, the two branches below are the whole contract.
    NavBuildReport report;
    SourceMesh source(allocator());
    add_ground(source, kCells, kCells, 0, 0);

    const Expected<NavTileData, Error> forced =
        build_tile(allocator(), params(NavBuildBackend::Recast, 0.3F), source.geometry(),
                   TileCoord{0, 0, 0}, tile_bounds(), report);
    if (recast_available()) {
        CY_CHECK(forced.has_value());
        CY_CHECK_EQ(report.backend, NavBuildBackend::Recast);
    } else {
        CY_REQUIRE_FALSE(forced.has_value());
        CY_CHECK_EQ(forced.error().code, ErrorCode::Unsupported);
    }

    // `Automatic` never fails for want of a back end.
    const Expected<NavTileData, Error> automatic =
        build_tile(allocator(), params(NavBuildBackend::Automatic, 0.3F), source.geometry(),
                   TileCoord{0, 0, 0}, tile_bounds(), report);
    CY_CHECK(automatic.has_value());
    CY_CHECK_EQ(report.backend,
                recast_available() ? NavBuildBackend::Recast : NavBuildBackend::Engine);
}

CY_TEST_CASE("a flat square becomes a walkable tile a path crosses, on either back end") {
    Backend backends[2] = {{NavBuildBackend::Engine}, {NavBuildBackend::Recast}};
    for (const Backend& backend : backends) {
        if (backend.value == NavBuildBackend::Recast && !recast_available()) {
            continue;
        }
        NavBuildReport report;
        SourceMesh source(allocator());
        add_ground(source, kCells, kCells, 0, 0);
        Expected<NavTileData, Error> tile =
            build_tile(allocator(), params(backend.value, 0.3F), source.geometry(),
                       TileCoord{0, 0, 0}, tile_bounds(), report);
        CY_REQUIRE(tile.has_value());
        CY_CHECK_EQ(report.backend, backend.value);
        CY_CHECK_EQ(report.triangles_in, kCells * kCells * 2);
        CY_CHECK_EQ(report.triangles_filtered, 0U);
        CY_CHECK_EQ(report.triangles_steep, 0U);
        CY_CHECK_GT(report.polys, 0U);

        NavMesh mesh = publish(std::move(*tile));
        CY_CHECK(on_mesh(mesh, Vec3{8.0F, 0.0F, 8.0F}));

        PathCorridor corridor(allocator());
        const PathResult result = find_path(mesh, Vec3{2.0F, 0.0F, 2.0F}, Vec3{14.0F, 0.0F, 14.0F},
                                            Vec3{1.0F, 2.0F, 1.0F}, PathFilter{}, corridor);
        CY_CHECK(result.found);
        CY_CHECK_FALSE(result.partial);
    }
}

CY_TEST_CASE("the agent radius erodes the walkable surface away from a hole, on either back end") {
    // `navigation`: "WHEN the agent radius is 0.5 m THEN the walkable surface SHALL be shrunk by
    // that distance from obstacles, so a path's centre line is always traversable."
    //
    // The hole spans cells 6..9, which is x and z in [6, 10). A point at 5.5 is half a metre from
    // its western edge: inside the mesh for a thin agent, outside it for a wide one.
    Backend backends[2] = {{NavBuildBackend::Engine}, {NavBuildBackend::Recast}};
    for (const Backend& backend : backends) {
        if (backend.value == NavBuildBackend::Recast && !recast_available()) {
            continue;
        }
        NavBuildReport thin_report;
        NavBuildReport wide_report;
        SourceMesh source(allocator());
        add_ground(source, 6, 9, 0, 0);

        Expected<NavTileData, Error> thin =
            build_tile(allocator(), params(backend.value, 0.05F), source.geometry(),
                       TileCoord{0, 0, 0}, tile_bounds(), thin_report);
        Expected<NavTileData, Error> wide =
            build_tile(allocator(), params(backend.value, 1.5F), source.geometry(),
                       TileCoord{0, 0, 0}, tile_bounds(), wide_report);
        CY_REQUIRE(thin.has_value());
        CY_REQUIRE(wide.has_value());
        CY_CHECK_EQ(thin_report.backend, backend.value);
        CY_CHECK_EQ(wide_report.backend, backend.value);

        NavMesh thin_mesh = publish(std::move(*thin));
        NavMesh wide_mesh = publish(std::move(*wide));
        CY_CHECK(on_mesh(thin_mesh, Vec3{5.5F, 0.0F, 8.0F}));
        CY_CHECK_FALSE(on_mesh(wide_mesh, Vec3{5.5F, 0.0F, 8.0F}));
        // The hole itself is outside both.
        CY_CHECK_FALSE(on_mesh(thin_mesh, Vec3{8.0F, 0.0F, 8.0F}));
        // Far from the hole, the wide agent still has ground.
        CY_CHECK(on_mesh(wide_mesh, Vec3{2.0F, 0.0F, 2.0F}));
    }
}

CY_TEST_CASE("an agent is kept its radius from a wall whose top is flat, on either back end") {
    // REGRESSION. The engine's back end took the top of a wall for ground like any other, so the
    // ground at its foot had no hole beside it and was not eroded: a wall of 0.9 m kept an agent of
    // 0.4 m off 0.6 m of it. And a radius of exactly one cell eroded nothing from any obstacle.
    Backend backends[2] = {{NavBuildBackend::Engine}, {NavBuildBackend::Recast}};
    for (const Backend& backend : backends) {
        if (backend.value == NavBuildBackend::Recast && !recast_available()) {
            continue;
        }
        SourceMesh source(allocator());
        add_ground(source, kCells, kCells, 0, 0);
        add_box(source, Vec3{7.55F, -0.2F, 4.0F}, Vec3{8.45F, 2.4F, 12.0F});
        NavBuildParams built = params(backend.value, 0.4F);
        built.cell_size = 0.4F;
        built.agent_height = 1.8F;
        NavBuildReport report;
        Expected<NavTileData, Error> tile = build_tile(allocator(), built, source.geometry(),
                                                       TileCoord{0, 0, 0}, tile_bounds(), report);
        CY_REQUIRE(tile.has_value());
        const NavMesh mesh = publish(std::move(*tile));
        const auto on_ground = [&mesh](f32 x) {
            Vec3 nearest;
            return mesh
                .find_nearest(Vec3{x, 0.0F, 8.0F}, Vec3{0.01F, 0.5F, 0.01F}, kAllAreas, nearest)
                .valid();
        };
        for (const f32 x : {7.3F, 7.5F, 7.7F, 8.0F, 8.3F, 8.5F, 8.7F}) {
            CY_CHECK_FALSE(on_ground(x));
        }
        CY_CHECK(on_ground(6.0F));
        CY_CHECK(on_ground(10.0F));
        // Nor does anybody stand on top: it is narrower than they are.
        Vec3 nearest;
        CY_CHECK_FALSE(
            mesh.find_nearest(Vec3{8.0F, 2.4F, 8.0F}, Vec3{1.0F, 0.5F, 1.0F}, kAllAreas, nearest)
                .valid());
    }
}

CY_TEST_CASE("a face steeper than the slope limit contributes nothing, on either back end") {
    Backend backends[2] = {{NavBuildBackend::Engine}, {NavBuildBackend::Recast}};
    for (const Backend& backend : backends) {
        if (backend.value == NavBuildBackend::Recast && !recast_available()) {
            continue;
        }
        SourceMesh source(allocator());
        add_ground(source, kCells, kCells, 0, 0);
        // A near-vertical shelf over the ground at (12, 12): far too steep to stand on, and high
        // enough that it is not a step.
        add_triangle(source, Vec3{12.0F, 0.0F, 12.0F}, Vec3{13.0F, 0.0F, 12.0F},
                     Vec3{12.02F, 2.5F, 12.0F}, 0, 0, kAreaGround);

        NavBuildReport report;
        Expected<NavTileData, Error> tile =
            build_tile(allocator(), params(backend.value, 0.3F), source.geometry(),
                       TileCoord{0, 0, 0}, tile_bounds(), report);
        CY_REQUIRE(tile.has_value());
        CY_CHECK_EQ(report.backend, backend.value);
        CY_CHECK_EQ(report.triangles_steep, 1U);
        NavMesh mesh = publish(std::move(*tile));
        // Nothing stands 2.5 m up: the shelf produced no polygon.
        Vec3 nearest;
        CY_CHECK_FALSE(
            mesh.find_nearest(Vec3{12.0F, 2.5F, 12.0F}, Vec3{0.3F, 0.3F, 0.3F}, kAllAreas, nearest)
                .valid());
    }
}

CY_TEST_CASE("layer, tag and volume filters drop triangles before either back end sees them") {
    SourceMesh source(allocator());
    add_ground(source, kCells, kCells, 0, 0);
    // A second, higher floor on layer 1 and tag 2.
    for (u32 row = 0; row < 4; ++row) {
        for (u32 column = 0; column < 4; ++column) {
            const f32 x0 = static_cast<f32>(column) * kStep;
            const f32 z0 = static_cast<f32>(row) * kStep;
            add_triangle(source, Vec3{x0, 2.5F, z0}, Vec3{x0 + kStep, 2.5F, z0 + kStep},
                         Vec3{x0 + kStep, 2.5F, z0}, 1, 2, kAreaGround);
            add_triangle(source, Vec3{x0, 2.5F, z0}, Vec3{x0, 2.5F, z0 + kStep},
                         Vec3{x0 + kStep, 2.5F, z0 + kStep}, 1, 2, kAreaGround);
        }
    }
    const u32 upper = 4 * 4 * 2;

    NavBuildParams by_layer = params(NavBuildBackend::Engine, 0.3F);
    by_layer.layers = u64{1};  // layer 0 only
    NavBuildReport report;
    CY_REQUIRE(build_tile(allocator(), by_layer, source.geometry(), TileCoord{0, 0, 0},
                          tile_bounds(), report)
                   .has_value());
    CY_CHECK_EQ(report.triangles_filtered, upper);

    NavBuildParams by_tag = params(NavBuildBackend::Engine, 0.3F);
    by_tag.tags = u64{1};  // tag 0 only
    CY_REQUIRE(build_tile(allocator(), by_tag, source.geometry(), TileCoord{0, 0, 0}, tile_bounds(),
                          report)
                   .has_value());
    CY_CHECK_EQ(report.triangles_filtered, upper);

    const Aabb exclude = Aabb::from_min_max(Vec3{-1.0F, 2.0F, -1.0F}, Vec3{20.0F, 4.0F, 20.0F});
    NavBuildParams by_volume = params(NavBuildBackend::Engine, 0.3F);
    by_volume.exclude_volumes = Span<const Aabb>(&exclude, 1);
    CY_REQUIRE(build_tile(allocator(), by_volume, source.geometry(), TileCoord{0, 0, 0},
                          tile_bounds(), report)
                   .has_value());
    CY_CHECK_EQ(report.triangles_filtered, upper);

    // And with no filter at all, nothing is dropped.
    CY_REQUIRE(build_tile(allocator(), params(NavBuildBackend::Engine, 0.3F), source.geometry(),
                          TileCoord{0, 0, 0}, tile_bounds(), report)
                   .has_value());
    CY_CHECK_EQ(report.triangles_filtered, 0U);
}

CY_TEST_CASE("a degenerate request is refused with a diagnostic rather than allocated") {
    SourceMesh source(allocator());
    add_ground(source, kCells, kCells, 0, 0);
    NavBuildReport report;

    NavBuildParams zero_cell = params(NavBuildBackend::Engine, 0.3F);
    zero_cell.cell_size = 0.0F;
    const Expected<NavTileData, Error> no_cell = build_tile(
        allocator(), zero_cell, source.geometry(), TileCoord{0, 0, 0}, tile_bounds(), report);
    CY_REQUIRE_FALSE(no_cell.has_value());
    CY_CHECK_EQ(no_cell.error().code, ErrorCode::InvalidArgument);

    NavBuildParams tiny_cell = params(NavBuildBackend::Engine, 0.3F);
    tiny_cell.cell_size = 0.0005F;
    const Expected<NavTileData, Error> too_many = build_tile(
        allocator(), tiny_cell, source.geometry(), TileCoord{0, 0, 0}, tile_bounds(), report);
    CY_REQUIRE_FALSE(too_many.has_value());
    CY_CHECK_EQ(too_many.error().code, ErrorCode::OutOfRange);
}

CY_TEST_CASE("tile rebuild diagnostics measure voxelisation time") {
    SourceMesh source(allocator());
    add_ground(source, kCells, kCells, 0, 0);
    NavBuildReport report;
    NavMetrics metrics;
    const auto tile =
        build_tile(allocator(), params(NavBuildBackend::Engine, 0.3F), source.geometry(),
                   TileCoord{0, 0, 0}, tile_bounds(), report, &metrics);
    CY_REQUIRE(tile.has_value());
    CY_CHECK_GT(report.duration_ns, 0U);
    const NavStatistics stats = metrics.snapshot();
    CY_CHECK_EQ(stats.tile_rebuilds, 1U);
    CY_CHECK_EQ(stats.tile_rebuild_time_ns, report.duration_ns);
    CY_CHECK_GT(stats.mean_rebuild_ms(), 0.0);
}

CY_TEST_CASE("find_under is the floor that a place is over, and not one that is nearer uphill") {
    // Two floors that rise by a half to the east, three metres over one another, and no quad
    // between four and six metres.
    NavMesh mesh(allocator(), Name::intern("test.nav"), 8.0F);
    NavTileData data(allocator());
    for (const f32 floor : {0.0F, 3.0F}) {
        for (const f32 west : {0.0F, 2.0F, 6.0F}) {
            NavPoly poly;
            poly.first_corner = static_cast<u32>(data.corners().size());
            poly.corner_count = 4;
            poly.cost = 1.0F;
            CY_REQUIRE(data.polys().push_back(poly).has_value());
            for (const Vec3 corner : {Vec3{west, 0, 0}, Vec3{west + 2.0F, 0, 0},
                                      Vec3{west + 2.0F, 0, 8}, Vec3{west, 0, 8}}) {
                CY_REQUIRE(data.corners().push_back(static_cast<u32>(data.vertices().size())));
                CY_REQUIRE(
                    data.vertices().push_back(corner + Vec3{0, floor + (corner.x * 0.5F), 0}));
            }
        }
    }
    data.finalise();
    CY_REQUIRE(mesh.add_tile(std::move(data)).has_value());
    constexpr Vec3 kStraightUnder{0.01F, 2.0F, 0.01F};
    Vec3 at;
    for (const f32 x : {0.5F, 1.0F, 2.0F, 3.0F, 7.0F}) {
        for (const f32 above : {-1.0F, 0.0F, 1.0F, 2.0F, 4.0F}) {
            CY_TEST_INFO("at ", x, " and ", above, " over the lower floor");
            const f32 floor = (x * 0.5F) + (above < 1.5F ? 0.0F : 3.0F);
            CY_CHECK(
                mesh.find_under(Vec3{x, (x * 0.5F) + above, 4.0F}, kStraightUnder, kAllAreas, at)
                    .valid());
            CY_CHECK_LT(length(at - Vec3{x, floor, 4.0F}), 1e-4F);
        }
    }
    // Over the gap there is none, and the nearest is across to its edge, not up.
    CY_CHECK_FALSE(mesh.find_under(Vec3{4.4F, 2.0F, 4.0F}, kStraightUnder, kAllAreas, at).valid());
    CY_CHECK(
        mesh.find_under(Vec3{4.4F, 3.4F, 4.0F}, Vec3{0.5F, 2.0F, 0.5F}, kAllAreas, at).valid());
    CY_CHECK_LT(length(at - Vec3{4.0F, 2.0F, 4.0F}), 1e-4F);
    // The other side of the gap is as high as this, and further across.
    CY_CHECK(
        mesh.find_under(Vec3{4.9F, 3.0F, 4.0F}, Vec3{1.5F, 1.5F, 1.5F}, kAllAreas, at).valid());
    CY_CHECK_LT(length(at - Vec3{4.0F, 2.0F, 4.0F}), 1e-4F);
    // And too far under it is not under it.
    CY_CHECK_FALSE(mesh.find_under(Vec3{1.0F, 6.0F, 4.0F}, kStraightUnder, kAllAreas, at).valid());
}

CY_TEST_CASE("find_nearest looks only at the polygons its extents reach") {
    // REGRESSION. It measured the distance to every polygon of a tile, and two hundred agents ask
    // it twice a tick for the height they stand at: seventeen milliseconds of a tick on a 96 m map.
    // The case's CPU budget is the check: each of its lookups is over a tile of 4,096 polygons.
    NavMesh mesh(allocator(), Name::intern("test.nav"), 64.0F);
    CY_REQUIRE(
        mesh.add_tile(testing::grid_tile(allocator(), TileCoord{0, 0, 0}, 64.0F, 64)).has_value());
    u32 astray = 0;
    for (u32 index = 0; index < 20000; ++index) {
        const Vec3 point{0.5F + static_cast<f32>(index % 63), 0.3F,
                         0.5F + static_cast<f32>(index % 61)};
        Vec3 nearest;
        const PolyRef found = mesh.find_nearest(point, Vec3{0.4F, 1.0F, 0.4F}, kAllAreas, nearest);
        astray += found.valid() && length(nearest - Vec3{point.x, 0.0F, point.z}) < 1e-4F ? 0U : 1U;
    }
    CY_CHECK_EQ(astray, 0U);
}
