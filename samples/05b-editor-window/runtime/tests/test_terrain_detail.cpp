// SPDX-License-Identifier: MIT
// smoke.editor_terrain_detail — the editor's viewport draws a large terrain as tiles of the level
// each needs, and only those in view.
//
// Compared with the same frame drawn at full detail, without temporal accumulation, so a picture is
// one evaluation's.
//
// CY_TERRAIN_DETAIL_SHOT=<directory> writes the pictures the guide shows.
// CY_TERRAIN_DETAIL_COST=1 prints what terrains of one, two and four kilometres cost at 1920 x 1080
// along a fast flight.

#include "authored_frame.h"

#include <cy/backends/rhi/null/null_device.h>
#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/terrain/region.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "golden.h"

namespace {

using namespace cy;
using namespace cy::sample::editor_window;
namespace ser = cy::scene::serialization;
namespace first_light = cy::sample::first_light;

constexpr u32 kWidth = 640;
constexpr u32 kHeight = 360;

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

struct Land {
    const char* name;
    f32 height;
    f32 period;
    f32 fine_height;
    f32 fine_period;
};
/// Crags a few quads across, which need full detail a long way off.
constexpr Land kJagged{"jagged", 70.0F, 420.0F, 8.4F, 60.0F};
/// Broad hills with gentle detail on them.
constexpr Land kRolling{"rolling", 120.0F, 1400.0F, 4.0F, 260.0F};

terrain::RegionSnapshot hills(u32 tiles, f32 extent, const Land& land = kJagged) {
    terrain::RegionDescription region;
    region.terrain = 7;
    region.tiles = tiles;
    region.extent = extent;
    terrain::ModifierStack stack(allocator(), terrain::region_layout(region), 0x29);
    const auto all =
        terrain::TerrainBounds{0.0, 0.0, static_cast<f64>(extent), static_cast<f64>(extent)};
    for (u32 scale = 0; scale < 2; ++scale) {
        terrain::Modifier noise;
        noise.kind = terrain::ModifierKind::Noise;
        noise.bounds = all;
        noise.amplitude = scale == 0 ? land.height : land.fine_height;
        noise.period = scale == 0 ? land.period : land.fine_period;
        noise.iterations = 4;
        noise.seed = 11 + scale;
        CY_REQUIRE(stack.add(noise).has_value());
    }
    auto snapshot = terrain::evaluate_region(allocator(), stack, region);
    CY_REQUIRE(snapshot.has_value());
    return std::move(*snapshot);
}

/// Every tile in view at full detail.
constexpr terrain::DetailPolicy kFull{0.0F, 1.0e-6F, 0.0F};

class Viewport {
public:
    explicit Viewport(u32 width = kWidth, u32 height = kHeight, bool temporal = false) {
        (void)rhi::vulkan::register_vulkan_backend();
        (void)rhi::null::register_null_backend();
        rhi::DeviceDescription description;
        description.application_name = "editor terrain detail";
        description.enable_validation = std::getenv("CY_TERRAIN_DETAIL_COST") == nullptr;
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
        CY_REQUIRE(frame_->initialize(width, height, CY_TEST_PROJECT, temporal));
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

    void light(f32 half_pitch) {
        world_ = std::make_unique<ser::World>(allocator());
        CY_REQUIRE(
            ser::read_world(document(half_pitch), "worlds/terrain.cyworld", *world_).has_value());
        reflect::TypeRegistry types;
        CY_REQUIRE(reflect::register_scene_types(types).has_value());
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(types, schema).has_value());
        CY_REQUIRE(ser::resolve_against(*world_, schema).has_value());
    }
    void show(const terrain::RegionSnapshot& snapshot, f32 extent) {
        CY_REQUIRE(frame_->set_terrain(&snapshot, extent, ++generation_));
    }
    std::vector<u32> draw(Vec3 eye, Vec3 forward) {
        first_light::Camera camera;
        camera.position[0] = static_cast<f64>(eye.x);
        camera.position[1] = static_cast<f64>(eye.y);
        camera.position[2] = static_cast<f64>(eye.z);
        camera.forward = normalize(forward);
        camera.up = Vec3{0.0F, 1.0F, 0.0F};
        camera.fov_y_radians = 0.9F;
        camera.near_plane = 0.1F;
        CY_REQUIRE(frame_->render(*world_, camera, false, nullptr, 0.0F));
        const Span<const u32> pixels = frame_->pixels();
        return {pixels.begin(), pixels.end()};
    }

private:
    rhi::Device* device_ = nullptr;
    std::unique_ptr<AuthoredFrame> frame_;
    std::unique_ptr<ser::World> world_;
    u64 generation_ = 0;
};

/// The channel furthest apart in one pixel of two pictures.
i32 apart(u32 a, u32 b) {
    i32 worst = 0;
    for (u32 shift = 0; shift < 24; shift += 8) {
        worst = std::max(worst, std::abs(static_cast<i32>((a >> shift) & 0xFFU) -
                                         static_cast<i32>((b >> shift) & 0xFFU)));
    }
    return worst;
}

struct Difference {
    f64 mean = 0.0;
    /// The share of pixels more than sixteen levels apart.
    f64 plain = 0.0;
};

Difference compare(const std::vector<u32>& a, const std::vector<u32>& b) {
    Difference out;
    for (usize at = 0; at < a.size(); ++at) {
        const i32 levels = apart(a[at], b[at]);
        out.mean += levels;
        out.plain += levels > 16 ? 1.0 : 0.0;
    }
    out.mean /= static_cast<f64>(a.size());
    out.plain /= static_cast<f64>(a.size());
    return out;
}

void write_picture(const std::string& directory, const char* name, u32 width, u32 height,
                   const std::vector<u32>& pixels) {
    render_test::Image image(allocator());
    image.width = width;
    image.height = height;
    CY_REQUIRE(image.texels.append(Span<const u32>(pixels.data(), pixels.size())));
    const std::string file = directory + "/" + name;
    CY_CHECK(render_test::write_png(file.c_str(), image).has_value());
}

}  // namespace

