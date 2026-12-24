// SPDX-License-Identifier: MIT
// Painted foliage: strokes over a terrain region the engine evaluated. What a stroke grows and what
// an erase takes, that the result depends on the request alone and not on the edits before it, that
// plants stand on the triangles the region is drawn with and follow a sculpt, what refused the
// rest, and that an edit places again only the clusters it reaches.

#include <cy/test/test.h>

#include <cy/foliage/painting.h>
#include <cy/terrain/stack.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>
#include <vector>

#include "fixtures.h"

namespace test = cy::foliage::test;
using cy::f32;
using cy::f64;
using cy::Span;
using cy::u32;
using cy::u64;
using cy::usize;
using cy::Vec3;
using namespace cy::foliage;

namespace {

constexpr f64 kExtent = 128.0;
constexpr u32 kFir = 0;
constexpr u32 kFern = 1;
constexpr u32 kGrass = 2;

[[nodiscard]] cy::terrain::RegionDescription region() noexcept {
    cy::terrain::RegionDescription out;
    out.terrain = 3;
    out.tiles = 2;
    out.extent = static_cast<f32>(kExtent);
    return out;
}

/// Ground an author shaped, kept as the editor's session keeps it.
class Ground {
public:
    /// `relief` metres of noise over a base of 20.
    explicit Ground(f32 relief = 0.0F) : snapshot_(test::allocator()) {
        generator_.base_height = 20.0F;
        generator_.octaves = relief > 0.0F ? 2U : 0U;
        generator_.amplitude = relief;
        generator_.period = 48.0F;
        rebuild();
    }

    void brush(cy::terrain::BrushOp op, f64 x, f64 z, f32 radius, f32 amount = 1.0F) {
        cy::terrain::Modifier modifier;
        modifier.kind = cy::terrain::ModifierKind::Brush;
        modifier.brush = op;
        modifier.radius = radius;
        modifier.amplitude = amount;
        modifier.falloff = 0.2F;
        modifier.bounds = {x, z, x, z};
        edits_.push_back({modifier, {x, z, 1.0F}});
        rebuild();
    }

    [[nodiscard]] RegionGround read() const noexcept { return {region(), snapshot_}; }
    [[nodiscard]] const cy::terrain::RegionSnapshot& snapshot() const noexcept { return snapshot_; }

private:
    void rebuild() {
        cy::terrain::ModifierStack stack(test::allocator(), cy::terrain::region_layout(region()),
                                         11);
        stack.set_generator(generator_);
        for (const auto& [modifier, dab] : edits_) {
            const auto index = stack.add(modifier);
            CY_REQUIRE(index.has_value());
            CY_REQUIRE(stack.add_brush(*index, {&dab, 1}).has_value());
        }
        CY_REQUIRE(
            cy::terrain::update_region(test::allocator(), stack, region(), snapshot_).has_value());
    }

    cy::terrain::TerrainGenerator generator_;
    cy::terrain::RegionSnapshot snapshot_;
    std::vector<std::pair<cy::terrain::Modifier, cy::terrain::BrushPoint>> edits_;
};

/// A request built stroke by stroke.
struct Strokes {
    std::vector<PaintSpecies> species{
        PaintSpecies{species_id("fir"), false, 3.0F, 0.8F, 1.2F, 3.0F},
        PaintSpecies{species_id("fern"), false, 1.0F, 0.7F, 1.3F, 8.0F},
        PaintSpecies{species_id("grass"), true},
    };
    std::vector<PaintStroke> strokes;
    std::vector<PaintDab> dabs;
    u64 seed = 77;

    PaintStroke& add(PaintOp op, u32 which, f32 radius, f32 density,
                     const std::vector<PaintDab>& at) {
        PaintStroke stroke;
        stroke.species = which;
        stroke.op = op;
        stroke.radius = radius;
        stroke.density = density;
        stroke.falloff = 0.25F;
        stroke.first_dab = static_cast<u32>(dabs.size());
        stroke.dab_count = static_cast<u32>(at.size());
        dabs.insert(dabs.end(), at.begin(), at.end());
        return strokes.emplace_back(stroke);
    }
    PaintStroke& paint(u32 which, f32 radius, f32 density, const std::vector<PaintDab>& at) {
        return add(PaintOp::Paint, which, radius, density, at);
    }
    PaintStroke& erase(u32 which, f32 radius, f32 density, const std::vector<PaintDab>& at) {
        return add(PaintOp::Erase, which, radius, density, at);
    }

