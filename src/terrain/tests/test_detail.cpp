// SPDX-License-Identifier: MIT
// The detail hierarchy and the choice of tiles for a camera.
//
// Cracks and popping are measured here. A crack is an edge of the drawn mesh with one triangle on
// it: the drawn tiles are welded by the bits of their positions, so any gap leaves one, whatever
// its size. Popping is how far the drawn surface moves on the screen between two frames of a
// flight.

#include <cy/test/test.h>

#include <cy/terrain/detail.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <tuple>
#include <vector>

#include "fixtures.h"

namespace test = cy::terrain::test;
using namespace cy::terrain;
using cy::f32;
using cy::u32;
using cy::u8;
using cy::usize;
using cy::Vec3;

namespace {

/// Hills of several sizes, so that every level has an error of its own.
[[nodiscard]] f32 hills(f32 x, f32 z) noexcept {
    return (22.0F * std::sin(x * 0.011F) * std::cos(z * 0.013F)) +
           (3.0F * std::sin((x * 0.09F) + (z * 0.05F))) + (0.35F * std::sin((x - z) * 0.7F));
}

/// A grid of level-0 tiles at a metre a quad, in the form a renderer holds one.
struct Ground {
    u32 tiles_x;
    u32 tiles_z;
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<u8> holes;

    Ground(u32 wide, u32 deep) : tiles_x(wide), tiles_z(deep) {
        for (u32 tile = 0; tile < wide * deep; ++tile) {
            positions.resize(positions.size() + kDetailTileVertices);
            normals.resize(positions.size());
            shape(tile, 0.0F);
        }
    }

    void shape(u32 tile, f32 raised) {
        for (u32 at = 0; at < kDetailTileVertices; ++at) {
            const u32 column = ((tile % tiles_x) * kTileQuads) + (at % kTileVerts);
            const u32 line = ((tile / tiles_x) * kTileQuads) + (at / kTileVerts);
            const auto x = static_cast<f32>(column);
            const auto z = static_cast<f32>(line);
            const usize to = (static_cast<usize>(tile) * kDetailTileVertices) + at;
            positions[to] = Vec3{x, hills(x, z) + raised, z};
            // Not a real normal: a value that says which vertex it was copied from.
            normals[to] = Vec3{x, static_cast<f32>(tile), z};
        }
    }

    void cut(u32 x, u32 z) {
        const usize row = usize{tiles_x} * kTileQuads;
        holes.resize(row * tiles_z * kTileQuads);
        holes[(z * row) + x] = 1;
    }