CY_TEST_CASE("a large terrain draws far fewer triangles and looks as it does at full detail") {
    Viewport view;
    if (!view.usable()) {
        return;
    }
    constexpr f32 kExtent = 1024.0F;
    const terrain::RegionSnapshot snapshot = hills(8, kExtent);
    view.show(snapshot, kExtent);
    const Vec3 eye{500.0F, 130.0F, 1000.0F};
    const Vec3 forward{0.0F, -0.25F, -1.0F};
    const std::vector<u32> picture = view.draw(eye, forward);
    const TerrainDrawn chosen = view.frame().terrain_drawn();
    view.frame().set_terrain_detail(kFull);
    const std::vector<u32> full = view.draw(eye, forward);
    const TerrainDrawn all = view.frame().terrain_drawn();

    const Difference difference = compare(picture, full);
    std::fprintf(stderr,
                 "terrain detail: %llu triangles against %llu at full detail and %u in all; "
                 "mean difference %.3f levels, %.3f%% of pixels over 16\n",
                 static_cast<unsigned long long>(chosen.triangles),
                 static_cast<unsigned long long>(all.triangles),
                 static_cast<u32>(snapshot.indices.size() / 3), difference.mean,
                 difference.plain * 100.0);
    CY_CHECK_EQ(all.tiles, 64U);
    CY_CHECK(all.seen < 64U);
    CY_CHECK(chosen.triangles * 2 < all.triangles);
    CY_CHECK(difference.mean < 1.0);
    CY_CHECK(difference.plain < 0.005);
}

CY_TEST_CASE("a tile behind the camera is not drawn, and a hill there still throws its shadow") {
    Viewport view;
    if (!view.usable()) {
        return;
    }
    constexpr f32 kExtent = 512.0F;
    terrain::RegionSnapshot snapshot = hills(8, kExtent);
    for (Vec3& at : snapshot.positions) {
        at.y = 0.0F;
    }
    for (Vec3& normal : snapshot.normals) {
        normal = Vec3{0.0F, 1.0F, 0.0F};
    }
    // The sun is behind the camera and low. Raise a wall there, out of the picture.
    view.light(0.12F);
    const Vec3 eye{200.0F, 6.0F, 256.0F};
    const Vec3 forward{1.0F, -0.1F, 0.0F};
    view.show(snapshot, kExtent);
    const std::vector<u32> open = view.draw(eye, forward);
    for (Vec3& at : snapshot.positions) {
        if (at.x >= 140.0F && at.x <= 150.0F) {
            at.y = 60.0F;
        }
    }
    CY_REQUIRE(view.frame().set_terrain(nullptr, 0.0F, 0));
    view.show(snapshot, kExtent);
    const std::vector<u32> shaded = view.draw(eye, forward);
    CY_CHECK(view.frame().terrain_drawn().shadow_only > 0U);
    CY_CHECK(view.frame().terrain_drawn().seen < view.frame().terrain_drawn().tiles);
    const Difference difference = compare(open, shaded);
    std::fprintf(stderr, "a hill behind the camera: %.1f%% of pixels over 16 levels darker\n",
                 difference.plain * 100.0);
    CY_CHECK(difference.plain > 0.1);
}

