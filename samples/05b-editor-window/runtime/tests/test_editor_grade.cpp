// SPDX-License-Identifier: MIT
// The colours of an authored world's picture, its vignette and its grain, in the frame that the
// viewport, Play and a packaged game draw. A part of `smoke.editor_effects`; what a table does to
// each pixel is render.grading's.
#include "effects_studio.h"

#include <array>
#include <filesystem>
#include <fstream>

namespace {
using namespace cy;
using namespace cy::effects_test;

struct Grade {
    bool enabled = true;
    f32 warmth = 0.0F;
    f32 saturation = 1.0F;
    const char* look = "";
    f32 vignette = 0.0F;
    f32 grain = 0.0F;
};

Scene graded(Scene scene, const Grade& grade) {
    return scene.object("Colour Grading")
        .with("ColourGrading", {{"bool", "enabled", grade.enabled ? "true" : "false"},
                                {"float", "warmth", number(grade.warmth)},
                                {"float", "saturation", number(grade.saturation)},
                                {"text", "look", quoted(grade.look)},
                                {"float", "vignette", number(grade.vignette)},
                                {"float", "grain", number(grade.grain)}});
}
Scene exposed(Scene scene, bool automatic) {
    return scene.object("Exposure")
        .with("Exposure", {{"text", "mode", automatic ? "\"automatic\"" : "\"manual\""},
                           {"float", "ev100", "14.5"}});
}

/// One grey floor under an even light: the same level everywhere it is near.
Scene floor() {
    Scene scene;
    scene.box(Vec3{0.0F, -0.5F, 0.0F}, Vec3{40.0F, 1.0F, 40.0F})
        .sun(Vec3{0.0F, -1.0F, 0.1F}, 60000.0F, false);
    return scene;
}
const Camera kDown = look(Vec3{0.0F, 4.0F, 0.01F}, Vec3{0.0F, 0.0F, 0.0F});

constexpr Extent kSize{};

std::array<f64, 3> mean(const Picture& picture) {
    std::array<f64, 3> sum{};
    for (const u32 texel : picture) {
        for (u32 which = 0; which < 3U; ++which) {
            sum[which] += static_cast<f64>((texel >> (which * 8U)) & 0xFFU);
        }
    }
    for (f64& each : sum) {
        each /= static_cast<f64>(picture.size());
    }
    return sum;
}
f32 at(const Picture& picture, u32 x, u32 y) {
    return level(picture[(static_cast<usize>(y) * kSize.width) + x]);
}
/// How far the pixels of `picture` are from those of `plain`: the mean, and the spread about it.
std::array<f64, 2> apart(const Picture& picture, const Picture& plain) {
    f64 sum = 0.0;
    f64 squares = 0.0;
    for (usize index = 0; index < picture.size(); ++index) {
        const f64 by = static_cast<f64>(level(picture[index]) - level(plain[index]));
        sum += by;
        squares += by * by;
    }
    const f64 count = static_cast<f64>(picture.size());
    return {sum / count, std::sqrt(squares / count)};
}

}  // namespace

CY_TEST_CASE("a world whose colours are not graded is drawn as before, byte for byte") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Picture without = studio.draw(floor(), kDown);
    CY_CHECK(studio.draw(graded(floor(), {.enabled = false, .warmth = 1.0F, .grain = 1.0F}),
                         kDown) == without);
    CY_CHECK(studio.draw(graded(floor(), {}), kDown) == without);
    CY_CHECK_FALSE(studio.frame().effects().grade().wanted());
    CY_CHECK(studio.draw(graded(floor(), {.look = "looks/nothing.cygrade"}), kDown) == without);
    CY_REQUIRE_EQ(studio.frame().material_problems().size(), 1U);
    CY_CHECK_EQ(studio.frame().material_problems()[0].object, std::string("Colour Grading"));
    CY_CHECK(studio.draw(graded(floor(), {.warmth = 1.0F}), kDown) != without);
    // Nor does it leave anything behind.
    CY_CHECK(studio.draw(floor(), kDown) == without);
    CY_CHECK(studio.frame().material_problems().empty());
    // An exposure that meters goes on without the colours of the world before it.
    (void)studio.draw(exposed(floor(), true), kDown);
    const Picture metered = studio.draw(exposed(floor(), true), kDown);
    (void)studio.draw(graded(exposed(floor(), true), {.warmth = 1.0F, .vignette = 1.0F}), kDown);
    CY_CHECK(worst_difference(studio.draw(exposed(floor(), true), kDown), metered) <= 1U);
}

CY_TEST_CASE("warmth, saturation and a look's file colour the picture, at any exposure") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    for (const bool automatic : {false, true}) {
        const Scene scene = exposed(floor(), automatic);
        const auto plain = mean(studio.draw(scene, kDown));
        const auto warm = mean(studio.draw(graded(scene, {.warmth = 0.6F}), kDown, "grade-warm"));
        CY_CHECK_GT(warm[0] - warm[2], plain[0] - plain[2] + 8.0);
        const auto grey =
            mean(studio.draw(graded(scene, {.warmth = 0.6F, .saturation = 0.0F}), kDown));
        CY_CHECK_LT(std::abs(grey[0] - grey[2]), 1.5);
        const auto look = mean(studio.draw(
            graded(scene, {.look = "content/beauty/looks/warm.cygrade"}), kDown, "grade-look"));
        CY_CHECK_GT(look[0] - look[2], plain[0] - plain[2] + 2.0);
        CY_CHECK(studio.frame().material_problems().empty());
        CY_CHECK_EQ(studio.frame().effects().grade().graded(), true);
    }
}