    [[nodiscard]] DetailLattice lattice() const {
        return {tiles_x,
                tiles_z,
                {positions.data(), positions.size()},
                {normals.data(), normals.size()},
                {holes.data(), holes.size()}};
    }
};

/// What one selection draws.
struct Drawn {
    std::vector<Vec3> vertices;
    std::vector<u32> triangles;
};

[[nodiscard]] Drawn draw(const Ground& ground, const DetailMesh& mesh,
                         cy::Span<const DetailPick> picks) {
    Drawn out;
    out.vertices = ground.positions;
    out.vertices.insert(out.vertices.end(), mesh.positions().begin(), mesh.positions().end());
    for (const DetailPick& pick : picks) {
        const DetailNode& node = mesh.nodes()[pick.node];
        cy::Array<u32> pattern(test::allocator());
        cy::Span<const u32> indices;
        if (node.open) {
            CY_CHECK_EQ(pick.coarser_edges, 0U);
            indices = mesh.open_indices().subspan(node.first_index, node.index_count);
        } else {
            CY_REQUIRE(append_edge_pattern(pick.coarser_edges, pattern).has_value());
            indices = pattern.span();
        }
        for (const u32 index : indices) {
            out.triangles.push_back((pick.node * kDetailTileVertices) + index);
        }
    }
    return out;
}

using Key = std::tuple<u32, u32, u32>;

[[nodiscard]] Key bits(const Vec3& at) {
    u32 words[3];
    std::memcpy(words, &at, sizeof(words));
    return {words[0], words[1], words[2]};
}

/// Edges with one triangle on them that are not on the terrain's border: the cracks, and the rims
/// of holes.
[[nodiscard]] u32 open_edges(const Ground& ground, const Drawn& drawn) {
    std::map<Key, u32> welded;
    std::vector<u32> name(drawn.vertices.size());
    for (const u32 index : drawn.triangles) {
        name[index] =
            welded.try_emplace(bits(drawn.vertices[index]), static_cast<u32>(welded.size()))
                .first->second;
    }
    std::vector<std::pair<u32, u32>> places(welded.size());
    for (const u32 index : drawn.triangles) {
        const Vec3& at = drawn.vertices[index];
        places[name[index]] = {static_cast<u32>(at.x), static_cast<u32>(at.z)};
    }
    std::vector<std::pair<u32, u32>> edges;
    for (usize at = 0; at < drawn.triangles.size(); at += 3) {
        const u32 corners[3] = {name[drawn.triangles[at]], name[drawn.triangles[at + 1]],
                                name[drawn.triangles[at + 2]]};
        if (corners[0] == corners[1] || corners[1] == corners[2] || corners[0] == corners[2]) {
            continue;
        }
        for (u32 side = 0; side < 3; ++side) {
            edges.emplace_back(std::minmax(corners[side], corners[(side + 1) % 3]));
        }
    }
    std::ranges::sort(edges);
    const u32 far_x = ground.tiles_x * kTileQuads;
    const u32 far_z = ground.tiles_z * kTileQuads;
    u32 open = 0;
    for (usize at = 0; at < edges.size();) {
        usize next = at;
        while (next < edges.size() && edges[next] == edges[at]) {
            ++next;
        }
        const auto [ax, az] = places[edges[at].first];
        const auto [bx, bz] = places[edges[at].second];
        const bool border =
            (ax == bx && (ax == 0 || ax == far_x)) || (az == bz && (az == 0 || az == far_z));
        open += (next - at == 1 && !border) ? 1U : 0U;
        CY_CHECK(next - at <= 2);
        at = next;
    }
    return open;
}

/// The drawn surface's height at every fine vertex, from the drawn triangles themselves.
[[nodiscard]] std::vector<f32> heights(const Ground& ground, const Drawn& drawn) {
    const u32 wide = (ground.tiles_x * kTileQuads) + 1;
    std::vector<f32> out(usize{wide} * ((ground.tiles_z * kTileQuads) + 1), -1.0e9F);
    for (usize at = 0; at < drawn.triangles.size(); at += 3) {
        const Vec3& a = drawn.vertices[drawn.triangles[at]];
        const Vec3& b = drawn.vertices[drawn.triangles[at + 1]];
        const Vec3& c = drawn.vertices[drawn.triangles[at + 2]];
        const f32 area = ((b.x - a.x) * (c.z - a.z)) - ((c.x - a.x) * (b.z - a.z));
        if (area == 0.0F) {
            continue;
        }
        const auto low_x = static_cast<u32>(std::min({a.x, b.x, c.x}));
        const auto high_x = static_cast<u32>(std::max({a.x, b.x, c.x}));
        const auto low_z = static_cast<u32>(std::min({a.z, b.z, c.z}));
        const auto high_z = static_cast<u32>(std::max({a.z, b.z, c.z}));
        for (u32 z = low_z; z <= high_z; ++z) {
            for (u32 x = low_x; x <= high_x; ++x) {
                const f32 px = static_cast<f32>(x) - a.x;
                const f32 pz = static_cast<f32>(z) - a.z;
                const f32 v = ((px * (c.z - a.z)) - ((c.x - a.x) * pz)) / area;
                const f32 w = (((b.x - a.x) * pz) - (px * (b.z - a.z))) / area;
                if (v >= 0.0F && w >= 0.0F && v + w <= 1.0F) {
                    out[(usize{z} * wide) + x] = a.y + (v * (b.y - a.y)) + (w * (c.y - a.y));
                }
            }
        }
    }
    return out;
}

/// The most pixels any point moves between two surfaces, seen from `eye` at the middle of a view.
[[nodiscard]] f32 worst_pixels(const Ground& ground, const std::vector<f32>& one,
                               const std::vector<f32>& other, const DetailView& view) {
    const u32 wide = (ground.tiles_x * kTileQuads) + 1;
    f32 worst = 0.0F;
    for (usize at = 0; at < one.size(); ++at) {
        const usize line = at / wide;
        const Vec3 point{static_cast<f32>(at % wide), one[at], static_cast<f32>(line)};
        const f32 moved = std::fabs(one[at] - other[at]);
        worst = std::max(worst, moved * view.pixels_per_radian / length(point - view.eye));
    }
    return worst;
}

[[nodiscard]] DetailMesh built(const Ground& ground) {
    DetailMesh mesh(test::allocator());
    CY_REQUIRE(mesh.build(ground.lattice()).has_value());
    return mesh;
}

[[nodiscard]] cy::Array<DetailPick> picked(const DetailMesh& mesh, const DetailView& view,
                                           const DetailPolicy& policy) {
    DetailSelection selection(test::allocator());
    cy::Array<DetailPick> picks(test::allocator());
    CY_REQUIRE(selection.select(mesh, view, policy, picks).has_value());
    return picks;
}

/// Coarse enough that a view over a few hundred metres has three levels in it.
constexpr DetailView kLow{Vec3{20.0F, 30.0F, 20.0F}, 60.0F};
constexpr DetailPolicy kLoose{1.0F, 0.0F, 0.15F};

}  // namespace

