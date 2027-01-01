// SPDX-License-Identifier: MIT
// `smoke.editor_effects`, the ground: what the effects do on an editor's terrain and on the grass
// painted on it. On Vulkan alone, as the terrain's and the plants' own suites.

#include "effects_studio.h"
#include "painted_plants.h"

#include <cy/foliage/painting.h>
#include <cy/terrain/region.h>

using namespace cy;
using namespace cy::effects_test;

namespace {

constexpr f32 kExtent = 128.0F;
constexpr f32 kHeight = 3.0F;
constexpr Vec3 kMiddle{64.0F, kHeight, 64.0F};
const Camera kAbove = look(Vec3{64.0F, kHeight + 4.0F, 69.0F}, kMiddle);

terrain::RegionDescription land() {
    terrain::RegionDescription region;
    region.terrain = 7;
    region.tiles = 2;
    region.extent = kExtent;
    return region;
}

/// Level ground, and grass on a part of it that begins near the middle and goes east.
class Ground {
public:
    Ground() : painted_(allocator()) {
        terrain::ModifierStack stack(allocator(), terrain::region_layout(land()), 0x29);
        terrain::TerrainGenerator generator;
        generator.base_height = kHeight;
        generator.octaves = 0;
        stack.set_generator(generator);
        auto made = terrain::evaluate_region(allocator(), stack, land());
        CY_REQUIRE(made.has_value());
        ground_ = std::make_unique<terrain::RegionSnapshot>(std::move(*made));

        const foliage::PaintSpecies species{
            foliage::species_id("grass"), true, 1.0F, 1.0F, 1.0F, 0.0F};
        foliage::PaintStroke stroke;
        stroke.radius = 5.0F;
        stroke.falloff = 0.0F;
        stroke.dab_count = 1;
        const foliage::PaintDab dab{kMiddle.x + 4.0F, kMiddle.z, 1.0F};
        foliage::PaintRequest request;
        request.seed = 29;
        request.species = {&species, 1};
        request.strokes = {&stroke, 1};
        request.dabs = {&dab, 1};
        CY_REQUIRE(painted_.update(request, foliage::RegionGround(land(), *ground_)).has_value());
    }
    void show(Studio& studio) const {
        CY_REQUIRE(studio.frame().set_terrain(ground_.get(), kExtent, 1).has_value());
        CY_REQUIRE(studio.frame().set_foliage(&painted_, {&key_, 1}).has_value());
    }

private:
    std::string key_ = "grass";
    foliage::PaintedFoliage painted_;
    std::unique_ptr<terrain::RegionSnapshot> ground_;
};

Scene field() {
    Scene scene;
    scene.object("Terrain").at(Vec3{}).with("TerrainAuthoring", {{"text", "source", "\"\""}});
    return scene.sun(Vec3{0.6F, -1.0F, -0.3F}, 60000.0F);
}
Scene painted_red(Scene scene) {
    return scene.object("Decal")
        .at(kMiddle, Vec3{3.0F, 1.0F, 3.0F})
        .with("Decal", {{"float", "colour.r", "1"},
                        {"float", "colour.g", "0.02"},
                        {"float", "colour.b", "0.02"}});
}
Scene shaded(Scene scene) {
    scene.object("Ambient Occlusion").with("AmbientOcclusion", {{"float", "strength", "1"}});
    return scene.object("Contact Shadows").with("ContactShadows", {{"float", "length", "0.3"}});
}

/// The share of the pixels between two places of the ground whose channel at `shift` is the
/// strongest by `more`.
f32 share_of(const Picture& picture, u32 shift, u32 more, Vec3 first, Vec3 last) {
    const Vec2 from = seen_at(kAbove, first);
    const Vec2 to = seen_at(kAbove, last);
    u32 found = 0;
    u32 count = 0;
    for (auto y = static_cast<usize>(from.y); y < static_cast<usize>(to.y); ++y) {
        for (auto x = static_cast<usize>(from.x); x < static_cast<usize>(to.x); ++x) {
            const u32 texel = picture[(y * Extent{}.width) + x];
            u32 other = 0;
            for (const u32 channel : {0U, 8U, 16U}) {
                other = channel == shift ? other : std::max(other, (texel >> channel) & 0xFFU);
            }
            found += ((texel >> shift) & 0xFFU) > other + more ? 1U : 0U;
            ++count;
        }
    }
    CY_REQUIRE((count > 200U));
    return static_cast<f32>(found) / static_cast<f32>(count);
}
f32 red_share(const Picture& picture, Vec3 first, Vec3 last) {
    return share_of(picture, 0, 40, first, last);
}
Vec3 beside(f32 x, f32 z) {
    return kMiddle + Vec3{x, 0.0F, z};
}

struct Darkened {
    /// In levels, over the whole picture.
    f64 mean = 0.0;
    /// The share of its pixels that became lighter by more than rounding.
    f64 lighter = 0.0;
};
Darkened darkened(const Picture& without, const Picture& with) {
    Darkened out;
    for (usize at = 0; at < without.size(); ++at) {
        const f32 by = level(without[at]) - level(with[at]);
        out.mean += static_cast<f64>(by);
        out.lighter += by < -2.0F ? 1.0 : 0.0;
    }
    const auto count = static_cast<f64>(without.size());
    return {out.mean / count, out.lighter / count};
}

}  // namespace

