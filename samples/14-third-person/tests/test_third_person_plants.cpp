// SPDX-License-Identifier: MIT
// integration.third_person_plants — the cooked trees and bushes the hillside is drawn with.
//
// What it asserts: every species of content/vegetation reads back; each level is cheaper than the
// one before it and the last is a card or two; every index and texture coordinate is inside what it
// indexes; a leaf's mips keep the share of it that its own first level has; and a file cut short or
// altered is refused. And that the breeze the trees and the grass share moves a leaf no faster
// after an hour than at the start.

#include <cy/foliage/wind.h>
#include <cy/rendering/foliage_surface/coverage_mips.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "breeze.h"
#include "plant_set.h"

namespace {

namespace plants = sample::plants;
namespace foliage = cy::rendering::foliage;
using cy::f32;
using cy::Span;
using cy::u32;
using cy::u8;
using cy::usize;

/// The coverage each mip of `image` has at the leaf's cutoff, down to `smallest` texels a side.
[[nodiscard]] std::vector<f32> coverages(const plants::Image& image, u32 smallest) {
    std::vector<f32> out;
    usize at = 0;
    for (u32 level = 0; std::min(image.width, image.height) >> level >= smallest; ++level) {
        const usize bytes = usize{image.width >> level} * (image.height >> level) * 4U;
        out.push_back(foliage::alpha_coverage(Span<const u8>(image.mips.data() + at, bytes),
                                              plants::kLeafCutoff));
        at += bytes;
    }
    return out;
}

[[nodiscard]] bool cheaper_each_level(const plants::Shape& shape) {
    for (usize level = 1; level < shape.levels.size(); ++level) {
        if (shape.levels[level].triangles() * 2U > shape.levels[level - 1U].triangles()) {
            return false;
        }
    }
    return shape.levels.size() >= 2U && shape.levels.back().triangles() <= 12U;
}

[[nodiscard]] bool inside(const plants::Species& species) {
    const bool indexed = std::ranges::all_of(
        species.indices, [&](u32 index) { return index < species.vertices.size(); });
    const bool placed = std::ranges::all_of(species.vertices, [](const plants::Vertex& vertex) {
        return std::fabs(cy::length(vertex.normal) - 1.0F) < 0.01F && vertex.place.height >= 0.0F &&
               vertex.place.height <= 1.0F && vertex.place.radial <= 1.0F;
    });
    return indexed && placed;
}

}  // namespace

CY_TEST_CASE("the cooked plants: levels, indices, and leaves that keep their cover far away") {
    plants::PlantSet set;
    CY_REQUIRE(plants::load_plant_set(CY_THIRD_PERSON_PLANTS, set).has_value());
    for (const char* name : {"fir", "broadleaf", "shrub", "fern"}) {
        const plants::Species* species = set.find(name);
        CY_REQUIRE(species != nullptr);
        CY_REQUIRE(!species->shapes.empty());
        CY_CHECK(inside(*species));
        CY_CHECK(std::ranges::all_of(species->shapes, &cheaper_each_level));
        CY_REQUIRE(species->materials[0].leaf);
        CY_REQUIRE_NE(species->materials[0].detail, plants::kNoImage);
        const std::vector<f32> cover = coverages(set.images[species->materials[0].colour], 16);
        CY_REQUIRE(cover.size() > usize{4});
        const auto [low, high] = std::ranges::minmax(cover);
        CY_TEST_MESSAGE(name, ": the leaf covers ", cover[0], ", its mips ", low, " to ", high);
        CY_CHECK_LE(high - cover[0], 0.03F);
        CY_CHECK_LE(cover[0] - low, 0.03F);
    }
}

/// The furthest the tip of a leaf moves in one frame, over two gusts from `first`.
[[nodiscard]] f32 fastest_move(cy::u64 first) {
    cy::foliage::SpeciesDeclaration species;
    species.wind_amplitude = 0.035F;
    species.stiffness = 0.35F;
    const cy::foliage::FoliageInstance instance;
    const cy::foliage::VertexParameters tip{1.0F, 1.0F, 0.25F};
    const auto offset = [&](cy::u64 frame) {
        const sample::plants::Breeze breeze = sample::plants::breeze_at(frame);
        cy::foliage::ClusterWind wind;
        wind.wind = breeze.wind;
        wind.detail = cy::foliage::WindDetail::Leaf;
        return cy::foliage::evaluate_response(species, wind, instance, tip, breeze.seconds).offset;
    };
    f32 fastest = 0.0F;
    for (cy::u64 frame = first; frame < first + 1200U; ++frame) {
        fastest = std::max(fastest, cy::length(offset(frame + 1U) - offset(frame)));
    }
    return fastest;
}

CY_TEST_CASE("the breeze shakes a leaf no harder after an hour than at the start") {
    const f32 at_first = fastest_move(0);
    CY_REQUIRE(at_first > 0.0F);
    // The last twenty seconds before the clock wraps, the wrap among them.
    constexpr cy::u64 kBeforeWrap = cy::u64{80} * 60U;
    const f32 later = fastest_move((cy::u64{10} * 60U * 60U) + kBeforeWrap);
    const f32 last = fastest_move((cy::u64{60} * 60U * 60U) + kBeforeWrap);
    CY_TEST_MESSAGE("a leaf's furthest move in a frame: ", at_first, ", ", later, ", ", last);
    CY_CHECK_LE(later, at_first * 1.25F);
    CY_CHECK_LE(last, at_first * 1.25F);
}

CY_TEST_CASE("a plant set cut short or altered is refused") {
    std::vector<u8> bytes;
    CY_REQUIRE(plants::read_file(CY_THIRD_PERSON_PLANTS, bytes).has_value());
    plants::PlantSet set;
    const auto accepts = [&set](const std::vector<u8>& from) {
        return plants::read_plant_set(Span<const u8>(from.data(), from.size()), set).has_value();
    };
    CY_CHECK(accepts(bytes));
    std::vector<u8> altered = bytes;
    altered.pop_back();
    CY_CHECK(!accepts(altered));
    altered = bytes;
    altered.push_back(0U);
    CY_CHECK(!accepts(altered));
    // The last index of the last plant, sent far outside its part.
    altered = bytes;
    altered[altered.size() - 2U] = 0xFFU;
    CY_CHECK(!accepts(altered));
    altered = bytes;
    altered[0] = 'X';
    CY_CHECK(!accepts(altered));
}
