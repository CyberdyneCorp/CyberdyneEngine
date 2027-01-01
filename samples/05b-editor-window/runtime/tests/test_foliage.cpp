// SPDX-License-Identifier: MIT
// smoke.editor_foliage — the editor's viewport draws the plants and grass painted on its terrain,
// where the terrain is.
//
// CY_FOLIAGE_COST=1 prints what a densely painted terrain costs at 1920 x 1080.
// CY_FOLIAGE_SHOT=<directory> writes the pictures the cases compare.

#include "authored_frame.h"
#include "painted_plants.h"

#include <cy/backends/rhi/null/null_device.h>
#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/foliage/painting.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/terrain/region.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "golden.h"
#include "motion_pixels.h"

namespace {

using namespace cy;
using namespace cy::sample::editor_window;
namespace ser = cy::scene::serialization;
namespace first_light = cy::sample::first_light;

constexpr u32 kWidth = 640;
constexpr u32 kHeight = 360;
constexpr f32 kExtent = 128.0F;

Allocator& allocator() {
    return system_allocator(MemoryDomain::Gpu);
}

/// A terrain with a sun `pitch` low over it, travelling toward positive x.
std::string document(f32 half_pitch) {
    std::string text = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "TerrainAuthoring"
  field 4 text "source" ""
type 3 runtime "LightSource"
  field 5 int "kind" ""
  field 6 float "intensity" ""
  field 7 float "range" ""
  field 8 float "inner_cone" ""
  field 9 float "outer_cone" ""
  field 10 bool "casts_shadow" ""
type 4 runtime "MeshRenderer"
  field 11 text "mesh" ""
node 0 - "test" "Terrain"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 ""
node 1 - "test" "Sun"
  component 1
)";
    // Turned to face along x, then down: yaw by -90 degrees about y, pitch about the light's x.
    const f32 s = std::sin(half_pitch);
    const f32 c = std::cos(half_pitch);
    const f32 r = std::sqrt(0.5F);
    text += "    field 1 " + std::to_string(-s * r) + " " + std::to_string(-c * r) + " " +
            std::to_string(-s * r) + " " + std::to_string(c * r) + "\n";
    text += R"(    field 2 0 0 0
    field 3 1 1 1
  component 3
    field 5 0
    field 6 90000
)";
    return text;
}

/// A light that casts, one that does not, and none.
enum class Light : u8 { Casting, Through, Out };

/// The same terrain after dark: a lamp nine metres over its middle, and a board across the half of
/// its light at negative x.
std::string lamplight(Light light) {
    const std::string sunlit = document(0.4F);
    return sunlit.substr(0, sunlit.find("node 1")) + R"(node 1 - "test" "Lamp"
  component 1
    field 1 -0.7071068 0 0 0.7071068
    field 2 64 9 64
    field 3 1 1 1
  component 3
    field 5 2
    field 6 )" +
           (light == Light::Out ? "0" : "9000000") + R"(
    field 7 30
    field 8 0.55
    field 9 0.6
    field 10 )" +
           (light == Light::Casting ? "true" : "false") + R"(
node 2 - "test" "Board"
  component 1
    field 1 0 0 0 1
    field 2 62 7 64
    field 3 2.35 0.05 5
  component 4
    field 11 "content/beauty/meshes/block.cyprim"
)";
}

/// The terrain with the sun beyond it, so that leaves and blades are lit through, and a board over
/// the half of it at less than 64 metres across.
std::string sunlight(Light light) {
    const Quat turned =
        Quat::look_rotation(normalize(Vec3{0.0F, -1.0F, 1.2F}), Vec3{0.0F, 1.0F, 0.0F});
    const std::string lamplit = lamplight(light);
    std::string text = lamplit.substr(0, lamplit.find("node 1")) + "node 1 - \"test\" \"Sun\"\n" +
                       "  component 1\n    field 1 " + std::to_string(turned.x) + " " +
                       std::to_string(turned.y) + " " + std::to_string(turned.z) + " " +
                       std::to_string(turned.w) + "\n    field 2 0 0 0\n    field 3 1 1 1\n";
    text += "  component 3\n    field 5 0\n    field 6 ";
    text += light == Light::Out ? "0" : "60000";
    text += light == Light::Casting ? "\n    field 10 true\n" : "\n    field 10 false\n";
    // Eight metres to the edge at 64, and long enough that its shadow is under all that is
    // measured.
    return text + R"(node 2 - "test" "Board"
  component 1
    field 1 0 0 0 1
    field 2 60 6 57
    field 3 4.705882 0.1 12
  component 4
    field 11 "content/beauty/meshes/block.cyprim"
)";
}

