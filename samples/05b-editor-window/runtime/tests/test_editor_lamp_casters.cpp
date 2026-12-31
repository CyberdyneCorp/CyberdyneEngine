// SPDX-License-Identifier: MIT
// What throws a shadow from a lamp's light: the terrain, plants, posed characters and imported
// models as well as the boxes of the other suites; and that a kept map is drawn again when one of
// them is edited where it stands. `smoke.editor_spot_shadows`.
#include "shadow_project.h"
#include "shadow_studio.h"
#include "skinned_box.h"

#include <cy/foliage/painting.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

using namespace cy;
using namespace cy::sample::shadow_studio;

namespace {

constexpr f32 kLand = 32.0F;

terrain::RegionDescription land() {
    terrain::RegionDescription region;
    region.terrain = 7;
    region.tiles = 1;
    region.extent = kLand;
    return region;
}

/// Level ground with round hills on it, and what an author does to one of them.
class Land {
public:
    Land() : stack_(allocator(), terrain::region_layout(land()), 0x29), ground_(allocator()) {
        terrain::TerrainGenerator generator;
        generator.octaves = 0;
        stack_.set_generator(generator);
        evaluate();
    }
    /// A new one, or the one before it moved, `height` metres high.
    Land& hill(f32 x, f32 z, f32 radius, f32 height) {
        CY_REQUIRE(stack_.add(shape(x, z, radius, height)).has_value());
        evaluate();
        return *this;
    }
    void move_last(f32 x, f32 z, f32 radius, f32 height) {
        CY_REQUIRE(stack_.edit(static_cast<u32>(stack_.size()) - 1U, shape(x, z, radius, height))
                       .has_value());
        evaluate();
    }
    [[nodiscard]] const terrain::RegionSnapshot& ground() const { return ground_; }

private:
    static terrain::Modifier shape(f32 x, f32 z, f32 radius, f32 height) {
        terrain::Modifier hill;
        hill.kind = terrain::ModifierKind::Crater;
        hill.bounds = {static_cast<f64>(x - radius), static_cast<f64>(z - radius),
                       static_cast<f64>(x + radius), static_cast<f64>(z + radius)};
        hill.amplitude = height;
        return hill;
    }
    void evaluate() {
        CY_REQUIRE(terrain::update_region(allocator(), stack_, land(), ground_).has_value());
    }

    terrain::ModifierStack stack_;
    terrain::RegionSnapshot ground_;
};

Lantern beside(Vec3 at, f32 bright = 1.0F) {
    return Lantern{.at = at, .intensity = 1.2e7F * bright, .range = 30.0F};
}

f32 light_at(const Reached& light, const Camera& camera, Vec3 at) {
    const Pixel pixel = pixel_of(camera, at);
    return light.at(pixel.x, pixel.y);
}

/// Pixels a channel of which is `by` levels or more apart.
u32 differing(const Picture& a, const Picture& b, i32 by) {
    u32 count = 0;
    for (usize at = 0; at < a.size(); ++at) {
        bool far_apart = false;
        for (u32 index = 0; index < 3U; ++index) {
            far_apart = far_apart || std::abs(lane(a[at], index) - lane(b[at], index)) >= by;
        }
        count += far_apart ? 1U : 0U;
    }
    return count;
}

}  // namespace

CY_TEST_CASE("a hill of the terrain throws a lamp's shadow, and so does one that is sculpted") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // The high one is what the tile's box is as tall as, wherever the low one goes.
    Land low;
    low.hill(4.0F, 4.0F, 3.0F, 4.0F).hill(16.0F, 14.0F, 2.5F, 2.5F);
    const auto lit_from = [](Lamp lamp, f32 x) {
        Scene built(lamp);
        built.terrain().lantern(beside(Vec3{x, 2.0F, 17.0F}, 20.0F));
        return built;
    };
    const auto scene = [&](Lamp lamp) { return lit_from(lamp, 12.0F); };
    const Camera camera = look(Vec3{16.0F, 14.0F, 30.0F}, Vec3{16.0F, 0.0F, 17.0F});
    const Vec3 behind_first{20.0F, 0.0F, 11.0F};
    const Vec3 behind_second{20.0F, 0.0F, 23.0F};
    studio.ground(low.ground(), kLand);
    const Reached first = reached(studio, scene, camera, "terrain-hill");
    CY_CHECK_LT(light_at(first, camera, behind_first), 0.1F);
    CY_CHECK_GT(light_at(first, camera, behind_second), 0.95F);

    const Picture before = studio.draw(scene(Lamp::Casting), camera);
    low.move_last(16.0F, 20.0F, 2.5F, 2.5F);
    studio.ground(low.ground(), kLand);
    const Picture kept = studio.draw(scene(Lamp::Casting), camera, "terrain-sculpted");
    // A lamp that has been elsewhere has all its maps drawn again.
    (void)studio.draw(lit_from(Lamp::Casting, 13.0F), camera);
    const Picture fresh = studio.draw(scene(Lamp::Casting), camera);
    CY_CHECK_GT(differing(before, fresh, 20), 2000U);
    CY_CHECK_EQ(differing(kept, fresh, 3), 0U);
}

