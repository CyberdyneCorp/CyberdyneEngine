// SPDX-License-Identifier: MIT
// What see-through materials do in an authored world: what is before, inside and behind them, in
// fog, under a selection, and what a material cooked before they were carried does.
// `smoke.editor_spot_shadows`, whose frame it shares. `render.model_surface` holds the material.
#include "selection_overlay.h"
#include "shadow_studio.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/import/model.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

using namespace cy;
using namespace cy::sample::shadow_studio;

namespace {

Allocator& allocator() {
    return system_allocator(MemoryDomain::Renderer);
}

/// A folder with the two shapes that the scenes stand and the materials that a test gives it.
class Project {
public:
    Project() {
        static u32 counter = 0;
        root_ = std::filesystem::temp_directory_path() /
                ("cy-glass-" +
                 std::to_string(
                     std::filesystem::file_time_type::clock::now().time_since_epoch().count()) +
                 "-" + std::to_string(counter++));
        const std::filesystem::path meshes = std::filesystem::path("content") / "beauty" / "meshes";
        std::filesystem::create_directories(root_ / ".cy" / "cooked");
        std::filesystem::create_directories(root_ / meshes);
        for (const char* mesh : {"block.cyprim", "sphere.cyprim"}) {
            std::filesystem::copy_file(std::filesystem::path(CY_TEST_PROJECT) / meshes / mesh,
                                       root_ / meshes / mesh);
        }
    }
    ~Project() {
        std::error_code ignored;
        std::filesystem::remove_all(root_, ignored);
    }
    Project(const Project&) = delete;
    Project& operator=(const Project&) = delete;

    [[nodiscard]] std::string path() const { return root_.string(); }

    void cook(const char* name, const import::StandardMaterial& material) const {
        Array<u8> record(allocator());
        CY_REQUIRE(import::write_cooked_material(material, record).has_value());
        write(name, {record.data(), record.size()});
    }
    /// The record a version 3 cook wrote for it: without the transmission, a word after the header.
    void cook_as_before(const char* name, const import::StandardMaterial& material) const {
        constexpr usize kHeaderBytes = 52;
        Array<u8> record(allocator());
        CY_REQUIRE(import::write_cooked_material(material, record).has_value());
        CY_REQUIRE(record.size() > kHeaderBytes + 4U);
        CY_REQUIRE_EQ(record[0], 4U);
        std::vector<u8> before;
        for (usize at = 0; at < record.size(); ++at) {
            if (at < kHeaderBytes || at >= kHeaderBytes + 4U) {
                before.push_back(at == 0 ? u8{3} : record[at]);
            }
        }
        write(name, {before.data(), before.size()});
    }

private:
    void write(const char* name, Span<const u8> record) const {
        Array<u8> cooked(allocator());
        CY_REQUIRE(assets::write_cooked_asset(assets::AssetKind::Material, assets::VariantKey{},
                                              record, cooked)
                       .has_value());
        const std::string file = (root_ / ".cy" / "cooked" / name).string() + ".cyasset";
        CY_REQUIRE(
            assets::fs::write_atomic(file.c_str(), cooked.data(), cooked.size()).has_value());
    }