CY_TEST_CASE("a look whose table is outside the project is named, and colours nothing") {
    const std::filesystem::path outside =
        std::filesystem::path(CY_TEST_BINARY_DIR) / "effects-look-outside";
    const std::filesystem::path project = outside / "project";
    std::filesystem::create_directories(project / "looks");
    std::filesystem::create_directories((project / kBlock).parent_path());
    std::filesystem::copy_file(std::filesystem::path(CY_TEST_PROJECT) / kBlock, project / kBlock,
                               std::filesystem::copy_options::overwrite_existing);
    for (const std::filesystem::path& folder : {outside, project}) {
        std::ofstream(folder / "inverted.cube", std::ios::trunc)
            << "LUT_3D_SIZE 2\n1 1 1\n0 1 1\n1 0 1\n0 0 1\n1 1 0\n0 1 0\n1 0 0\n0 0 0\n";
    }
    std::ofstream(project / "looks/out.cygrade") << "cygrade 1\ncube ../../inverted.cube\n";
    std::ofstream(project / "looks/in.cygrade") << "cygrade 1\ncube ../inverted.cube\n";
    Studio studio(false, {}, project.string());
    if (!studio.usable()) {
        return;
    }
    const Picture plain = studio.draw(floor(), kDown);
    CY_CHECK(studio.draw(graded(floor(), {.look = "looks/out.cygrade"}), kDown) == plain);
    CY_REQUIRE_EQ(studio.frame().material_problems().size(), 1U);
    CY_CHECK_EQ(studio.frame().material_problems()[0].object, std::string("Colour Grading"));
    // One beside it in the project is used.
    CY_CHECK(studio.draw(graded(floor(), {.look = "looks/in.cygrade"}), kDown) != plain);
    CY_CHECK(studio.frame().material_problems().empty());
}

CY_TEST_CASE("a look that is written again is seen in the next picture") {
    const std::filesystem::path project =
        std::filesystem::path(CY_TEST_BINARY_DIR) / "effects-look-project";
    std::filesystem::create_directories(project / "looks");
    std::filesystem::create_directories(project / "content/beauty/meshes");
    std::filesystem::copy_file(std::filesystem::path(CY_TEST_PROJECT) / kBlock, project / kBlock,
                               std::filesystem::copy_options::overwrite_existing);
    const std::filesystem::path file = project / "looks/day.cygrade";
    const auto write = [&file](const char* gain, i32 minutes) {
        std::ofstream(file, std::ios::trunc) << "cygrade 1\ngain " << gain << "\n";
        // A file system may hold no more than a second.
        std::filesystem::last_write_time(
            file, std::filesystem::file_time_type::clock::now() + std::chrono::minutes(minutes));
    };
    write("0.5 1 1", 0);
    Studio studio(false, {}, project.string());
    if (!studio.usable()) {
        return;
    }
    const Scene scene = graded(floor(), {.look = "looks/day.cygrade"});
    const auto first = mean(studio.draw(scene, kDown));
    write("1 1 0.5", 1);
    const auto second = mean(studio.draw(scene, kDown));
    CY_CHECK_LT(first[0], first[2] - 10.0);
    CY_CHECK_LT(second[2], second[0] - 10.0);
}

CY_TEST_CASE("a vignette darkens the corners alike and leaves the middle as it was") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Picture plain = studio.draw(floor(), kDown);
    const Picture dark = studio.draw(graded(floor(), {.vignette = 0.8F}), kDown, "grade-vignette");
    CY_CHECK_LT(std::abs(at(dark, kSize.width / 2, kSize.height / 2) -
                         at(plain, kSize.width / 2, kSize.height / 2)),
                1.5F);
    for (const u32 x : {2U, kSize.width - 3U}) {
        for (const u32 y : {2U, kSize.height - 3U}) {
            const f32 left = at(dark, x, y) / at(plain, x, y);
            CY_CHECK_GT(left, 0.17F);
            CY_CHECK_LT(left, 0.24F);
        }
    }
    // A circle: as dark as far from the middle to the side as upwards.
    const u32 away = 170;
    const f32 side = at(dark, (kSize.width / 2) + away, kSize.height / 2);
    const f32 above = at(dark, kSize.width / 2, (kSize.height / 2) - away);
    const f32 side_was = at(plain, (kSize.width / 2) + away, kSize.height / 2);
    const f32 above_was = at(plain, kSize.width / 2, (kSize.height / 2) - away);
    CY_CHECK_LT(side / side_was, 0.99F);
    CY_CHECK_LT(std::abs((side / side_was) - (above / above_was)), 0.02F);
}

CY_TEST_CASE("grain is even, stands still in a moment that is held, and is another in the next") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Picture plain = studio.draw(floor(), kDown);
    const Picture grainy =
        studio.draw(graded(floor(), {.grain = 0.5F}), kDown, "grade-grain", 2.0F);
    const auto noise = apart(grainy, plain);
    CY_TEST_MESSAGE("grain: ", noise[0], " levels off in the mean, ", noise[1], " about it");
    CY_CHECK_LT(std::abs(noise[0]), 0.4);
    CY_CHECK_GT(noise[1], 4.0);
    CY_CHECK_LT(noise[1], 12.0);
    CY_CHECK(studio.draw(graded(floor(), {.grain = 0.5F}), kDown, nullptr, 2.0F) == grainy);
    CY_CHECK(studio.draw(graded(floor(), {.grain = 0.5F}), kDown, nullptr, 2.02F) == grainy);
    CY_CHECK(studio.draw(graded(floor(), {.grain = 0.5F}), kDown, nullptr, 2.1F) != grainy);
    const auto twice = apart(studio.draw(graded(floor(), {.grain = 1.0F}), kDown), plain);
    CY_CHECK_GT(twice[1], noise[1] * 1.7);
}