CY_TEST_CASE("the trees of a wood throw a lamp's shadow") {
    if (!kDrawsModels) {
        return;
    }
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Land level;
    foliage::PaintSpecies fir{foliage::species_id("fir"), false, 3.0F, 0.9F, 1.1F, 2.0F};
    foliage::PaintStroke stroke;
    stroke.radius = 3.0F;
    stroke.falloff = 0.0F;
    stroke.dab_count = 1;
    const foliage::PaintDab dab{16.0F, 16.0F, 1.0F};
    foliage::PaintRequest request;
    request.seed = 29;
    request.species = {&fir, 1};
    request.strokes = {&stroke, 1};
    request.dabs = {&dab, 1};
    foliage::PaintedFoliage painted(allocator());
    CY_REQUIRE(painted.update(request, foliage::RegionGround(land(), level.ground())).has_value());
    CY_REQUIRE(painted.plant_count() > 1U);
    const auto scene = [](Lamp lamp) {
        Scene built(lamp);
        built.terrain().lantern(beside(Vec3{10.0F, 2.0F, 16.0F}, 60.0F));
        return built;
    };
    // The open ground beyond the wood, seen from over it.
    const Camera camera = look(Vec3{24.0F, 9.0F, 16.5F}, Vec3{24.0F, 0.0F, 16.0F});
    const auto shaded = [&](const char* name) {
        const Reached light = reached(studio, scene, camera, name);
        u32 dark = 0;
        for (const f32 part : light.part) {
            dark += part < 0.5F ? 1U : 0U;
        }
        std::printf("beyond the wood: %u lit, %u dark\n", light.lit, dark);
        CY_CHECK_GT(light.lit, 20000U);
        return dark;
    };
    studio.ground(level.ground(), kLand);
    CY_CHECK_EQ(shaded(nullptr), 0U);
    const std::string key = "fir";
    studio.plant(painted, {&key, 1});
    CY_CHECK_GT(shaded("lamp-wood"), 5000U);
}

CY_TEST_CASE("a posed character and an imported model throw a lamp's shadow, as a box does") {
    if (!kDrawsModels) {
        return;
    }
    const Project project;
    project.cook("crate", import::PrimitiveShape::Box);
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    const Vec3 at{1.2F, 1.0F, 0.0F};
    const Vec3 size{0.8F, 0.8F, 0.8F};
    const SkinnedBox character(at, size);
    const Camera camera = look(Vec3{1.5F, 6.0F, 4.0F}, Vec3{1.5F, 0.0F, 0.0F});
    enum class Kind : u8 { Box, Posed, Imported };
    const auto shadow_of = [&](Kind kind, const char* name) {
        const auto scene = [&](Lamp lamp) {
            Scene built(lamp);
            built.ground().lantern(beside(Vec3{0.0F, 2.5F, 0.0F}));
            if (kind == Kind::Box) {
                built.box(at, size);
            } else if (kind == Kind::Imported) {
                built.cooked("crate", at);
            }
            return built;
        };
        const cy::sample::editor_window::SkinnedPreview posed = character.preview(1);
        studio.pose(kind == Kind::Posed ? &posed : nullptr);
        return reached(studio, scene, camera, name);
    };
    const Reached box = shadow_of(Kind::Box, "caster-box");
    for (const Kind kind : {Kind::Posed, Kind::Imported}) {
        const Reached light =
            shadow_of(kind, kind == Kind::Posed ? "caster-posed" : "caster-imported");
        CY_CHECK_LT(light_at(light, camera, Vec3{2.2F, 0.0F, 0.0F}), 0.05F);
        CY_CHECK_GT(light_at(light, camera, Vec3{2.2F, 0.0F, 1.5F}), 0.95F);
        u32 apart_from_box = 0;
        for (usize pixel = 0; pixel < box.part.size(); ++pixel) {
            apart_from_box += std::fabs(box.part[pixel] - light.part[pixel]) > 0.1F ? 1U : 0U;
        }
        CY_CHECK_LT(apart_from_box, 100U);
    }
}

CY_TEST_CASE("a mesh and a material that are imported again throw their new shadow") {
    if (!kDrawsModels) {
        return;
    }
    const Project project;
    project.cook("shape", import::PrimitiveShape::Box);
    project.cook("leaf", blended(Vec3{0.9F, 0.1F, 0.1F}, 0.9F));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    const auto scene = [](f32 x) {
        Scene built(Lamp::Casting);
        built.ground()
            .cooked("shape", Vec3{1.2F, 1.0F, 0.0F})
            .box(Vec3{-1.5F, 1.0F, 0.0F}, Vec3{1.0F, 0.1F, 1.0F})
            .made_of("leaf")
            .lantern(beside(Vec3{x, 3.0F, 0.0F}));
        return built;
    };
    const Camera camera = look(Vec3{0.0F, 6.0F, 4.0F}, Vec3{});
    const auto again = [&](const char* name) {
        // It asks no oftener than twice a second.
        std::this_thread::sleep_for(std::chrono::milliseconds(550));
        studio.take_up_imports();
        const Picture kept = studio.draw(scene(0.0F), camera, name);
        // A lamp that has been elsewhere has all its maps drawn again.
        (void)studio.draw(scene(0.5F), camera);
        const Picture fresh = studio.draw(scene(0.0F), camera);
        CY_CHECK_EQ(differing(kept, fresh, 3), 0U);
        return fresh;
    };
    const Picture first = studio.draw(scene(0.0F), camera, "imported-first");
    project.cook("shape", import::PrimitiveShape::Sphere);
    const Picture round = again("imported-round");
    CY_CHECK_GT(differing(first, round, 20), 500U);
    project.cook("leaf", blended(Vec3{0.9F, 0.1F, 0.1F}, 0.1F));
    const Picture faint = again("imported-faint");
    CY_CHECK_GT(differing(round, faint, 20), 500U);
}
