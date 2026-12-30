// SPDX-License-Identifier: MIT
// `smoke.editor_effects`, decals: a world's `Decal` objects on the surfaces it draws.

#include "effects_studio.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>

#include <chrono>
#include <filesystem>

using namespace cy;
using namespace cy::effects_test;

namespace {

namespace effects = cy::sample::effects;
namespace files = std::filesystem;

constexpr u32 kRed = 0xFF0000FFU;
constexpr u32 kGreen = 0xFF00FF00U;
constexpr u32 kBlue = 0xFFFF0000U;

/// A project with the block and one imported picture: red, green and blue quarters and a clear one,
/// left to right and then down.
class Project {
public:
    Project()
        : root_(files::temp_directory_path() /
                ("cy-decals-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
        files::create_directories(root_ / ".cy" / "cooked");
        files::create_directories((root_ / kBlock).parent_path());
        files::copy_file(files::path(CY_TEST_PROJECT) / kBlock, root_ / kBlock);
        constexpr u32 kSide = 64;
        std::vector<u8> texture;
        const auto put = [&texture](u32 value, u32 bytes) {
            for (u32 at = 0; at < bytes; ++at) {
                texture.push_back(static_cast<u8>((value >> (at * 8U)) & 0xFFU));
            }
        };
        put(1, 4);  // `import::CookedTexture::kVersion`
        put(3, 2);  // RGBA8
        put(0, 1);
        put(0, 1);  // linear
        put(kSide, 4);
        put(kSide, 4);
        put(1, 4);
        for (u32 at = 0; at < kSide * kSide; ++at) {
            const bool right = (at % kSide) >= kSide / 2U;
            const bool low = at / kSide >= kSide / 2U;
            const u32 texel = low ? (right ? 0U : kBlue) : (right ? kGreen : kRed);
            put(texel, 4);
        }
        const auto id = AssetId::parse(image());
        CY_REQUIRE(id.has_value());
        Array<u8> cooked(allocator());
        CY_REQUIRE(assets::write_cooked_asset(assets::AssetKind::Texture, assets::VariantKey{},
                                              {texture.data(), texture.size()}, cooked)
                       .has_value());
        const std::string path = (root_ / ".cy/cooked" / (image() + ".cyasset")).string();
        CY_REQUIRE(
            assets::fs::write_atomic(path.c_str(), cooked.data(), cooked.size()).has_value());
    }
    ~Project() {
        std::error_code ignored;
        files::remove_all(root_, ignored);
    }
    Project(const Project&) = delete;
    Project& operator=(const Project&) = delete;

    [[nodiscard]] static std::string image() { return "00112233445566778899aabbccddeeff"; }
    [[nodiscard]] std::string path() const { return root_.string(); }

private:
    files::path root_;
};

struct Paint {
    bool enabled = true;
    std::string image = {};
    Vec3 colour{1.0F, 1.0F, 1.0F};
    f32 opacity = 1.0F;
    f32 distance = 100.0F;
    i32 order = 0;
    bool on_characters = false;
    Vec3 middle{0.0F, 0.0F, 0.0F};
    Vec3 size{2.0F, 1.0F, 2.0F};
    Quat turn{0.0F, 0.0F, 0.0F, 1.0F};
};

Scene with(Scene scene, const Paint& paint, const char* name = "Decal") {
    return scene.object(name)
        .at(paint.middle, paint.size, paint.turn)
        .with("Decal", {{"bool", "enabled", paint.enabled ? "true" : "false"},
                        {"text", "image", quoted(paint.image)},
                        {"float", "colour.r", number(paint.colour.x)},
                        {"float", "colour.g", number(paint.colour.y)},
                        {"float", "colour.b", number(paint.colour.z)},
                        {"float", "opacity", number(paint.opacity)},
                        {"float", "distance_metres", number(paint.distance)},
                        {"int", "order", std::to_string(paint.order)},
                        {"bool", "on_characters", paint.on_characters ? "true" : "false"}});
}

/// A floor, and a wall along its north.
Scene room() {
    Scene scene;
    scene.box(Vec3{0.0F, -0.5F, 0.0F}, Vec3{40.0F, 1.0F, 40.0F})
        .box(Vec3{0.0F, 2.0F, -1.9F}, Vec3{12.0F, 4.0F, 1.0F})
        .sun(Vec3{0.3F, -1.0F, -1.0F}, 60000.0F);
    return scene;
}
const Camera kAbove = look(Vec3{0.0F, 4.0F, 3.0F}, Vec3{0.0F, 0.0F, 0.0F});

/// Which channel is the strongest at a place, or 'n' where none is by much.
char hue(const Picture& picture, Vec3 place) {
    const Vec2 spot = seen_at(kAbove, place);
    const u32 texel =
        picture[(static_cast<usize>(spot.y) * Extent{}.width) + static_cast<usize>(spot.x)];
    const u32 red = texel & 0xFFU;
    const u32 green = (texel >> 8U) & 0xFFU;
    const u32 blue = (texel >> 16U) & 0xFFU;
    if (red > green + 40U && red > blue + 40U) {
        return 'r';
    }
    if (green > red + 40U && green > blue + 40U) {
        return 'g';
    }
    return blue > red + 40U && blue > green + 40U ? 'b' : 'n';
}

const Vec3 kNorthWest{-0.5F, 0.0F, -0.5F};
const Vec3 kNorthEast{0.5F, 0.0F, -0.5F};
const Vec3 kSouthWest{-0.5F, 0.0F, 0.5F};
const Vec3 kSouthEast{0.5F, 0.0F, 0.5F};
const Vec3 kRedPaint{1.0F, 0.02F, 0.02F};
const Vec3 kGreenPaint{0.02F, 1.0F, 0.02F};

u64 identity_of(const ser::World& world, std::string_view name) {
    for (const ser::WorldNode& node : world.nodes()) {
        if (world.text(node.name) == name) {
            return node.identity;
        }
    }
    return 0;
}

}  // namespace

CY_TEST_CASE("a world whose decals are not to be seen is drawn as before, byte for byte") {
    const Project project;
    Studio studio(false, {}, project.path());
    if (!studio.usable()) {
        return;
    }
    const Picture without = studio.draw(room(), kAbove);
    CY_CHECK(studio.draw(with(room(), {.enabled = false}), kAbove) == without);
    CY_CHECK(studio.draw(with(room(), {.opacity = 0.0F}), kAbove) == without);
    // One whose picture is not there is not a plain patch in its place.
    CY_CHECK(studio.draw(with(room(), {.image = "ffeeddccbbaa99887766554433221100"}), kAbove) ==
             without);
    CY_CHECK_FALSE(studio.frame().effects().decals().active());
    CY_REQUIRE_EQ(studio.frame().material_problems().size(), 1U);
    CY_CHECK_EQ(studio.frame().material_problems()[0].object, std::string("Decal"));
    CY_CHECK(studio.draw(with(room(), {.colour = kRedPaint}), kAbove) != without);
    CY_CHECK_EQ(studio.frame().effects().decals().drawn(), 1U);
    CY_CHECK(studio.draw(room(), kAbove) == without);
}

CY_TEST_CASE("a picture lies on the ground upright, where its box is and nowhere else") {
    const Project project;
    Studio studio(false, {}, project.path());
    if (!studio.usable()) {
        return;
    }
    const Picture without = studio.draw(room(), kAbove);
    const Picture painted = studio.draw(with(room(), {.image = Project::image()}), kAbove, "decal");
    CY_CHECK_EQ(hue(painted, kNorthWest), 'r');
    CY_CHECK_EQ(hue(painted, kNorthEast), 'g');
    CY_CHECK_EQ(hue(painted, kSouthWest), 'b');
    for (const Vec3 untouched : {kSouthEast, Vec3{1.2F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.2F}}) {
        CY_CHECK_EQ(level_at(painted, kAbove, untouched), level_at(without, kAbove, untouched));
    }
    // A quarter turn to the left, seen from above.
    const Quat left = Quat::from_axis_angle(Vec3{0.0F, 1.0F, 0.0F}, 1.5707964F);
    const Picture turned =
        studio.draw(with(room(), {.image = Project::image(), .turn = left}), kAbove);
    CY_CHECK_EQ(hue(turned, kSouthWest), 'r');
    CY_CHECK_EQ(hue(turned, kNorthWest), 'g');
}

CY_TEST_CASE("a decal is not smeared down a wall, and one far away is gone") {
    const Project project;
    Studio studio(false, {}, project.path());
    if (!studio.usable()) {
        return;
    }
    // Its box holds the foot of the wall too, whose face is at z -1.4.
    const Paint paint{.colour = kRedPaint, .size = {2.0F, 1.0F, 4.0F}};
    const Vec3 wall{0.0F, 0.25F, -1.4F};
    const Picture painted = studio.draw(with(room(), paint), kAbove, "decal-wall");
    CY_CHECK_EQ(hue(painted, Vec3{0.0F, 0.0F, -1.0F}), 'r');
    CY_CHECK_NE(hue(painted, wall), 'r');
    // Turned to face south, it is painted on the wall and not on the floor.
    Paint upright = paint;
    upright.turn = Quat::from_axis_angle(Vec3{1.0F, 0.0F, 0.0F}, 1.5707964F);
    upright.middle = Vec3{0.0F, 0.5F, -1.4F};
    upright.size = Vec3{2.0F, 0.6F, 2.0F};
    const Picture facing = studio.draw(with(room(), upright), kAbove, "decal-upright");
    CY_CHECK_EQ(hue(facing, wall), 'r');
    CY_CHECK_NE(hue(facing, Vec3{0.0F, 0.0F, -1.0F}), 'r');
    // The camera is five metres away.
    Paint near = paint;
    near.distance = 3.0F;
    CY_CHECK(studio.draw(with(room(), near), kAbove) == studio.draw(room(), kAbove));
}

CY_TEST_CASE("what a skeleton moves takes a decal only when that asks to be on it") {
    const Project project;
    Studio studio(false, {}, project.path());
    if (!studio.usable() || !studio.frame().skinned_preview_supported()) {
        return;
    }
    // A flat back, a metre square, just above the ground.
    const std::vector<Vec3> corners = {
        {-0.5F, 0.2F, -0.5F}, {-0.5F, 0.2F, 0.5F}, {0.5F, 0.2F, 0.5F}, {0.5F, 0.2F, -0.5F}};
    const std::vector<Vec3> up(4, Vec3{0.0F, 1.0F, 0.0F});
    const std::vector<u16> joints(16, 0);
    std::vector<f32> weights;
    for (u32 vertex = 0; vertex < 4; ++vertex) {
        weights.insert(weights.end(), {1.0F, 0.0F, 0.0F, 0.0F});
    }
    const std::vector<u32> faces = {0, 1, 2, 0, 2, 3};
    const Mat4 rest = Mat4::from_translation(Vec3{});
    cy::sample::editor_window::SkinnedPreview body;
    body.mesh_identity = 1;
    body.positions = {corners.data(), corners.size()};
    body.normals = {up.data(), up.size()};
    body.joints = {joints.data(), joints.size()};
    body.weights = {weights.data(), weights.size()};
    body.indices = {faces.data(), faces.size()};
    body.matrices = {&rest, 1};
    CY_REQUIRE(studio.frame().set_skinned_preview(&body).has_value());
    const Vec3 back{0.0F, 0.2F, 0.0F};
    const Vec3 ground{0.8F, 0.0F, 0.0F};
    const Picture spared =
        studio.draw(with(room(), {.colour = kRedPaint}), kAbove, "decal-character");
    CY_CHECK_NE(hue(spared, back), 'r');
    CY_CHECK_EQ(hue(spared, ground), 'r');
    const Picture asked =
        studio.draw(with(room(), {.colour = kRedPaint, .on_characters = true}), kAbove);
    CY_CHECK_EQ(hue(asked, back), 'r');
    CY_CHECK_EQ(hue(asked, ground), 'r');
}

CY_TEST_CASE("the higher order lies over the lower, whichever object is first") {
    const Project project;
    Studio studio(false, {}, project.path());
    if (!studio.usable()) {
        return;
    }
    const auto both = [&](i32 red, i32 green) {
        return studio.draw(with(with(room(), {.colour = kRedPaint, .order = red}),
                                {.colour = kGreenPaint, .order = green}),
                           kAbove);
    };
    CY_CHECK_EQ(hue(both(1, 0), kNorthWest), 'r');
    CY_CHECK_EQ(hue(both(0, 1), kNorthWest), 'g');
    CY_CHECK_EQ(hue(both(0, 0), kNorthWest), 'g');
}

CY_TEST_CASE("a game places one that looks as an object of the world does, shown or not") {
    const Project project;
    Studio studio(false, {}, project.path());
    if (!studio.usable()) {
        return;
    }
    ser::World world(allocator());
    studio.read(with(room(), {.enabled = false, .colour = kRedPaint}, "Scorch"), world);
    const Picture before = studio.draw(world, kAbove);
    effects::PlacedDecal mark;
    mark.like = identity_of(world, "Scorch");
    mark.placed.center = kNorthEast;
    mark.placed.half_extent = Vec3{0.3F, 0.3F, 0.2F};
    // Out of the ground, as `Decal.mark` turns one.
    mark.placed.axis_y = Vec3{0.0F, 0.0F, -1.0F};
    mark.placed.axis_z = Vec3{0.0F, 1.0F, 0.0F};
    std::vector<effects::PlacedDecal> marks(256, mark);
    marks.front().placed.center = kSouthWest;
    studio.frame().place_decals({marks.data(), marks.size()});
    const Picture marked = studio.draw(world, kAbove, "decal-game");
    CY_CHECK_EQ(hue(marked, kNorthEast), 'r');
    CY_CHECK_EQ(hue(marked, kSouthWest), 'r');
    CY_CHECK_EQ(hue(marked, kNorthWest), 'n');
    CY_CHECK_EQ(studio.frame().effects().decals().drawn(), 256U);
    // Of an object that the world has not, there is no look.
    marks.front().like = 12345;
    studio.frame().place_decals({marks.data(), 1});
    CY_CHECK(studio.draw(world, kAbove) == before);
    studio.frame().place_decals({});
    CY_CHECK(studio.draw(world, kAbove) == before);
}