class Viewport {
public:
    explicit Viewport(u32 width = kWidth, u32 height = kHeight, bool temporal = true) {
        (void)rhi::vulkan::register_vulkan_backend();
        (void)rhi::null::register_null_backend();
        rhi::DeviceDescription description;
        description.application_name = "editor foliage";
        description.enable_validation = std::getenv("CY_FOLIAGE_COST") == nullptr;
        rhi::BackendSelection selection;
        auto made = rhi::create_device(allocator(), "vulkan", description, selection);
        if (!made) {
            return;
        }
        device_ = *made;
        if (device_->capabilities().backend() != rhi::BackendKind::Vulkan ||
            device_->global_texture_table().is_null()) {
            return;
        }
        frame_ = std::make_unique<AuthoredFrame>(allocator(), *device_);
        CY_REQUIRE(frame_->initialize(width, height, CY_TEST_PROJECT, temporal, temporal));
        light(0.4F);
    }
    ~Viewport() {
        if (frame_ != nullptr) {
            CY_CHECK_EQ(device_->statistics().validation_errors, 0U);
        }
        frame_.reset();
        if (device_ != nullptr) {
            rhi::destroy_device(allocator(), device_);
        }
    }
    Viewport(const Viewport&) = delete;
    Viewport& operator=(const Viewport&) = delete;

    [[nodiscard]] bool usable() const {
        if (frame_ == nullptr) {
            std::fprintf(stderr, "no Vulkan device on this machine\n");
        }
        return frame_ != nullptr;
    }
    [[nodiscard]] AuthoredFrame& frame() { return *frame_; }

    void light(f32 half_pitch) { show_world(document(half_pitch)); }
    void show_world(const std::string& text) {
        world_ = std::make_unique<ser::World>(allocator());
        CY_REQUIRE(ser::read_world(text, "worlds/terrain.cyworld", *world_).has_value());
        reflect::TypeRegistry types;
        CY_REQUIRE(reflect::register_scene_types(types).has_value());
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(types, schema).has_value());
        CY_REQUIRE(ser::resolve_against(*world_, schema).has_value());
    }
    void show(const terrain::RegionSnapshot& snapshot, f32 extent) {
        CY_REQUIRE(frame_->set_terrain(nullptr, 0.0F, 0));
        CY_REQUIRE(frame_->set_terrain(&snapshot, extent, ++generation_));
    }
    std::vector<u32> draw(Vec3 eye, Vec3 forward, f32 seconds = 0.0F, f32 fov = 0.9F) {
        first_light::Camera camera;
        camera.position[0] = static_cast<f64>(eye.x);
        camera.position[1] = static_cast<f64>(eye.y);
        camera.position[2] = static_cast<f64>(eye.z);
        camera.forward = normalize(forward);
        camera.up = Vec3{0.0F, 1.0F, 0.0F};
        camera.fov_y_radians = fov;
        camera.near_plane = 0.1F;
        CY_REQUIRE(frame_->render(*world_, camera, false, nullptr, seconds));
        const Span<const u32> pixels = frame_->pixels();
        return {pixels.begin(), pixels.end()};
    }

private:
    rhi::Device* device_ = nullptr;
    std::unique_ptr<AuthoredFrame> frame_;
    std::unique_ptr<ser::World> world_;
    u64 generation_ = 0;
};