    std::filesystem::path root_;
};

import::StandardMaterial coloured(Vec3 colour) {
    import::StandardMaterial material;
    material.base_colour[0] = colour.x;
    material.base_colour[1] = colour.y;
    material.base_colour[2] = colour.z;
    material.metallic = 0.0F;
    material.roughness = 0.6F;
    return material;
}
import::StandardMaterial blended(Vec3 colour, f32 alpha) {
    import::StandardMaterial material = coloured(colour);
    material.alpha_mode = 2;
    material.base_colour[3] = alpha;
    return material;
}
import::StandardMaterial glass(Vec3 colour) {
    import::StandardMaterial material = coloured(colour);
    material.roughness = 0.0F;
    material.transmission = 1.0F;
    return material;
}

constexpr Vec3 kWhite{0.8F, 0.8F, 0.8F};
constexpr Vec3 kRed{0.9F, 0.05F, 0.05F};
constexpr Vec3 kBlue{0.05F, 0.05F, 0.9F};
constexpr Vec3 kPane{2.4F, 2.4F, 0.05F};
const Camera kFromAhead = look(Vec3{0.0F, 1.4F, 6.0F}, Vec3{0.0F, 1.2F, 0.0F});

/// The ground, a wall and a sun. What a test looks through goes in between.
Scene yard() {
    Scene scene(Lamp::Casting);
    scene.ground()
        .box(Vec3{0.0F, 2.0F, -4.0F}, Vec3{12.0F, 4.0F, 0.3F})
        .sun(Sun{.towards = Vec3{0.3F, -1.0F, -0.8F}, .intensity = 9.0e4F});
    return scene;
}
Scene& pane(Scene& scene, f32 z, const char* material) {
    return scene.box(Vec3{0.0F, 1.2F, z}, kPane).made_of(material);
}

i32 lane(u32 texel, u32 index) {
    return static_cast<i32>((texel >> (8U * index)) & 0xFFU);
}
/// The largest difference of a channel in any pixel.
i32 apart(const Picture& a, const Picture& b) {
    i32 worst = 0;
    for (usize at = 0; at < a.size(); ++at) {
        for (u32 index = 0; index < 3U; ++index) {
            worst = std::max(worst, std::abs(lane(a[at], index) - lane(b[at], index)));
        }
    }
    return worst;
}
u32 texel(const Picture& picture, Vec3 at) {
    const Pixel pixel = pixel_of(kFromAhead, at);
    return picture[(static_cast<usize>(pixel.y) * kWidth) + pixel.x];
}

}  // namespace

CY_TEST_CASE("panes are drawn from the furthest to the nearest, however the world lists them") {
    const Project project;
    project.cook("red", blended(kRed, 0.6F));
    project.cook("blue", blended(kBlue, 0.6F));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    const auto two = [](f32 red, f32 blue, bool red_first) {
        Scene scene = yard();
        if (red_first) {
            pane(scene, red, "red");
        }
        pane(scene, blue, "blue");
        if (!red_first) {
            pane(scene, red, "red");
        }
        return scene;
    };
    const Picture red_near = studio.draw(two(1.0F, 0.0F, true), kFromAhead, "glass-order");
    CY_CHECK_LE(apart(red_near, studio.draw(two(1.0F, 0.0F, false), kFromAhead)), 0);
    const Picture blue_near = studio.draw(two(0.0F, 1.0F, true), kFromAhead);
    const u32 over = texel(red_near, Vec3{0.3F, 1.5F, 0.0F});
    const u32 under = texel(blue_near, Vec3{0.3F, 1.5F, 0.0F});
    CY_CHECK_GT(lane(over, 0), lane(under, 0) + 15);
    CY_CHECK_GT(lane(under, 2), lane(over, 2) + 15);
}

CY_TEST_CASE(
    "glass tints what is behind it, and neither what is before it nor the ground's light") {
    const Project project;
    project.cook("green", glass(Vec3{0.1F, 1.0F, 0.1F}));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    // A ball a metre before the pane and another behind it.
    const auto balls = [](bool shown) {
        Scene scene = yard();
        scene.mesh("sphere", Vec3{-0.5F, 1.0F, 1.5F}, Vec3{0.5F, 0.5F, 0.5F})
            .mesh("sphere", Vec3{0.6F, 1.0F, -1.5F}, Vec3{0.5F, 0.5F, 0.5F});
        if (shown) {
            pane(scene, 0.0F, "green");
        }
        return scene;
    };
    const Picture without = studio.draw(balls(false), kFromAhead);
    CY_CHECK_EQ(studio.frame().glass_device_ms(), 0.0);
    const Picture through = studio.draw(balls(true), kFromAhead, "glass-tint");
    const Vec3 before{-0.5F, 1.25F, 1.9F};
    const Vec3 behind{0.6F, 1.25F, -1.1F};
    CY_CHECK_EQ(texel(through, before), texel(without, before));
    CY_CHECK_LT(lane(texel(through, behind), 0) * 3, lane(texel(without, behind), 0) * 2);
    CY_CHECK_LE(std::abs(lane(texel(through, behind), 1) - lane(texel(without, behind), 1)), 12);
    // Beside the pane nothing changed: it throws no shadow, and the ground beyond it has the sun.
    const Vec3 beside{1.6F, 0.0F, 0.6F};
    CY_CHECK_EQ(texel(through, beside), texel(without, beside));
    // The world without it is as it was, after a frame that had it.
    CY_CHECK(studio.draw(balls(false), kFromAhead) == without);
}