CY_TEST_CASE("a decal lies on the terrain and on the grass that grows out of it") {
    const Ground ground;
    Studio studio(true);
    if (!studio.usable()) {
        return;
    }
    ground.show(studio);
    const Picture without = studio.draw(field(), kAbove, "ground-off");
    CY_REQUIRE((studio.frame().foliage_drawn().grass_patches > 0U));
    const Picture painted = studio.draw(painted_red(field()), kAbove, "ground-decal");
    const auto bare = [](const Picture& picture) {
        return red_share(picture, beside(-1.3F, -1.2F), beside(-0.4F, 1.2F));
    };
    const auto grown = [](const Picture& picture) {
        return red_share(picture, beside(0.7F, -1.2F), beside(1.3F, 1.2F));
    };
    const f32 green = share_of(without, 8, 4, beside(0.7F, -1.2F), beside(1.3F, 1.2F));
    std::printf(
        "ground: red on the terrain %.3f and was %.3f, on the grass %.3f and was %.3f, "
        "of which %.3f are blades\n",
        static_cast<double>(bare(painted)), static_cast<double>(bare(without)),
        static_cast<double>(grown(painted)), static_cast<double>(grown(without)),
        static_cast<double>(green));
    CY_CHECK_GT(green, 0.2F);
    CY_CHECK_EQ(bare(without), 0.0F);
    CY_CHECK_GT(bare(painted), 0.99F);
    CY_CHECK_LT(grown(without), 0.01F);
    CY_CHECK_GT(grown(painted), 0.9F);
    // The ground and the grass around its box are as they were.
    for (const f32 x : {-2.6F, 2.0F}) {
        const Vec3 first = beside(x, -0.3F);
        const Vec3 last = beside(x + 0.6F, 0.3F);
        CY_CHECK_LT(red_share(painted, first, last), 0.01F);
    }
}

CY_TEST_CASE("grass is shaded by occlusion and contacts, as much from each place of a camera") {
    const Ground ground;
    Studio off(true);
    Studio on(true);
    if (!off.usable() || !on.usable()) {
        return;
    }
    ground.show(off);
    ground.show(on);
    f64 least = 1.0e9;
    f64 most = 0.0;
    for (u32 frame = 0; frame < 8U; ++frame) {
        // Seven centimetres a frame: four metres a second.
        const f32 aside = 0.07F * static_cast<f32>(frame);
        const Camera eye = look(Vec3{67.0F + aside, kHeight + 1.6F, 69.0F},
                                Vec3{67.0F + aside, kHeight + 0.2F, 64.0F});
        const Picture without = off.draw(field(), eye, frame == 0U ? "grass-off" : nullptr);
        const Darkened by =
            darkened(without, on.draw(shaded(field()), eye, frame == 0U ? "grass-on" : nullptr));
        CY_CHECK_LT(by.lighter, 0.001);
        least = std::min(least, by.mean);
        most = std::max(most, by.mean);
    }
    std::printf("grass: %.3f to %.3f levels darker while the camera moves\n", least, most);
    CY_CHECK_GT(least, 0.5);
    CY_CHECK_LT(most, least * 1.2);
}