terrain::RegionDescription land() {
    terrain::RegionDescription region;
    region.terrain = 7;
    region.tiles = 2;
    region.extent = kExtent;
    return region;
}

/// Flat ground at `height`.
terrain::RegionSnapshot flat(f32 height) {
    terrain::ModifierStack stack(allocator(), terrain::region_layout(land()), 0x29);
    terrain::TerrainGenerator generator;
    generator.base_height = height;
    generator.octaves = 0;
    stack.set_generator(generator);
    auto snapshot = terrain::evaluate_region(allocator(), stack, land());
    CY_REQUIRE(snapshot.has_value());
    return std::move(*snapshot);
}

enum Kind : u32 { Fir = 0, Fern, Grass };

/// What an author paints, and the strokes of it.
class Painter {
public:
    Painter() : painted_(allocator()) {}

    void stroke(Kind kind, f32 x, f32 z, f32 radius,
                foliage::PaintOp op = foliage::PaintOp::Paint) {
        foliage::PaintStroke stroke;
        stroke.species = kind;
        stroke.op = op;
        stroke.radius = radius;
        stroke.falloff = 0.0F;
        stroke.first_dab = static_cast<u32>(dabs_.size());
        stroke.dab_count = 1;
        dabs_.push_back({x, z, 1.0F});
        strokes_.push_back(stroke);
    }
    void grow(const terrain::RegionSnapshot& ground) {
        foliage::PaintSpecies species[3];
        species[Fir] = {foliage::species_id("fir"), false, 4.0F, 0.9F, 1.1F, 2.0F};
        species[Fern] = {foliage::species_id("fern"), false, 1.0F, 0.9F, 1.1F, 4.0F};
        species[Grass] = {foliage::species_id("grass"), true, 1.0F, 1.0F, 1.0F, 0.0F};
        foliage::PaintRequest request;
        request.seed = 29;
        request.species = {species, 3};
        request.strokes = {strokes_.data(), strokes_.size()};
        request.dabs = {dabs_.data(), dabs_.size()};
        CY_REQUIRE(painted_.update(request, foliage::RegionGround(land(), ground)));
    }
    void show(Viewport& view) const { CY_REQUIRE(view.frame().set_foliage(&painted_, {keys_, 3})); }
    [[nodiscard]] const foliage::PaintedFoliage& painted() const { return painted_; }

private:
    std::string keys_[3] = {"fir", "fern", "grass"};
    std::vector<foliage::PaintStroke> strokes_;
    std::vector<foliage::PaintDab> dabs_;
    foliage::PaintedFoliage painted_;
};

/// Looking level at the middle of the terrain, from its near edge.
constexpr Vec3 kEye{64.0F, 14.0F, 118.0F};
constexpr Vec3 kLevel{0.0F, -0.12F, -1.0F};

struct Change {
    u32 pixels = 0;
    /// The rows it is between.
    u32 top = kHeight;
    u32 bottom = 0;
};

Change changed(const std::vector<u32>& a, const std::vector<u32>& b) {
    Change out;
    for (usize at = 0; at < a.size(); ++at) {
        i32 worst = 0;
        for (u32 shift = 0; shift < 24; shift += 8) {
            worst = std::max(worst, std::abs(static_cast<i32>((a[at] >> shift) & 0xFFU) -
                                             static_cast<i32>((b[at] >> shift) & 0xFFU)));
        }
        if (worst > 24) {
            const u32 row = static_cast<u32>(at) / kWidth;
            ++out.pixels;
            out.top = std::min(out.top, row);
            out.bottom = std::max(out.bottom, row);
        }
    }
    return out;
}

void keep(const char* name, u32 width, u32 height, const std::vector<u32>& pixels) {
    const char* directory = std::getenv("CY_FOLIAGE_SHOT");
    if (directory == nullptr) {
        return;
    }
    render_test::Image image(allocator());
    image.width = width;
    image.height = height;
    CY_REQUIRE(image.texels.append({pixels.data(), pixels.size()}));
    CY_CHECK(render_test::write_png((std::string(directory) + "/" + name + ".png").c_str(), image));
}

}  // namespace