CY_TEST_CASE("the drawn tiles leave no crack between levels") {
    const Ground ground(4, 4);
    const DetailMesh mesh = built(ground);
    CY_CHECK_EQ(mesh.levels(), 3U);
    const cy::Array<DetailPick> picks = picked(mesh, kLow, kLoose);
    u32 at_level[3] = {};
    u32 stitched = 0;
    for (const DetailPick& pick : picks.span()) {
        ++at_level[mesh.nodes()[pick.node].coord.level];
        stitched += pick.coarser_edges != 0 ? 1U : 0U;
    }
    // Nothing is proved about a transition by a view that has none.
    CY_CHECK(at_level[0] > 0);
    CY_CHECK(at_level[1] > 0);
    CY_CHECK(stitched > 0);
    const Drawn drawn = draw(ground, mesh, picks.span());
    CY_CHECK_EQ(open_edges(ground, drawn), 0U);
    CY_CHECK(drawn.triangles.size() < ground.positions.size() * 6);
}

/// Flat but for the last tile of the first quarter, so that one tile alone needs full detail.
[[nodiscard]] Ground flat_ground(bool bumpy) {
    Ground ground(8, 8);
    for (usize at = 0; at < ground.positions.size(); ++at) {
        const usize inside = at % kDetailTileVertices;
        const bool rim = inside % kTileVerts == 0 || inside % kTileVerts == kTileQuads ||
                         inside / kTileVerts == 0 || inside / kTileVerts == kTileQuads;
        const bool bump = bumpy && !rim && at / kDetailTileVertices == 27 && inside % 2 == 1;
        ground.positions[at].y = bump ? 5.0F : 0.0F;
    }
    return ground;
}

/// By error alone, so flat ground is drawn as coarse as it can be.
constexpr DetailPolicy kErrorOnly{1.0F, 0.0F, 0.0F};
constexpr DetailView kAbove{Vec3{250.0F, 40.0F, 250.0F}, 400.0F};