    [[nodiscard]] PaintRequest request() const noexcept {
        return PaintRequest{seed,
                            {species.data(), species.size()},
                            {strokes.data(), strokes.size()},
                            {dabs.data(), dabs.size()}};
    }
};

const std::vector<PaintDab> kMiddle{{64.0F, 64.0F, 1.0F}};

struct Plant {
    SpeciesId species;
    FoliageInstance raw;
    cy::world::WorldVec3d at;
};

[[nodiscard]] std::vector<Plant> plants_of(const PaintedFoliage& painted,
                                           SpeciesId only = SpeciesId{}) {
    std::vector<Plant> out;
    for (const PaintedFoliage::Cluster& cluster : painted.clusters()) {
        for (const FoliageInstance& raw : cluster.plants.instances()) {
            const SpeciesId species = cluster.plants.species_at(raw.species_slot);
            if (!only.is_valid() || species == only) {
                out.push_back({species, raw, cluster.plants.bounds().decode(raw)});
            }
        }
    }
    return out;
}

[[nodiscard]] PaintedFoliage grow(const Strokes& strokes, const Ground& ground) {
    PaintedFoliage painted(test::allocator());
    CY_REQUIRE(painted.update(strokes.request(), ground.read()).has_value());
    return painted;
}

/// Every byte an evaluation makes, but for how it came to be made.
[[nodiscard]] bool same(const PaintedFoliage& a, const PaintedFoliage& b) {
    if (a.clusters().size() != b.clusters().size() || a.grass().size() != b.grass().size()) {
        return false;
    }
    for (usize index = 0; index < a.clusters().size(); ++index) {
        const auto left = a.clusters()[index].plants.instances();
        const auto right = b.clusters()[index].plants.instances();
        if (a.clusters()[index].key != b.clusters()[index].key ||
            !std::ranges::equal(left, right)) {
            return false;
        }
    }
    for (u32 patch = 0; patch < a.grass().size(); ++patch) {
        if (a.grass().patch(patch) != b.grass().patch(patch)) {
            return false;
        }
    }
    return std::ranges::equal(a.counts(), b.counts());
}

[[nodiscard]] f64 from_middle(const Plant& plant) noexcept {
    return std::hypot(plant.at.x - 64.0, plant.at.z - 64.0);
}

[[nodiscard]] bool stands_in(const Plant& plant, const std::vector<Plant>& all) {
    return std::ranges::any_of(all, [&](const Plant& other) {
        return other.species == plant.species && std::abs(other.at.x - plant.at.x) < 0.01 &&
               std::abs(other.at.z - plant.at.z) < 0.01;
    });
}

}  // namespace

CY_TEST_CASE("a stroke grows its species under the brush and nowhere else") {
    const Ground ground;
    Strokes strokes;
    strokes.paint(kFir, 20.0F, 1.0F, kMiddle);
    const PaintedFoliage painted = grow(strokes, ground);

    const std::vector<Plant> plants = plants_of(painted);
    // A disc of 20 m at one plant to nine square metres holds 140, less what the soft edge drops.
    CY_CHECK(plants.size() > 90U);
    CY_CHECK(plants.size() < 140U);
    CY_CHECK_EQ(painted.counts()[kFir].grown, static_cast<u32>(plants.size()));
    CY_CHECK_EQ(painted.counts()[kFern].grown, 0U);
    CY_CHECK_EQ(painted.grass().size(), usize{0});
    for (const Plant& plant : plants) {
        CY_CHECK(plant.species == species_id("fir"));
        CY_CHECK(from_middle(plant) < 20.0);
        CY_CHECK(plant.raw.flags.has(InstanceFlags::kPainted));
        const f32 scale = PaintedFoliage::scale_of(painted.species()[kFir], plant.raw);
        CY_CHECK(scale >= 0.8F);
        CY_CHECK(scale <= 1.2F);
    }
}

CY_TEST_CASE("painting more densely adds plants and moves none") {
    const Ground ground;
    Strokes thin;
    thin.paint(kFern, 20.0F, 0.3F, kMiddle);
    Strokes thick = thin;
    thick.paint(kFern, 20.0F, 0.8F, kMiddle);
    Strokes twice = thin;
    twice.paint(kFern, 20.0F, 0.3F, {{64.0F, 64.0F, 1.0F}, {64.0F, 64.0F, 1.0F}});

    const std::vector<Plant> few = plants_of(grow(thin, ground));
    const std::vector<Plant> many = plants_of(grow(thick, ground));
    CY_CHECK(many.size() > few.size() * 2U);
    for (const Plant& plant : few) {
        CY_CHECK(stands_in(plant, many));
    }
    CY_CHECK_EQ(plants_of(grow(twice, ground)).size(), few.size());
}