CY_TEST_CASE("painted trees stand on the terrain and rise with it") {
    Viewport view;
    if (!view.usable()) {
        return;
    }
    const terrain::RegionSnapshot low = flat(0.0F);
    view.show(low, kExtent);
    const std::vector<u32> bare = view.draw(kEye, kLevel);

    Painter painter;
    painter.stroke(Fir, 64.0F, 64.0F, 14.0F);
    painter.grow(low);
    CY_REQUIRE(painter.painted().plant_count() > 10U);
    painter.show(view);
    const std::vector<u32> wooded = view.draw(kEye, kLevel);
    keep("trees", kWidth, kHeight, wooded);
    CY_CHECK_EQ(view.frame().foliage_drawn().plants, painter.painted().plant_count());
    CY_CHECK_EQ(view.frame().foliage_drawn().placed, painter.painted().plant_count());
    const Change grown = changed(bare, wooded);
    CY_CHECK_GT(grown.pixels, 6000U);

    // The same trees after the ground is raised six metres.
    const terrain::RegionSnapshot high = flat(6.0F);
    view.show(high, kExtent);
    painter.show(view);
    painter.grow(high);
    painter.show(view);
    const std::vector<u32> raised = view.draw(kEye, kLevel);
    keep("trees-raised", kWidth, kHeight, raised);
    Painter none;
    none.grow(high);
    none.show(view);
    const Change after = changed(view.draw(kEye, kLevel), raised);
    CY_CHECK_GT(after.pixels, 6000U);
    CY_CHECK_LT(after.top + 20U, grown.top);
}

CY_TEST_CASE("painted grass grows where it is painted") {
    Viewport view;
    if (!view.usable()) {
        return;
    }
    const terrain::RegionSnapshot ground = flat(0.0F);
    view.show(ground, kExtent);
    constexpr Vec3 kLow{64.0F, 1.7F, 74.0F};
    const std::vector<u32> bare = view.draw(kLow, Vec3{0.0F, -0.25F, -1.0F});
    Painter painter;
    painter.stroke(Grass, 64.0F, 64.0F, 7.0F);
    painter.grow(ground);
    painter.show(view);
    const std::vector<u32> grassy = view.draw(kLow, Vec3{0.0F, -0.25F, -1.0F});
    keep("grass", kWidth, kHeight, grassy);
    CY_CHECK_GT(view.frame().foliage_drawn().grass_patches, 0U);
    CY_CHECK_GT(changed(bare, grassy).pixels, 10000U);
    // Behind the painted patch there is none.
    const std::vector<u32> away = view.draw(Vec3{64.0F, 1.7F, 40.0F}, Vec3{0.0F, -0.25F, -1.0F});
    CY_CHECK_EQ(view.frame().foliage_drawn().grass_patches, 0U);
    (void)away;
}