CY_TEST_CASE("one detailed tile in flat ground brings its neighbours within a level of it") {
    const Ground ground = flat_ground(true);
    const DetailMesh mesh = built(ground);
    const cy::Array<DetailPick> picks = picked(mesh, kAbove, kErrorOnly);
    u32 coarsest = 0;
    bool full = false;
    for (const DetailPick& pick : picks.span()) {
        coarsest = std::max<u32>(coarsest, mesh.nodes()[pick.node].coord.level);
        full = full || pick.node == 27;
    }
    CY_CHECK(full);
    CY_CHECK(coarsest >= 2);
    CY_CHECK_EQ(open_edges(ground, draw(ground, mesh, picks.span())), 0U);
}

CY_TEST_CASE("a tile with a hole never meets a coarser one") {
    Ground ground = flat_ground(false);
    ground.cut(230, 230);
    const DetailMesh mesh = built(ground);
    const cy::Array<DetailPick> picks = picked(mesh, kAbove, kErrorOnly);
    const bool full =
        std::ranges::any_of(picks.span(), [](const DetailPick& pick) { return pick.node == 27; });
    CY_CHECK(full);
    CY_CHECK(picks.size() < 64U);
    // The hole's own rim, and nothing around the tile.
    CY_CHECK_EQ(open_edges(ground, draw(ground, mesh, picks.span())), 4U);
}

CY_TEST_CASE("a terrain that is not a power of two wide is covered once and has no crack") {
    const Ground ground(3, 2);
    const DetailMesh mesh = built(ground);
    const cy::Array<DetailPick> picks = picked(mesh, DetailView{Vec3{190, 60, 60}, 60.0F}, kLoose);
    u32 covered = 0;
    bool coarse = false;
    for (const DetailPick& pick : picks.span()) {
        const u32 level = mesh.nodes()[pick.node].coord.level;
        covered += 1U << (2U * level);
        coarse = coarse || level != 0;
    }
    CY_CHECK_EQ(covered, 6U);
    CY_CHECK(coarse);
    CY_CHECK_EQ(open_edges(ground, draw(ground, mesh, picks.span())), 0U);
}

CY_TEST_CASE("every edge pattern closes against a neighbour that drops every second vertex") {
    for (u32 pattern = 0; pattern < kEdgePatterns; ++pattern) {
        cy::Array<u32> indices(test::allocator());
        CY_REQUIRE(append_edge_pattern(pattern, indices).has_value());
        CY_REQUIRE_EQ(indices.size(), usize{kPatternIndices});
        u32 odd[kTileEdgeCount] = {};
        for (const u32 index : indices.span()) {
            const u32 i = index % kTileVerts;
            const u32 j = index / kTileVerts;
            odd[0] += (i == 0 && j % 2 == 1) ? 1U : 0U;
            odd[1] += (i == kTileQuads && j % 2 == 1) ? 1U : 0U;
            odd[2] += (j == 0 && i % 2 == 1) ? 1U : 0U;
            odd[3] += (j == kTileQuads && i % 2 == 1) ? 1U : 0U;
        }
        for (u32 edge = 0; edge < kTileEdgeCount; ++edge) {
            CY_CHECK_EQ(odd[edge] == 0, (pattern & (1U << edge)) != 0);
        }
    }
}

CY_TEST_CASE("the drawn surface stays within the policy's error of the full-detail one") {
    const Ground ground(4, 4);
    const DetailMesh mesh = built(ground);
    std::vector<u32> every(ground.positions.size() / kDetailTileVertices);
    cy::Array<DetailPick> fine(test::allocator());
    for (u32 tile = 0; tile < every.size(); ++tile) {
        CY_REQUIRE(fine.push_back(DetailPick{tile, 0}).has_value());
    }
    const std::vector<f32> full = heights(ground, draw(ground, mesh, fine.span()));
    const cy::Array<DetailPick> picks = picked(mesh, kLow, kLoose);
    const f32 worst =
        worst_pixels(ground, full, heights(ground, draw(ground, mesh, picks.span())), kLow);
    // Under the limit, and not by drawing everything: some of the error allowed is used.
    CY_CHECK(worst <= kLoose.max_error_pixels);
    CY_CHECK(worst > 0.1F * kLoose.max_error_pixels);
}