CY_TEST_CASE("the guide's pictures, when asked") {
    const char* asked = std::getenv("CY_TERRAIN_DETAIL_SHOT");
    if (asked == nullptr) {
        return;
    }
    const std::string directory = asked;
    constexpr u32 kWide = 1600;
    constexpr u32 kHigh = 900;
    Viewport view(kWide, kHigh);
    if (!view.usable()) {
        return;
    }
    constexpr f32 kExtent = 4096.0F;
    view.show(hills(16, kExtent, kRolling), kExtent);
    const Vec3 eye{1900.0F, 420.0F, 3900.0F};
    const Vec3 forward{0.1F, -0.18F, -1.0F};
    const std::vector<u32> levels = view.draw(eye, forward);
    const u64 drawn = view.frame().terrain_drawn().triangles;
    write_picture(directory, "levels.png", kWide, kHigh, levels);
    view.frame().set_terrain_detail(kFull);
    const std::vector<u32> full = view.draw(eye, forward);
    write_picture(directory, "full.png", kWide, kHigh, full);
    const Difference difference = compare(levels, full);
    std::fprintf(stderr,
                 "picture: %llu triangles against %llu; mean difference %.3f levels, %.3f%% of "
                 "pixels over 16\n",
                 static_cast<unsigned long long>(drawn),
                 static_cast<unsigned long long>(view.frame().terrain_drawn().triangles),
                 difference.mean, difference.plain * 100.0);
}

CY_TEST_CASE("what large terrains cost along a fast flight, when asked") {
    if (std::getenv("CY_TERRAIN_DETAIL_COST") == nullptr) {
        return;
    }
    const struct {
        Land land;
        u32 tiles;
        f32 extent;
    } sizes[] = {{kJagged, 8, 1024.0F},  {kJagged, 16, 2048.0F},  {kJagged, 16, 4096.0F},
                 {kRolling, 8, 1024.0F}, {kRolling, 16, 2048.0F}, {kRolling, 16, 4096.0F}};
    for (const auto& size : sizes) {
        Viewport view(1920, 1080, true);
        if (!view.usable()) {
            return;
        }
        view.show(hills(size.tiles, size.extent, size.land), size.extent);
        constexpr u32 kFrames = 180;
        std::vector<f64> wall;
        std::vector<f64> opaque;
        u64 triangles = 0;
        u64 most = 0;
        u32 draws = 0;
        // The whole width in three seconds, sixty metres over the highest ground.
        for (u32 index = 0; index < kFrames; ++index) {
            const f32 along = static_cast<f32>(index) / static_cast<f32>(kFrames - 1);
            const Vec3 eye{size.extent * 0.45F, 150.0F, size.extent * (0.98F - (0.96F * along))};
            const f32 turn = 0.6F * std::sin(along * 12.0F);
            (void)view.draw(eye, Vec3{turn, -0.2F, -1.0F});
            wall.push_back(view.frame().last_frame_ms());
            opaque.push_back(view.frame().opaque_device_ms());
            const TerrainDrawn& drawn = view.frame().terrain_drawn();
            triangles += drawn.triangles;
            most = std::max(most, drawn.triangles);
            draws = std::max(draws, drawn.seen + drawn.shadow_only);
        }
        std::ranges::sort(wall);
        std::ranges::sort(opaque);
        std::fprintf(stderr,
                     "terrain cost %s %.0f m: %llu triangles mean, %llu most, %u draws most; frame "
                     "%.2f ms median, %.2f ms 99th; opaque pass %.3f ms median, %.3f ms 99th\n",
                     size.land.name, static_cast<f64>(size.extent),
                     static_cast<unsigned long long>(triangles / kFrames),
                     static_cast<unsigned long long>(most), draws, wall[kFrames / 2],
                     wall[(kFrames * 99) / 100], opaque[kFrames / 2], opaque[(kFrames * 99) / 100]);
    }
}