namespace {

/// The ground, the ferns on it and then the grass, before a light that a board keeps from the left
/// half of the picture. `world` is the world with the light in a state,
/// and `leak` how much brighter the shaded half may be than with no light at all.
void check_shaded_half(const char* light, std::string (*world)(Light), f32 leak, Viewport& view) {
    const terrain::RegionSnapshot ground = flat(0.0F);
    view.show(ground, kExtent);
    constexpr Vec3 kNear{64.0F, 3.5F, 74.0F};
    constexpr Vec3 kDown{0.0F, -0.35F, -1.0F};
    // The mean brightness of the left and the right of the middle of the picture.
    struct Halves {
        f32 left = 0.0F;
        f32 right = 0.0F;
    };
    const auto halves = [](const std::vector<u32>& picture) {
        Halves sum;
        for (u32 y = 170; y < 230; ++y) {
            for (u32 x = 0; x < 100; ++x) {
                const usize row = static_cast<usize>(y) * kWidth;
                sum.left += static_cast<f32>((picture[row + 180 + x] >> 8U) & 0xFFU);
                sum.right += static_cast<f32>((picture[row + 360 + x] >> 8U) & 0xFFU);
            }
        }
        return Halves{sum.left / 6000.0F, sum.right / 6000.0F};
    };
    const auto check = [&](const char* on) {
        const std::string named = std::string(light) + "-" + on;
        const char* const name = named.c_str();
        view.show_world(world(Light::Out));
        const Halves dark = halves(view.draw(kNear, kDown));
        view.show_world(world(Light::Through));
        const Halves through = halves(view.draw(kNear, kDown));
        view.show_world(world(Light::Casting));
        const std::vector<u32> picture = view.draw(kNear, kDown);
        keep(name, kWidth, kHeight, picture);
        const Halves cast = halves(picture);
        std::printf("%s: left %.1f, right %.1f; without a map %.1f, %.1f\n", name,
                    static_cast<double>(cast.left), static_cast<double>(cast.right),
                    static_cast<double>(through.left), static_cast<double>(through.right));
        CY_CHECK_LT(cast.left, through.left - 15.0F);
        CY_CHECK_NEAR(cast.right, through.right, 6.0F);
        // None of the light gets there, through a leaf or a blade either.
        std::printf("  with no light: left %.2f and in shadow %.2f\n",
                    static_cast<double>(dark.left), static_cast<double>(cast.left));
        CY_CHECK_NEAR(cast.left, dark.left, leak);
    };
    check("ground");
    for (const Kind kind : {Fern, Grass}) {
        Painter painter;
        painter.stroke(kind, 64.0F, 64.0F, 9.0F);
        painter.grow(ground);
        painter.show(view);
        check(kind == Fern ? "ferns" : "grass");
        CY_CHECK_GT(kind == Fern ? view.frame().foliage_drawn().plants
                                 : view.frame().foliage_drawn().grass_patches,
                    0U);
    }
}

}  // namespace

CY_TEST_CASE("the ground, its plants and its grass take a spot's shadow") {
    Viewport view;
    if (view.usable()) {
        // The tips of some blades are above the board's shadow.
        check_shaded_half("lamp", &lamplight, 2.0F, view);
    }
}

CY_TEST_CASE("the ground, its plants and its grass take the sun's shadow from its cascades") {
    Viewport view;
    if (!view.usable()) {
        return;
    }
    check_shaded_half("sun", &sunlight, 0.4F, view);
    // What was measured lies between eight and sixteen metres away.
    CY_CHECK_GE(view.frame().sun_shadows().cascade_count, 2U);
    CY_CHECK_EQ(view.frame().sun_shadows().cascades[1].reach, 16.0F);
}

CY_TEST_CASE("erasing everything leaves the picture as it was") {
    Viewport view(kWidth, kHeight, false);
    if (!view.usable()) {
        return;
    }
    const terrain::RegionSnapshot ground = flat(0.0F);
    view.show(ground, kExtent);
    const std::vector<u32> bare = view.draw(kEye, kLevel);
    Painter painter;
    painter.stroke(Fir, 64.0F, 64.0F, 14.0F);
    painter.grow(ground);
    painter.show(view);
    CY_CHECK(view.draw(kEye, kLevel) != bare);
    painter.stroke(Fir, 64.0F, 64.0F, 20.0F, foliage::PaintOp::Erase);
    painter.grow(ground);
    CY_CHECK_EQ(painter.painted().plant_count(), 0U);
    painter.show(view);
    CY_CHECK(view.draw(kEye, kLevel) == bare);
}