CY_TEST_CASE(
    "no change of level along a flight moves the surface by more than the policy's error") {
    const Ground ground(4, 4);
    const DetailMesh mesh = built(ground);
    DetailSelection selection(test::allocator());
    cy::Array<DetailPick> picks(test::allocator());
    std::vector<u32> last;
    std::vector<f32> before;
    u32 changes = 0;
    f32 worst = 0.0F;
    for (u32 frame = 0; frame < 120; ++frame) {
        DetailView view = kLow;
        view.eye.x += (5.0F * static_cast<f32>(frame)) - 200.0F;
        CY_REQUIRE(selection.select(mesh, view, kLoose, picks).has_value());
        std::vector<u32> now;
        for (const DetailPick& pick : picks.span()) {
            now.push_back((pick.node << 4U) | pick.coarser_edges);
        }
        if (now == last) {
            continue;
        }
        const std::vector<f32> after = heights(ground, draw(ground, mesh, picks.span()));
        if (!before.empty()) {
            ++changes;
            worst = std::max(worst, worst_pixels(ground, before, after, view));
        }
        before = after;
        last = now;
    }
    CY_CHECK(changes >= 3);
    // Each of the two surfaces is within the limit of the full one, on its own side of it.
    CY_CHECK(worst <= 2.0F * kLoose.max_error_pixels);
}

CY_TEST_CASE("a camera trembling at a limit does not make a tile alternate") {
    const Ground ground(4, 4);
    const DetailMesh mesh = built(ground);
    // Find where moving away merges a tile.
    const auto count = [&](f32 height) {
        return picked(mesh, DetailView{Vec3{128, height, 128}, 60.0F}, kLoose).size();
    };
    f32 low = 30.0F;
    f32 high = 2000.0F;
    CY_REQUIRE(count(low) > count(high));
    const usize near = count(low);
    while (high - low > 0.01F) {
        const f32 middle = (low + high) * 0.5F;
        (count(middle) == near ? low : high) = middle;
    }
    const auto changes = [&](f32 hysteresis) {
        DetailPolicy policy = kLoose;
        policy.hysteresis = hysteresis;
        DetailSelection selection(test::allocator());
        cy::Array<DetailPick> picks(test::allocator());
        usize last = 0;
        u32 changed = 0;
        for (u32 frame = 0; frame < 20; ++frame) {
            const DetailView view{Vec3{128, low + ((frame % 2 == 0) ? -0.5F : 0.5F), 128}, 60.0F};
            CY_REQUIRE(selection.select(mesh, view, policy, picks).has_value());
            changed += (frame != 0 && picks.size() != last) ? 1U : 0U;
            last = picks.size();
        }
        return changed;
    };
    CY_CHECK_EQ(changes(0.0F), 19U);
    CY_CHECK_EQ(changes(0.15F), 0U);
}

CY_TEST_CASE("the quad limit splits ground whose error is nothing") {
    Ground ground(2, 2);
    for (Vec3& at : ground.positions) {
        at.y = 0.0F;
    }
    const DetailMesh mesh = built(ground);
    const DetailView view{Vec3{64, 40, 64}, 1000.0F};
    CY_CHECK_EQ(picked(mesh, view, DetailPolicy{1.0F, 0.0F, 0.0F}).size(), usize{1});
    // A two-metre quad forty metres away is fifty pixels.
    CY_CHECK_EQ(picked(mesh, view, DetailPolicy{1.0F, 49.0F, 0.0F}).size(), usize{4});
    CY_CHECK_EQ(picked(mesh, view, DetailPolicy{1.0F, 51.0F, 0.0F}).size(), usize{1});
}

