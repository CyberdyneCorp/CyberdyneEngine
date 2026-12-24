// SPDX-License-Identifier: MIT
// Painted foliage stored placed: what is read back stands where it stood, species nothing grew of
// are left out, and a payload that is not whole or not consistent is refused.

#include <cy/test/test.h>

#include <cy/foliage/painting_store.h>
#include <cy/terrain/stack.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "fixtures.h"

namespace test = cy::foliage::test;
using cy::Span;
using cy::u32;
using cy::u8;
using cy::usize;
using namespace cy::foliage;

namespace {

const std::vector<std::string> kKeys{"fir", "fern", "shrub", "grass"};
/// "FPNT", the version and the count of species.
constexpr usize kSpeciesAt = 12;
/// A species' record after its key's length and its key.
constexpr usize kSpeciesBytes = 4 + 17;
constexpr usize kUsedKeyBytes = 3 + 4 + 5;  // fir, fern, grass
/// The count of clusters, then the first.
constexpr usize kClustersAt = kSpeciesAt + (3 * kSpeciesBytes) + kUsedKeyBytes;
constexpr usize kFirstCluster = kClustersAt + 4;
constexpr usize kFirstPlant = kFirstCluster + 32;
constexpr usize kSlotInPlant = 13;

[[nodiscard]] PaintSpecies plant(const std::string& key, float spacing) {
    return PaintSpecies{species_id(key.c_str()), false, spacing, 0.8F, 1.2F, 5.0F};
}

/// Hills with two woods and a meadow on them. Shrubs are listed and none is painted.
[[nodiscard]] PaintedFoliage authored() {
    cy::terrain::RegionDescription region;
    region.extent = 128.0F;
    cy::terrain::ModifierStack stack(test::allocator(), cy::terrain::region_layout(region), 11);
    cy::terrain::TerrainGenerator hills;
    hills.base_height = 20.0F;
    hills.octaves = 2;
    hills.amplitude = 6.0F;
    hills.period = 48.0F;
    stack.set_generator(hills);
    const auto ground = cy::terrain::evaluate_region(test::allocator(), stack, region);
    CY_REQUIRE(ground.has_value());

    PaintSpecies grass;
    grass.id = species_id("grass");
    grass.grass = true;
    const std::vector<PaintSpecies> species{plant("fir", 3.0F), plant("fern", 1.0F),
                                            plant("shrub", 2.0F), grass};
    const std::vector<PaintDab> dabs{{40.0F, 40.0F, 1.0F}, {90.0F, 70.0F, 1.0F}};
    std::vector<PaintStroke> strokes;
    for (const auto& [which, dab] : {std::pair{0U, 0U}, {1U, 1U}, {3U, 1U}}) {
        PaintStroke stroke;
        stroke.species = which;
        stroke.radius = 18.0F;
        stroke.first_dab = dab;
        stroke.dab_count = 1;
        strokes.push_back(stroke);
    }
    PaintedFoliage painted(test::allocator());
    CY_REQUIRE(painted
                   .update({77,
                            {species.data(), species.size()},
                            {strokes.data(), strokes.size()},
                            {dabs.data(), dabs.size()}},
                           RegionGround(region, *ground))
                   .has_value());
    return painted;
}

[[nodiscard]] cy::Array<u8> stored(const PaintedFoliage& painted) {
    cy::Array<u8> bytes(test::allocator());
    CY_REQUIRE(write_painted(painted, {kKeys.data(), kKeys.size()}, bytes).has_value());
    return bytes;
}

/// A plant and all that says where and how it is drawn, whatever slot its species has.
struct Standing {
    SpeciesId species;
    FoliageInstance raw;
    cy::world::WorldVec3d at;
    float scale = 0.0F;
};

[[nodiscard]] std::vector<Standing> standing(const PaintedFoliage& painted) {
    std::vector<Standing> out;
    for (const PaintedFoliage::Cluster& cluster : painted.clusters()) {
        for (const FoliageInstance& raw : cluster.plants.instances()) {
            const SpeciesId id = cluster.plants.species_at(raw.species_slot);
            const auto listed = std::ranges::find(painted.species(), id, &PaintSpecies::id);
            CY_REQUIRE(listed != painted.species().end());
            out.push_back({id, raw, cluster.plants.bounds().decode(raw),
                           PaintedFoliage::scale_of(*listed, raw)});
        }
    }
    return out;
}

[[nodiscard]] bool same(const Standing& a, const Standing& b) noexcept {
    return a.species == b.species && a.raw == b.raw && a.at.x == b.at.x && a.at.y == b.at.y &&
           a.at.z == b.at.z && a.scale == b.scale;
}

[[nodiscard]] bool refused(Span<const u8> bytes) {
    return !read_painted(test::allocator(), bytes).has_value();
}

[[nodiscard]] bool refused_with(const cy::Array<u8>& bytes, usize at, u8 value) {
    cy::Array<u8> copy(test::allocator());
    CY_REQUIRE(copy.append(bytes.span()).has_value());
    CY_REQUIRE(copy[at] != value);
    copy[at] = value;
    return refused(copy.span());
}

}  // namespace