CY_TEST_CASE("more plants than a frame holds draws the nearest and says how many it left out") {
    Viewport view;
    if (!view.usable()) {
        return;
    }
    const terrain::RegionSnapshot ground = flat(0.0F);
    view.show(ground, kExtent);
    // Down at the ground a few metres ahead.
    constexpr Vec3 kAbove{64.0F, 3.0F, 66.0F};
    constexpr Vec3 kDown{0.0F, -1.0F, -0.6F};
    const std::vector<u32> bare = view.draw(kAbove, kDown);
    Painter painter;
    painter.stroke(Fern, 64.0F, 64.0F, 60.0F);
    painter.grow(ground);
    painter.show(view);
    const std::vector<u32> ferns = view.draw(kAbove, kDown);
    const FoliageDrawn& drawn = view.frame().foliage_drawn();
    CY_CHECK_EQ(drawn.placed, PaintedPlants::kCapacity);
    CY_CHECK_EQ(drawn.over_capacity, painter.painted().plant_count() - PaintedPlants::kCapacity);
    keep("nearest", kWidth, kHeight, ferns);
    CY_CHECK_GT(changed(bare, ferns).pixels, 10000U);
}

namespace {

/// The longest motion of anything drawn, in pixels.
f32 farthest_motion(const AuthoredFrame& frame) {
    const Span<const u32> motion = frame.motion_texels();
    CY_REQUIRE_EQ(motion.size(), usize{kWidth} * kHeight);
    // The first pixel is sky, and holds what nothing drawn leaves there.
    const u32 nothing = motion[0];
    f32 farthest = 0.0F;
    for (const u32 texel : motion) {
        if (texel != nothing) {
            farthest = std::max(farthest, length(motion_pixels(texel, kWidth, kHeight)));
        }
    }
    return farthest;
}

}  // namespace

// A plant that came within reach moved every later plant's row, and each took the motion of the
// plant whose row it now had.
CY_TEST_CASE("a plant that comes into view does not move the others") {
    Viewport view;
    if (!view.usable()) {
        return;
    }
    const terrain::RegionSnapshot ground = flat(0.0F);
    view.show(ground, kExtent);
    Painter painter;
    painter.stroke(Fern, 64.0F, 64.0F, 60.0F);
    painter.grow(ground);
    painter.show(view);
    // Walking in through a long lens: a step moves nothing in the picture by two pixels, and the
    // plants stand further apart than that.
    const auto walk = [&view](u32 step) {
        const f32 away = 420.0F - static_cast<f32>(step);
        (void)view.draw(Vec3{64.0F, 0.2F * away, 64.0F + away}, Vec3{0.0F, -0.2F, -1.0F}, 0.0F,
                        0.12F);
        return view.frame().foliage_drawn().placed;
    };
    u32 placed = walk(0);
    f32 farthest = 0.0F;
    for (u32 step = 1; step <= 8; ++step) {
        const u32 more = walk(step);
        CY_CHECK_GT(more, placed);
        placed = more;
        CY_CHECK_FALSE(view.frame().history_dropped());
        farthest = std::max(farthest, farthest_motion(view.frame()));
    }
    CY_CHECK_LT(placed, painter.painted().plant_count());
    std::printf("plants arriving: the farthest motion is %.2f px\n", static_cast<double>(farthest));
    CY_CHECK_GT(farthest, 0.0F);
    CY_CHECK_LT(farthest, 2.0F);
}

namespace {

/// The sunlit terrain in a wind of `speed` along x.
std::string windy(f32 speed) {
    std::string text = document(0.4F);
    text.insert(text.find("node 0"), R"(type 5 runtime "Wind"
  field 20 float "direction_degrees" ""
  field 21 float "speed_mps" ""
)");
    return text + "node 2 - \"test\" \"Wind\"\n  component 5\n    field 20 0\n    field 21 " +
           std::to_string(speed) + "\n";
}

constexpr Vec3 kLow{64.0F, 1.7F, 74.0F};
constexpr Vec3 kAhead{0.0F, -0.15F, -1.0F};

/// How many of the picture's pixels a third of a second changes.
u32 stirred(Viewport& view, const std::string& world) {
    view.show_world(world);
    const std::vector<u32> before = view.draw(kLow, kAhead, 20.0F);
    return changed(before, view.draw(kLow, kAhead, 20.35F)).pixels;
}

/// The longest motion of what is drawn in a sixtieth of a second, in pixels.
f32 swayed(Viewport& view, const std::string& world) {
    view.show_world(world);
    (void)view.draw(kLow, kAhead, 20.0F);
    (void)view.draw(kLow, kAhead, 20.0F + (1.0F / 60.0F));
    CY_CHECK_GT(view.frame().foliage_drawn().grass_patches, 0U);
    return farthest_motion(view.frame());
}

}  // namespace