CY_TEST_CASE("an erase takes one species or all of them") {
    const Ground ground;
    Strokes strokes;
    strokes.paint(kFir, 24.0F, 1.0F, kMiddle);
    strokes.paint(kFern, 24.0F, 1.0F, kMiddle);
    strokes.paint(kGrass, 24.0F, 1.0F, kMiddle);
    const PaintedFoliage before = grow(strokes, ground);

    Strokes one = strokes;
    one.erase(kFern, 10.0F, 1.0F, kMiddle);
    const PaintedFoliage ferns_gone = grow(one, ground);
    // The brush is hard inside three quarters of its radius.
    for (const Plant& plant : plants_of(ferns_gone, species_id("fern"))) {
        CY_CHECK(from_middle(plant) > 7.5);
    }
    CY_CHECK(ferns_gone.counts()[kFern].grown < before.counts()[kFern].grown);
    CY_CHECK_EQ(ferns_gone.counts()[kFir].grown, before.counts()[kFir].grown);
    CY_CHECK_EQ(ferns_gone.counts()[kGrass].grown, before.counts()[kGrass].grown);

    Strokes all = strokes;
    all.erase(kEveryPaintSpecies, 60.0F, 1.0F, kMiddle);
    const PaintedFoliage bare = grow(all, ground);
    CY_CHECK_EQ(bare.plant_count(), 0U);
    CY_CHECK_EQ(bare.grass().size(), usize{0});
    // Taken away is not refused.
    CY_CHECK(bare.counts()[kFir] == PaintCounts{});

    // Order matters: what is painted after an erase stands.
    all.paint(kFir, 24.0F, 1.0F, kMiddle);
    CY_CHECK_EQ(grow(all, ground).counts()[kFir].grown, before.counts()[kFir].grown);
}

CY_TEST_CASE("the result is the request's and not the edits before it") {
    Ground ground(6.0F);
    Strokes strokes;
    strokes.paint(kFir, 30.0F, 0.7F, {{40.0F, 40.0F, 1.0F}, {70.0F, 60.0F, 0.6F}});
    strokes.paint(kGrass, 25.0F, 0.8F, {{50.0F, 50.0F, 1.0F}, {90.0F, 90.0F, 1.0F}});
    const PaintedFoliage once = grow(strokes, ground);

    PaintedFoliage edited(test::allocator());
    Strokes other = strokes;
    other.paint(kFern, 40.0F, 1.0F, kMiddle);
    other.erase(kEveryPaintSpecies, 12.0F, 1.0F, {{45.0F, 45.0F, 1.0F}});
    CY_REQUIRE(edited.update(other.request(), ground.read()).has_value());
    CY_CHECK_FALSE(same(once, edited));
    CY_REQUIRE(edited.update(strokes.request(), ground.read()).has_value());
    CY_CHECK(same(once, edited));

    // Another seed is another wood of the same density.
    Strokes reseeded = strokes;
    reseeded.seed = 78;
    const PaintedFoliage second = grow(reseeded, ground);
    CY_CHECK_FALSE(same(once, second));
    CY_CHECK(second.counts()[kFir].grown * 2U > once.counts()[kFir].grown);
}

CY_TEST_CASE("changing any setting of a stroke already placed places it again") {
    const Ground ground(12.0F);
    using Change = void (*)(PaintStroke&);
    const std::vector<std::pair<const char*, Change>> changes{
        {"species", [](PaintStroke& stroke) { stroke.species = kFir; }},
        {"operation", [](PaintStroke& stroke) { stroke.op = PaintOp::Erase; }},
        {"radius", [](PaintStroke& stroke) { stroke.radius = 22.0F; }},
        {"falloff", [](PaintStroke& stroke) { stroke.falloff = 0.9F; }},
        {"density", [](PaintStroke& stroke) { stroke.density = 0.4F; }},
        {"least slope", [](PaintStroke& stroke) { stroke.limits.min_slope_degrees = 15.0F; }},
        {"greatest slope", [](PaintStroke& stroke) { stroke.limits.max_slope_degrees = 15.0F; }},
        {"least height", [](PaintStroke& stroke) { stroke.limits.min_height = 26.0F; }},
        {"greatest height", [](PaintStroke& stroke) { stroke.limits.max_height = 26.0F; }},
    };
    for (const auto& [name, change] : changes) {
        CY_TEST_INFO(name);
        Strokes strokes;
        strokes.paint(kFern, 24.0F, 0.8F, kMiddle);
        PaintedFoliage kept = grow(strokes, ground);
        const PaintedFoliage before = grow(strokes, ground);
        change(strokes.strokes[0]);
        CY_REQUIRE(kept.update(strokes.request(), ground.read()).has_value());
        // The change has to alter the plants, or keeping stale ones would pass too.
        CY_CHECK_NE(plants_of(kept).size(), plants_of(before).size());
        CY_CHECK(same(kept, grow(strokes, ground)));
    }
}