CY_TEST_CASE("foliage store: every plant and patch stands where it stood") {
    const PaintedFoliage was = authored();
    const cy::Array<u8> bytes = stored(was);
    const auto read = read_painted(test::allocator(), bytes.span());
    CY_REQUIRE(read.has_value());
    const PaintedFoliage& now = read->painted;

    const std::vector<Standing> before = standing(was);
    const std::vector<Standing> after = standing(now);
    CY_REQUIRE(before.size() > 200U);
    CY_CHECK(std::ranges::equal(before, after, same));
    CY_CHECK_EQ(now.plant_count(), was.plant_count());
    CY_REQUIRE(was.grass().size() > 0U);
    CY_REQUIRE_EQ(now.grass().size(), was.grass().size());
    for (u32 patch = 0; patch < was.grass().size(); ++patch) {
        CY_CHECK(now.grass().patch(patch) == was.grass().patch(patch));
        CY_CHECK(now.grass().patch_origin(patch).x == was.grass().patch_origin(patch).x);
        CY_CHECK(now.grass().patch_origin(patch).z == was.grass().patch_origin(patch).z);
    }
    CY_CHECK(now.revision() != 0U);
}

CY_TEST_CASE("foliage store: only the species that grew are named") {
    const PaintedFoliage was = authored();
    const cy::Array<u8> bytes = stored(was);
    const auto read = read_painted(test::allocator(), bytes.span());
    CY_REQUIRE(read.has_value());
    const std::vector<std::string> keys(read->keys.begin(), read->keys.end());
    CY_CHECK(keys == std::vector<std::string>{"fir", "fern", "grass"});
    CY_REQUIRE_EQ(read->painted.counts().size(), usize{3});
    CY_CHECK_EQ(read->painted.counts()[0].grown, was.counts()[0].grown);
    CY_CHECK_EQ(read->painted.counts()[1].grown, was.counts()[1].grown);
    CY_CHECK_EQ(read->painted.counts()[2].grown, was.counts()[3].grown);
}

CY_TEST_CASE("foliage store: the same foliage is the same bytes, and nothing painted is stored") {
    CY_CHECK(std::ranges::equal(stored(authored()), stored(authored())));
    const PaintedFoliage none(test::allocator());
    cy::Array<u8> bytes(test::allocator());
    CY_REQUIRE(write_painted(none, {}, bytes).has_value());
    const auto read = read_painted(test::allocator(), bytes.span());
    CY_REQUIRE(read.has_value());
    CY_CHECK_EQ(read->painted.plant_count(), 0U);
    CY_CHECK(read->keys.empty());
}

CY_TEST_CASE("foliage store: a payload that is not whole or not consistent is refused") {
    const cy::Array<u8> bytes = stored(authored());
    CY_REQUIRE_FALSE(refused(bytes.span()));
    for (const usize length :
         {usize{0}, usize{9}, kSpeciesAt + 6, kClustersAt + 2, kFirstPlant + 5, bytes.size() - 1}) {
        CY_CHECK(refused(bytes.span().subspan(0, length)));
    }
    CY_CHECK(refused_with(bytes, 0, 0));                           // not foliage
    CY_CHECK(refused_with(bytes, 4, 9));                           // another version
    CY_CHECK(refused_with(bytes, 8, 17));                          // too many species
    CY_CHECK(refused_with(bytes, kSpeciesAt, 0));                  // one without a name
    CY_CHECK(refused_with(bytes, kClustersAt + 3, 0x7F));          // more clusters than bytes
    CY_CHECK(refused_with(bytes, kFirstCluster + 3, 0x7F));        // a cluster nowhere
    CY_CHECK(refused_with(bytes, kFirstCluster + 23, 0x7F));       // above no ground
    CY_CHECK(refused_with(bytes, kFirstCluster + 27, 0x7F));       // more plants than bytes
    CY_CHECK(refused_with(bytes, kFirstPlant + kSlotInPlant, 3));  // of no listed species
    CY_CHECK(refused_with(bytes, kFirstPlant + kSlotInPlant, 2));  // a tree that is grass

    cy::Array<u8> longer(test::allocator());
    CY_REQUIRE(longer.append(bytes.span()).has_value());
    CY_REQUIRE(longer.push_back(0).has_value());
    CY_CHECK(refused(longer.span()));
}