CY_TEST_CASE("trees move as the world's wind blows, and not without any") {
    Viewport view(kWidth, kHeight, false);
    if (!view.usable()) {
        return;
    }
    const terrain::RegionSnapshot ground = flat(0.0F);
    view.show(ground, kExtent);
    Painter painter;
    painter.stroke(Fern, 64.0F, 64.0F, 7.0F);
    painter.stroke(Fir, 64.0F, 40.0F, 10.0F);
    painter.grow(ground);
    painter.show(view);
    const u32 usual = stirred(view, document(0.4F));
    const u32 still = stirred(view, windy(0.0F));
    const u32 strong = stirred(view, windy(14.0F));
    std::printf("pixels stirred: %u in still air, %u as usual, %u in a strong wind\n", still, usual,
                strong);
    CY_CHECK_EQ(still, 0U);
    CY_CHECK_GT(usual, 500U);
    CY_CHECK_GT(strong, usual * 3U / 2U);
}

CY_TEST_CASE("grass moves as the world's wind blows, and not without any") {
    Viewport view;
    if (!view.usable()) {
        return;
    }
    const terrain::RegionSnapshot ground = flat(0.0F);
    view.show(ground, kExtent);
    Painter painter;
    painter.stroke(Grass, 64.0F, 64.0F, 7.0F);
    painter.grow(ground);
    painter.show(view);
    const f32 usual = swayed(view, document(0.4F));
    const f32 still = swayed(view, windy(0.0F));
    const f32 strong = swayed(view, windy(14.0F));
    std::printf("grass moves %.3f px in still air, %.3f as usual, %.3f in a strong wind\n",
                static_cast<double>(still), static_cast<double>(usual),
                static_cast<double>(strong));
    CY_CHECK_LT(still, 0.01F);
    CY_CHECK_GT(usual, 0.1F);
    CY_CHECK_GT(strong, usual * 1.5F);
}

CY_TEST_CASE("what a densely painted terrain costs") {
    if (std::getenv("CY_FOLIAGE_COST") == nullptr) {
        return;
    }
    Viewport view(1920, 1080);
    if (!view.usable()) {
        return;
    }
    const terrain::RegionSnapshot ground = flat(0.0F);
    view.show(ground, kExtent);
    const auto time = [&view](const char* what) {
        std::vector<f64> frames;
        for (u32 frame = 0; frame < 90; ++frame) {
            const auto started = std::chrono::steady_clock::now();
            const auto drawn = view.draw(kEye, kLevel, static_cast<f32>(frame) / 60.0F);
            if (frame >= 10) {
                frames.push_back(std::chrono::duration<f64, std::milli>(
                                     std::chrono::steady_clock::now() - started)
                                     .count());
            }
            if (frame == 89) {
                keep(what, 1920, 1080, drawn);
            }
        }
        std::ranges::sort(frames);
        const FoliageDrawn& drawn = view.frame().foliage_drawn();
        std::printf(
            "editor foliage %s placed=%u of %u grass_patches=%u median_ms=%.2f max_ms=%.2f\n", what,
            drawn.placed, drawn.plants, drawn.grass_patches, frames[frames.size() / 2],
            frames[frames.size() - 1]);
    };
    time("bare");
    Painter painter;
    painter.stroke(Fir, 64.0F, 64.0F, 60.0F);
    painter.stroke(Grass, 64.0F, 64.0F, 60.0F);
    painter.grow(ground);
    painter.show(view);
    time("trees and grass");
    painter.stroke(Fern, 64.0F, 64.0F, 60.0F);
    painter.grow(ground);
    painter.show(view);
    time("trees, grass and ferns");
}