CY_TEST_CASE("a plant stands on the triangle drawn under it") {
    const Ground ground(14.0F);
    Strokes strokes;
    strokes.paint(kFern, 50.0F, 1.0F, kMiddle);
    const PaintedFoliage painted = grow(strokes, ground);
    const std::vector<Plant> plants = plants_of(painted);
    CY_REQUIRE(plants.size() > 1000U);

    const cy::terrain::RegionSnapshot& drawn = ground.snapshot();
    const auto height_on = [&](const Plant& plant) -> f64 {
        for (usize at = 0; at + 2 < drawn.indices.size(); at += 3) {
            const Vec3 a = drawn.positions[drawn.indices[at]];
            const Vec3 b = drawn.positions[drawn.indices[at + 1]];
            const Vec3 c = drawn.positions[drawn.indices[at + 2]];
            const f64 area = (static_cast<f64>(b.x - a.x) * static_cast<f64>(c.z - a.z)) -
                             (static_cast<f64>(c.x - a.x) * static_cast<f64>(b.z - a.z));
            const f64 px = plant.at.x - static_cast<f64>(a.x);
            const f64 pz = plant.at.z - static_cast<f64>(a.z);
            const f64 v =
                ((px * static_cast<f64>(c.z - a.z)) - (pz * static_cast<f64>(c.x - a.x))) / area;
            const f64 w =
                ((pz * static_cast<f64>(b.x - a.x)) - (px * static_cast<f64>(b.z - a.z))) / area;
            if (v >= 0.0 && w >= 0.0 && v + w <= 1.0) {
                return static_cast<f64>(a.y) + (v * static_cast<f64>(b.y - a.y)) +
                       (w * static_cast<f64>(c.y - a.y));
            }
        }
        return 1.0e9;
    };
    // Every twentieth: each is a walk over the region's triangles.
    for (usize index = 0; index < plants.size(); index += 20) {
        CY_CHECK_NEAR(plants[index].at.y, height_on(plants[index]), 0.02);
    }
}

CY_TEST_CASE("plants follow the ground when it is sculpted and leave a hole") {
    Ground ground;
    Strokes strokes;
    strokes.paint(kFir, 30.0F, 1.0F, kMiddle);
    strokes.paint(kGrass, 30.0F, 1.0F, kMiddle);
    PaintedFoliage painted = grow(strokes, ground);
    const std::vector<Plant> before = plants_of(painted);

    ground.brush(cy::terrain::BrushOp::Raise, 64.0, 64.0, 60.0F);
    CY_REQUIRE(painted.update(strokes.request(), ground.read()).has_value());
    const std::vector<Plant> raised = plants_of(painted);
    CY_REQUIRE_EQ(raised.size(), before.size());
    for (const Plant& plant : raised) {
        CY_CHECK(stands_in(plant, before));
        // Four metres is a full brush's relief, and it is full where these stand.
        CY_CHECK_NEAR(plant.at.y, 24.0, 0.05);
    }

    ground.brush(cy::terrain::BrushOp::Hole, 64.0, 64.0, 12.0F);
    CY_REQUIRE(painted.update(strokes.request(), ground.read()).has_value());
    CY_CHECK(painted.counts()[kFir].refused_ground > 0U);
    CY_CHECK(painted.counts()[kGrass].refused_ground > 0U);
    const RegionGround read = ground.read();
    for (const Plant& plant : plants_of(painted)) {
        CY_CHECK(read.at(plant.at.x, plant.at.z).surface);
    }
    for (u32 patch = 0; patch < painted.grass().size(); ++patch) {
        const cy::world::WorldVec3d at = painted.grass().patch_origin(patch);
        CY_CHECK(read.at(at.x + 0.5, at.z + 0.5).surface);
    }
}