CY_TEST_CASE("a pane with no alpha is not there and one with all of it is solid, in fog as well") {
    const Project project;
    project.cook("nothing", blended(kRed, 0.0F));
    project.cook("all", blended(kRed, 1.0F));
    project.cook("solid", coloured(kRed));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    for (const f32 visibility : {0.0F, 60.0F}) {
        const auto with = [visibility](const char* material) {
            Scene scene = yard();
            if (material != nullptr) {
                pane(scene, 0.0F, material);
            }
            if (visibility > 0.0F) {
                scene.fog(visibility);
            }
            return scene;
        };
        const Picture without = studio.draw(with(nullptr), kFromAhead);
        CY_CHECK_LE(apart(studio.draw(with("nothing"), kFromAhead), without), 1);
        const Picture solid = studio.draw(with("solid"), kFromAhead);
        CY_CHECK_GT(apart(solid, without), 20);
        const Picture all = studio.draw(with("all"), kFromAhead, "glass-solid");
        CY_TEST_MESSAGE("visibility ", visibility, ": alpha one is ", apart(all, solid),
                        " from solid");
        // Its middle: at an edge the occlusion of the solid one reaches the wall behind it.
        for (const Vec3 at : {Vec3{0.0F, 1.2F, 0.0F}, Vec3{0.7F, 1.8F, 0.0F}}) {
            for (u32 index = 0; index < 3U; ++index) {
                CY_CHECK_LE(std::abs(lane(texel(all, at), index) - lane(texel(solid, at), index)),
                            3);
            }
        }
    }
}

CY_TEST_CASE("a blended material that was cooked before is drawn solid, as it was") {
    const Project project;
    project.cook_as_before("before", blended(kRed, 0.3F));
    project.cook("now", blended(kRed, 0.3F));
    project.cook("solid", coloured(kRed));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    const auto draw = [&studio](const char* material) {
        Scene scene = yard();
        pane(scene, 0.0F, material);
        return studio.draw(scene, kFromAhead);
    };
    const Picture solid = draw("solid");
    CY_CHECK(draw("before") == solid);
    CY_CHECK_EQ(studio.frame().glass_device_ms(), 0.0);
    CY_CHECK(draw("now") != solid);
}

CY_TEST_CASE("a selected pane has its outline, where a solid one has it") {
    const Project project;
    project.cook("green", glass(Vec3{0.1F, 1.0F, 0.1F}));
    project.cook("solid", coloured(kWhite));
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    cy::sample::editor_window::SelectionOverlay outline(allocator());
    CY_REQUIRE(studio.add_overlay(outline).has_value());
    std::vector<usize> drawn;
    for (const char* material : {"solid", "green"}) {
        Scene scene = yard();
        pane(scene, 0.0F, material);
        const Picture without = studio.draw(scene, kFromAhead);
        // The ground, the wall, the sun and then the pane.
        const u64 identity = Studio::identity(scene, 3);
        CY_REQUIRE(
            outline.marks().select(identity, rendering::selection::HighlightColour{}).has_value());
        const Picture with = studio.draw(scene, kFromAhead);
        outline.marks().clear();
        usize line = 0;
        for (usize at = 0; at < with.size(); ++at) {
            line += with[at] != without[at] ? 1U : 0U;
        }
        drawn.push_back(line);
    }
    CY_CHECK_GT(drawn[0], usize{500});
    CY_CHECK_EQ(drawn[1], drawn[0]);
}