CY_TEST_CASE("a hole stays open near the camera, and no crack is left around its tile") {
    Ground ground(4, 4);
    // Against a tile's edge, where a stitched neighbour would show.
    ground.cut(63, 20);
    ground.cut(63, 21);
    const DetailMesh mesh = built(ground);
    CY_CHECK(mesh.nodes()[0].open);
    CY_CHECK(!mesh.nodes()[1].open);
    CY_CHECK_EQ(mesh.nodes()[0].index_count, kPatternIndices - 12U);
    const cy::Array<DetailPick> picks = picked(mesh, kLow, kLoose);
    const bool full =
        std::ranges::any_of(picks.span(), [](const DetailPick& pick) { return pick.node == 0; });
    CY_CHECK(full);
    // Two quads side by side have a rim of six edges.
    CY_CHECK_EQ(open_edges(ground, draw(ground, mesh, picks.span())), 6U);
}

CY_TEST_CASE("an update gives what a whole build gives, and names the tiles it wrote") {
    Ground ground(4, 3);
    ground.cut(70, 70);
    DetailMesh mesh = built(ground);
    ground.shape(5, 4.0F);
    ground.cut(200, 10);
    cy::Array<u32> touched(test::allocator());
    const u32 tiles[2] = {3, 5};
    CY_REQUIRE(mesh.update(ground.lattice(), tiles, touched).has_value());
    const DetailMesh whole = built(ground);

    const auto same = [](cy::Span<const Vec3> one, cy::Span<const Vec3> other) {
        return one.size() == other.size() &&
               std::memcmp(one.data(), other.data(), one.size() * sizeof(Vec3)) == 0;
    };
    CY_CHECK(same(mesh.positions(), whole.positions()));
    CY_CHECK(same(mesh.normals(), whole.normals()));
    CY_CHECK(std::ranges::equal(mesh.open_indices(), whole.open_indices()));
    for (usize at = 0; at < mesh.nodes().size(); ++at) {
        const DetailNode& one = mesh.nodes()[at];
        const DetailNode& other = whole.nodes()[at];
        CY_CHECK_EQ(one.error, other.error);
        CY_CHECK_EQ(one.open, other.open);
        CY_CHECK(bits(one.bounds.min) == bits(other.bounds.min));
        CY_CHECK(bits(one.bounds.max) == bits(other.bounds.max));
    }
    // Tiles 3 and 5 are under two different level-1 tiles, and level 2 is not whole.
    CY_CHECK_EQ(touched.size(), usize{2});
}

CY_TEST_CASE("a coarse tile's vertices are the full-detail ones where they stand") {
    const Ground ground(4, 4);
    const DetailMesh mesh = built(ground);
    for (usize at = 0; at < mesh.positions().size(); ++at) {
        const Vec3& place = mesh.positions()[at];
        CY_REQUIRE_EQ(place.y, hills(place.x, place.z));
        CY_REQUIRE_EQ(mesh.normals()[at].x, place.x);
        CY_REQUIRE_EQ(mesh.normals()[at].z, place.z);
        const auto in_block = static_cast<u32>(at % kDetailTileVertices);
        const u32 node = mesh.level_zero_count() + static_cast<u32>(at / kDetailTileVertices);
        const u32 source = mesh.source_vertex(node, in_block % kTileVerts, in_block / kTileVerts);
        CY_REQUIRE(bits(ground.positions[source]) == bits(place));
        CY_REQUIRE_EQ(ground.normals[source].y, mesh.normals()[at].y);
    }
}

CY_TEST_CASE("a lattice of the wrong size is refused") {
    Ground ground(2, 2);
    DetailMesh mesh(test::allocator());
    ground.normals.pop_back();
    CY_CHECK(!mesh.build(ground.lattice()).has_value());
    ground.normals.push_back(Vec3{});
    ground.holes.resize(3);
    CY_CHECK(!mesh.build(ground.lattice()).has_value());
}