CY_TEST_CASE("a stroke's limits refuse ground and say which") {
    const Ground ground(20.0F);
    Strokes level;
    level.paint(kFern, 60.0F, 1.0F, kMiddle).limits.max_slope_degrees = 15.0F;
    const PaintedFoliage gentle = grow(level, ground);
    CY_CHECK(gentle.counts()[kFern].grown > 0U);
    CY_CHECK(gentle.counts()[kFern].refused_slope > 0U);
    CY_CHECK_EQ(gentle.counts()[kFern].refused_height, 0U);
    const RegionGround read = ground.read();
    for (const Plant& plant : plants_of(gentle)) {
        CY_CHECK(read.at(plant.at.x, plant.at.z).slope_degrees < 15.1F);
    }

    Strokes low;
    PaintStroke& stroke = low.paint(kFern, 60.0F, 1.0F, kMiddle);
    stroke.limits.min_height = 500.0F;
    stroke.limits.max_height = 600.0F;
    const PaintedFoliage none = grow(low, ground);
    CY_CHECK_EQ(none.plant_count(), 0U);
    CY_CHECK(none.counts()[kFern].refused_height > 1000U);

    // What another stroke then grows is not refused.
    low.paint(kFern, 60.0F, 1.0F, kMiddle);
    CY_CHECK_EQ(grow(low, ground).counts()[kFern].refused_height, 0U);
}

CY_TEST_CASE("a dab places again only the clusters it reaches") {
    Ground ground(4.0F);
    Strokes strokes;
    strokes.paint(kFern, 100.0F, 1.0F, kMiddle);
    strokes.paint(kGrass, 100.0F, 1.0F, kMiddle);
    PaintedFoliage painted = grow(strokes, ground);
    CY_CHECK_EQ(painted.rebuilt(), 64U);
    const u64 revision = painted.revision();

    CY_REQUIRE(painted.update(strokes.request(), ground.read()).has_value());
    CY_CHECK_EQ(painted.rebuilt(), 0U);
    CY_CHECK_EQ(painted.revision(), revision);

    // Three metres round the corner four clusters share.
    strokes.paint(kFir, 3.0F, 1.0F, {{32.0F, 48.0F, 1.0F}});
    CY_REQUIRE(painted.update(strokes.request(), ground.read()).has_value());
    CY_CHECK_EQ(painted.rebuilt(), 4U);
    CY_CHECK(painted.revision() > revision);
    CY_CHECK(same(painted, grow(strokes, ground)));

    // One tile of four, and the clusters that touch its edge.
    ground.brush(cy::terrain::BrushOp::Raise, 100.0, 100.0, 5.0F);
    CY_REQUIRE(painted.update(strokes.request(), ground.read()).has_value());
    CY_CHECK_EQ(painted.rebuilt(), 25U);
    CY_CHECK(same(painted, grow(strokes, ground)));
}

CY_TEST_CASE("neighbouring clusters of grass are not copies") {
    const Ground ground;
    Strokes strokes;
    strokes.paint(kGrass, 100.0F, 1.0F, kMiddle);
    const PaintedFoliage painted = grow(strokes, ground);
    CY_REQUIRE(painted.clusters().size() > 1U);
    CY_CHECK_NE(painted.clusters()[0].grass[0].seed, painted.clusters()[1].grass[0].seed);
}

CY_TEST_CASE("a request that means nothing is refused and changes nothing") {
    const Ground ground;
    Strokes strokes;
    strokes.paint(kFir, 20.0F, 1.0F, kMiddle);
    PaintedFoliage painted = grow(strokes, ground);
    const u32 stood = painted.plant_count();

    const auto refused = [&](auto&& spoil) {
        Strokes bad = strokes;
        spoil(bad);
        const bool out = !painted.update(bad.request(), ground.read()).has_value();
        CY_CHECK_EQ(painted.plant_count(), stood);
        return out;
    };
    CY_CHECK(refused([](Strokes& s) { s.strokes[0].species = 9; }));
    CY_CHECK(refused([](Strokes& s) { s.strokes[0].species = kEveryPaintSpecies; }));
    CY_CHECK(refused([](Strokes& s) { s.strokes[0].radius = 0.0F; }));
    CY_CHECK(refused([](Strokes& s) { s.strokes[0].density = 1.5F; }));
    CY_CHECK(refused([](Strokes& s) { s.strokes[0].limits.min_height = 1.0e7F; }));
    CY_CHECK(refused([](Strokes& s) { s.strokes[0].dab_count = 2; }));
    CY_CHECK(refused([](Strokes& s) { s.dabs[0].x = NAN; }));
    CY_CHECK(refused([](Strokes& s) { s.species[0].spacing_metres = 0.01F; }));
    CY_CHECK(refused([](Strokes& s) { s.species[1].id = s.species[0].id; }));
}
