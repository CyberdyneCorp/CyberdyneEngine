// SPDX-License-Identifier: MIT
// integration.rts_map_plants — the RTS map's trees and bushes as content/vegetation's.
//
// What it asserts, of the map and the plants the build cooked:
//
//   a crown hides no more      every shape a map's species is drawn as is, at the scale the map
//                              draws it, as tall as the kit's mesh was and over as much ground,
//                              and not stretched out of its own shape
//   the boulders stay          a species with no plant is not drawn as one
//   a level a distance         near is the finest, far the cards, a lower tier never finer
//   casters                    a level coarser than the picture's; off screen, a caster alone; out
//                              of the sun's map, none

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "map_format.h"
#include "map_load.h"
#include "plant_draw.h"

namespace {

namespace map = sample::rts::map;
namespace plants = sample::plants;
using cy::f32;
using cy::u16;
using cy::u32;
using cy::Vec2;
using cy::Vec3;
using cy::rendering::DrawSurface;

struct Geometry {
    std::vector<Vec3> positions;
    std::vector<u16> normals;
    std::vector<Vec2> uvs;
    std::vector<Vec2> places;
    std::vector<u32> indices;

    [[nodiscard]] plants::Streams streams() noexcept {
        return {&positions, &normals, &uvs, &places, &indices};
    }
};

[[nodiscard]] bool caster(const DrawSurface& draw) noexcept {
    return (draw.set_flags & cy::render::kInstanceShadowOnly) != 0U;
}

/// The level the first of `draws` that is a caster, or is not, is drawn at; -1 without one.
[[nodiscard]] int level_of(const plants::Mesh& mesh, const std::vector<DrawSurface>& draws,
                           bool casters) {
    const auto found = std::ranges::find_if(
        draws, [casters](const DrawSurface& draw) { return caster(draw) == casters; });
    if (found == draws.end()) {
        return -1;
    }
    const auto after = std::ranges::upper_bound(mesh.level_parts, found->surface);
    return static_cast<int>(after - mesh.level_parts.begin()) - 1;
}

[[nodiscard]] std::vector<DrawSurface> draws_at(const plants::Mesh& mesh, f32 coverage,
                                                plants::Sight sight = {},
                                                const plants::Detail& detail = {}) {
    std::vector<DrawSurface> out;
    u32 level = 0;
    // Settled: a cross-fade is over after the coverage has stood still.
    for (u32 frame = 0; frame < 4U; ++frame) {
        plants::choose_draws(mesh, coverage, sight, detail, level, out);
    }
    return out;
}

}  // namespace

CY_TEST_CASE("the RTS map's trees hide no more of a unit than the kit's did") {
    map::MapContent content;
    map::LoadReport report;
    std::string detail;
    CY_REQUIRE(map::load_map(cy::system_allocator(cy::MemoryDomain::Assets), CY_RTS_MAP_PACKAGE,
                             content, report, detail, map::LayerTexels::Blocks)
                   .has_value());
    plants::PlantDraw draw;
    CY_REQUIRE(draw.load(CY_RTS_MAP_PLANTS, true).has_value());
    Geometry geometry;
    u32 grown = 0;
    for (const map::FoliageSpecies& species : content.foliage.species) {
        const map::MeshRange& kit = content.props.meshes[species.mesh];
        const std::vector<plants::Mesh> shapes = draw.append(species.name, geometry.streams());
        CY_CHECK_EQ(shapes.empty(), species.name == "boulder");
        for (const plants::Mesh& shape : shapes) {
            const Vec3 scale = plants::scale_to_fill(shape.low, shape.high, kit.min, kit.max);
            const Vec3 size = cy::cwise_mul(shape.high - shape.low, scale);
            const Vec3 was = kit.max - kit.min;
            const f32 height = shape.high.y * scale.y / kit.max.y;
            const f32 ground = size.x * size.z / (was.x * was.z);
            CY_TEST_MESSAGE(species.name, ": ", scale.x, " wide by ", scale.y, " tall");
            CY_CHECK_LE(std::fabs(height - 1.0F), 0.001F);
            CY_CHECK_LE(std::fabs(ground - 1.0F), 0.001F);
            // Not squashed or stretched out of its own shape.
            CY_CHECK_LE(scale.x / scale.y, 1.8F);
            CY_CHECK_GE(scale.x / scale.y, 0.8F);
            ++grown;
        }
    }
    CY_CHECK_GE(grown, 3U);
}

CY_TEST_CASE("a plant's draws follow its distance, the tier and what can see it") {
    plants::PlantDraw draw;
    CY_REQUIRE(draw.load(CY_RTS_MAP_PLANTS, true).has_value());
    Geometry geometry;
    const std::vector<plants::Mesh> shapes = draw.append("pine", geometry.streams());
    CY_REQUIRE(!shapes.empty());
    const plants::Mesh& fir = shapes[0];
    CY_REQUIRE_EQ(fir.chain.size(), std::size_t{3});

    CY_CHECK_EQ(level_of(fir, draws_at(fir, 0.9F), false), 0);
    CY_CHECK_EQ(level_of(fir, draws_at(fir, 0.2F), false), 1);
    CY_CHECK_EQ(level_of(fir, draws_at(fir, 0.02F), false), 2);
    // One coarser in the sun's map, and the last has none coarser.
    CY_CHECK_EQ(level_of(fir, draws_at(fir, 0.9F), true), 1);
    CY_CHECK_EQ(level_of(fir, draws_at(fir, 0.02F), true), 2);

    // From overhead the cards are never the picture, only the shadow.
    const plants::Detail overhead{1.0F, 1U, 1U};
    CY_CHECK_EQ(level_of(fir, draws_at(fir, 0.02F, {}, overhead), false), 1);
    CY_CHECK_EQ(level_of(fir, draws_at(fir, 0.02F, {}, overhead), true), 2);
    CY_CHECK_EQ(level_of(fir, draws_at(fir, 0.9F, {}, overhead), false), 0);

    const plants::Detail low{0.5F, 2U};
    CY_CHECK_EQ(level_of(fir, draws_at(fir, 0.16F, {}, low), false), 2);
    CY_CHECK_EQ(level_of(fir, draws_at(fir, 0.9F, {}, plants::Detail{1.0F, 2U}), true), 2);

    const std::vector<DrawSurface> behind = draws_at(fir, 0.2F, plants::Sight{false, true});
    CY_CHECK(!behind.empty());
    CY_CHECK(std::ranges::all_of(behind, &caster));
    const std::vector<DrawSurface> unlit = draws_at(fir, 0.2F, plants::Sight{true, false});
    CY_CHECK(!unlit.empty());
    CY_CHECK(std::ranges::none_of(unlit, &caster));
    CY_CHECK(draws_at(fir, 0.2F, plants::Sight{false, false}).empty());
}
