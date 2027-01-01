// SPDX-License-Identifier: MIT
// What the sun's shadow maps do to an authored world, in the frame that the viewport, Play and a
// packaged game draw. `smoke.editor_sun_shadows`.
//
// THE MEASURE IS A RATIO, as in `test_editor_spot_shadows.cpp`: what the sun adds to a pixel when
// it casts over what it adds when it does not. No fog, no temporal accumulation. Every scene is
// drawn small and drawn with one block half a kilometre away, which is all that makes a world
// large. CY_SUN_SHADOW_SHOTS=<directory> keeps the pictures.
#include "authored_frame.h"
#include "golden.h"
#include "skinned_box.h"

#include <cy/backends/rhi/backend.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/import/model.h>
#include <cy/rendering/pipeline/sun_shadows.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/resolve.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/test/test.h>
#include <cy_features.h>
#include <cy_reflect_generated_scene.h>

#if defined(CY_RENDERER_METAL)
#    include <cy/backends/rhi-metal/backend.h>
#elif defined(CY_RENDERER_VULKAN)
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace cy;
namespace ser = cy::scene::serialization;
using cy::sample::editor_window::AuthoredFrame;
using cy::sample::editor_window::SkinnedPreview;
using cy::sample::first_light::Camera;
using cy::sample::shadow_studio::SkinnedBox;
using Picture = std::vector<u32>;

constexpr u32 kWidth = 640;
constexpr u32 kHeight = 360;
constexpr f32 kFov = 0.9F;
/// `block.cyprim`: its sides and height, standing on its origin.
constexpr f32 kBlockSide = 1.7F;
constexpr f32 kBlockHeight = 0.95F;
/// The way the sunlight goes: across the picture, two metres for one down.
const Vec3 kSun = normalize(Vec3{2.0F, -1.0F, 0.0F});

std::string number(f32 value) {
    return std::to_string(value) + " ";
}
std::string three(Vec3 value) {
    return number(value.x) + number(value.y) + number(value.z);
}

enum class Sun : u8 { Casting, Through, Out };

/// A world's text, an object at a time: a sun and what stands under it.
class Scene {
public:
    explicit Scene(Sun sun, f32 lux = 60000.0F) {
        const Vec3 up{0.0F, 1.0F, 0.0F};
        node("Sun", Vec3{}, Vec3{1.0F, 1.0F, 1.0F}, Quat::look_rotation(kSun, up));
        text_ += "  component 3\n    field 5 0\n    field 6 " +
                 number(sun == Sun::Out ? 0.0F : lux) + "\n    field 10 " +
                 (sun == Sun::Casting ? "true" : "false") + "\n";
    }

    /// A box about its middle, `size` metres long each way.
    Scene& box(Vec3 middle, Vec3 size, Quat turn = Quat{0.0F, 0.0F, 0.0F, 1.0F},
               const char* material = nullptr) {
        const Vec3 base = middle - turn * Vec3{0.0F, size.y * 0.5F, 0.0F};
        node("Box", base, Vec3{size.x / kBlockSide, size.y / kBlockHeight, size.z / kBlockSide},
             turn);
        text_ += "  component 2\n    field 4 \"content/beauty/meshes/block.cyprim\"\n";
        if (material != nullptr) {
            text_ += std::string("  component 4\n    field 11 \"") + material + "\"\n";
        }
        return *this;
    }
    /// A ball of `MaterialProject::kBallTriangles` about its middle, `size` metres across each way.
    Scene& ball(Vec3 middle, Vec3 size, Quat turn = Quat{0.0F, 0.0F, 0.0F, 1.0F}) {
        constexpr f32 kAcross = 1.24F;
        node("Ball", middle - turn * Vec3{0.0F, size.y * 0.5F, 0.0F}, size * (1.0F / kAcross),
             turn);
        text_ += "  component 2\n    field 4 \"ball.cyprim\"\n";
        return *this;
    }
    /// Its top at zero. A large world is the same ground a kilometre long.
    Scene& ground(f32 side) { return box(Vec3{0.0F, -0.5F, 0.0F}, Vec3{side, 1.0F, side}); }
    [[nodiscard]] const std::string& text() const { return text_; }

private:
    void node(const char* name, Vec3 at, Vec3 scale, Quat turn) {
        text_ += "node " + std::to_string(nodes_++) + R"( - "test" ")" + name +
                 "\"\n  component 1\n    field 1 " + number(turn.x) + number(turn.y) +
                 number(turn.z) + number(turn.w) + "\n    field 2 " + three(at) + "\n    field 3 " +
                 three(scale) + "\n";
    }

    u32 nodes_ = 0;
    std::string text_ = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
type 3 runtime "LightSource"
  field 5 int "kind" ""
  field 6 float "intensity" ""
  field 7 float "range" ""
  field 8 float "inner_cone" ""
  field 9 float "outer_cone" ""
  field 10 bool "casts_shadow" ""
type 4 authoring "ImportedMaterialSlots"
  field 11 text "slot_0" ""
)";
};

Vec3 eye_of(const Camera& camera) {
    return Vec3{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                static_cast<f32>(camera.position[2])};
}

Camera look(Vec3 eye, Vec3 at, f32 fov = kFov) {
    Camera camera;
    camera.position[0] = static_cast<f64>(eye.x);
    camera.position[1] = static_cast<f64>(eye.y);
    camera.position[2] = static_cast<f64>(eye.z);
    camera.forward = normalize(at - eye);
    camera.up = Vec3{0.0F, 1.0F, 0.0F};
    camera.fov_y_radians = fov;
    camera.near_plane = 0.1F;
    return camera;
}

f32 luma(u32 texel) {
    return (0.2126F * static_cast<f32>(texel & 0xFFU)) +
           (0.7152F * static_cast<f32>((texel >> 8U) & 0xFFU)) +
           (0.0722F * static_cast<f32>((texel >> 16U) & 0xFFU));
}

void count_errors(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "sun shadows: %s\n", message);
    }
}

/// A project with the block and two materials that the frame draws with shaders of their own: an
/// imported one with two sides (`rendering/model_surface`) and a graph, compiled as it is asked
/// for.
class MaterialProject {
public:
    static constexpr const char* kTwoSided = "2f1c6a0e5b7d4c3a9e8f001122334455";
    static constexpr const char* kGraph = "paint.cygraph";
    /// Of `ball.cyprim`, 1.24 metres across: as fine as a character of a game.
    static constexpr u32 kBallTriangles = 2U * 96U * 47U;

    MaterialProject()
        : root_(std::filesystem::temp_directory_path() /
                ("cy-sun-shadows-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
        const auto block = std::filesystem::path("content/beauty/meshes/block.cyprim");
        std::filesystem::create_directories(root_ / ".cy/cooked");
        std::filesystem::create_directories((root_ / block).parent_path());
        std::filesystem::copy_file(std::filesystem::path(CY_TEST_PROJECT) / block, root_ / block);
        std::filesystem::copy_file(std::filesystem::path(CY_TEST_PROJECT) /
                                       "samples/17-authored-world/playable/materials/paint.cygraph",
                                   root_ / kGraph);
        std::ofstream(root_ / "ball.cyprim") << "cyprim 1\nshape sphere\nname Ball\norigin base\n"
                                                "radius 0.62\nsegments 96\nrings 48\n";
        import::StandardMaterial material;
        material.metallic = 0.0F;
        material.double_sided = true;
        Array<u8> payload(system_allocator(MemoryDomain::Assets));
        Array<u8> cooked(system_allocator(MemoryDomain::Assets));
        CY_REQUIRE(import::write_cooked_material(material, payload).has_value());
        CY_REQUIRE(
            assets::write_cooked_asset(assets::AssetKind::Material, {}, payload.span(), cooked)
                .has_value());
        std::ofstream file(root_ / ".cy/cooked" / (std::string(kTwoSided) + ".cyasset"),
                           std::ios::binary);
        file.write(reinterpret_cast<const char*>(cooked.data()),
                   static_cast<std::streamsize>(cooked.size()));
        CY_REQUIRE(file.good());
    }
    ~MaterialProject() {
        std::error_code ignored;
        std::filesystem::remove_all(root_, ignored);
    }
    MaterialProject(const MaterialProject&) = delete;
    MaterialProject& operator=(const MaterialProject&) = delete;

    [[nodiscard]] std::string path() const { return root_.string(); }

private:
    std::filesystem::path root_;
};

/// A device and a frame on it.
class Studio {
public:
    explicit Studio(const std::string& project = CY_TEST_PROJECT)
        : allocator_(system_allocator(MemoryDomain::Gpu)), schema_(allocator_) {
        CY_REQUIRE(reflect::register_scene_types(types_).has_value());
        CY_REQUIRE(ser::build_authoring_schema(types_, schema_).has_value());
#if defined(CY_RENDERER_METAL)
        (void)rhi::metal::register_metal_backend();
        constexpr auto backend = rhi::metal::kMetalBackendName;
#else
        (void)rhi::vulkan::register_vulkan_backend();
        constexpr auto backend = "vulkan";
#endif
        rhi::DeviceDescription description;
        description.application_name = "sun shadows on surfaces";
        description.enable_validation = true;
        description.enable_synchronisation_validation = true;
        rhi::BackendSelection selection;
        auto made = rhi::create_device(allocator_, backend, description, selection);
        if (!made) {
            std::puts("no requested graphics device on this machine");
            return;
        }
        device_ = *made;
        device_->set_validation_callback(&count_errors, &errors_);
        frame_ = std::make_unique<AuthoredFrame>(allocator_, *device_);
        CY_REQUIRE(frame_->initialize(kWidth, kHeight, project.c_str(), false).has_value());
    }
    ~Studio() {
        CY_CHECK_EQ(errors_, 0U);
        frame_.reset();
        if (device_ != nullptr) {
            rhi::destroy_device(allocator_, device_);
        }
    }
    Studio(const Studio&) = delete;
    Studio& operator=(const Studio&) = delete;

    [[nodiscard]] bool usable() const noexcept { return frame_ != nullptr; }
    [[nodiscard]] const AuthoredFrame& frame() const noexcept { return *frame_; }
    /// Every caster in every map, or only where somebody sees its shadow.
    void cast_everything(bool all) { frame_->cast_everything(all); }
    /// A skinned mesh in every picture from now on, or none.
    void pose(const SkinnedPreview* mesh) {
        CY_REQUIRE(frame_->set_skinned_preview(mesh).has_value());
    }

    [[nodiscard]] Picture draw(const Scene& scene, const Camera& camera,
                               const char* name = nullptr) {
        ser::World world(allocator_);
        CY_REQUIRE(ser::read_world(scene.text(), "sun.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema_).has_value());
        const Status drawn = frame_->render(world, camera, false, nullptr, 0.0F);
        if (!drawn) {
            std::fprintf(stderr, "sun shadows: %s\n", drawn.error().message);
        }
        CY_REQUIRE(drawn.has_value());
        const auto pixels = frame_->pixels();
        CY_REQUIRE_EQ(pixels.size(), static_cast<usize>(kWidth) * kHeight);
        Picture picture(pixels.begin(), pixels.end());
        keep(picture, name);
        return picture;
    }

private:
    void keep(const Picture& picture, const char* name) const {
        const char* const directory = std::getenv("CY_SUN_SHADOW_SHOTS");
        if (directory == nullptr || name == nullptr) {
            return;
        }
        cy::render_test::Image image(allocator_);
        image.width = kWidth;
        image.height = kHeight;
        CY_REQUIRE(image.texels.append({picture.data(), picture.size()}).has_value());
        const std::string file = std::string(directory) + "/" + name + ".png";
        CY_CHECK(cy::render_test::write_png(file.c_str(), image).has_value());
    }

    Allocator& allocator_;
    reflect::TypeRegistry types_;
    ser::AuthoringSchema schema_;
    rhi::Device* device_ = nullptr;
    std::unique_ptr<AuthoredFrame> frame_;
    u32 errors_ = 0;
};

/// How much of the sun reaches each pixel, and 1 where it adds too little to tell.
struct Reached {
    std::vector<f32> part;
    u32 lit = 0;

    /// Between pixels; `x` and `y` count from the corner of the picture.
    [[nodiscard]] f32 at(f32 x, f32 y) const {
        const f32 left = std::floor(x - 0.5F);
        const f32 top = std::floor(y - 0.5F);
        const auto one = [&](f32 column, f32 row) {
            const auto c = static_cast<usize>(math::clamp(column, 0.0F, f32{kWidth} - 1.0F));
            const auto r = static_cast<usize>(math::clamp(row, 0.0F, f32{kHeight} - 1.0F));
            return part[(r * kWidth) + c];
        };
        const f32 u = x - 0.5F - left;
        const f32 v = y - 0.5F - top;
        return math::lerp(math::lerp(one(left, top), one(left + 1.0F, top), u),
                          math::lerp(one(left, top + 1.0F), one(left + 1.0F, top + 1.0F), u), v);
    }
};

/// `build(sun)` is the scene with the sun in that state.
template <typename Build>
Reached reached(Studio& studio, const Build& build, const Camera& camera,
                const char* name = nullptr) {
    // The one that casts last, so that the frame is left with its fit.
    const Picture through = studio.draw(build(Sun::Through), camera);
    const Picture out = studio.draw(build(Sun::Out), camera);
    const Picture casting = studio.draw(build(Sun::Casting), camera, name);
    Reached result;
    result.part.resize(casting.size(), 1.0F);
    for (usize at = 0; at < casting.size(); ++at) {
        const f32 whole = luma(through[at]) - luma(out[at]);
        if (whole > 20.0F) {
            ++result.lit;
            result.part[at] = (luma(casting[at]) - luma(out[at])) / whole;
        }
    }
    return result;
}

/// Where on the picture a place is, pixels from its corner.
struct Spot {
    f32 x = 0.0F;
    f32 y = 0.0F;
};
Spot seen_at(const Camera& camera, Vec3 place) {
    const Vec3 right = normalize(cross(camera.forward, camera.up));
    const Vec3 up = cross(right, camera.forward);
    const Vec3 from = place - eye_of(camera);
    const f32 scale =
        f32{kHeight} * 0.5F / (std::tan(camera.fov_y_radians * 0.5F) * dot(from, camera.forward));
    return {(f32{kWidth} * 0.5F) + (dot(from, right) * scale),
            (f32{kHeight} * 0.5F) - (dot(from, up) * scale)};
}

f32 light_at(const Reached& light, const Camera& camera, Vec3 place) {
    const Spot spot = seen_at(camera, place);
    CY_REQUIRE((spot.x > 1.0F && spot.y > 1.0F && spot.x < f32{kWidth} - 1.0F &&
                spot.y < f32{kHeight} - 1.0F));
    return light.at(spot.x, spot.y);
}

/// Where along `x`, going from shade to light, half of the sun reaches the ground, or `part` of it.
f32 edge_near(const Reached& light, const Camera& camera, f32 from, f32 to, f32 z,
              f32 part = 0.5F) {
    constexpr u32 kSteps = 400;
    f32 before = 0.0F;
    for (u32 step = 0; step <= kSteps; ++step) {
        const f32 x = from + ((to - from) * static_cast<f32>(step) / kSteps);
        const f32 now = light_at(light, camera, Vec3{x, 0.0F, z});
        if (now >= part && step > 0U) {
            return x - ((to - from) / kSteps * (now - part) / math::max(now - before, 1e-3F));
        }
        before = now;
    }
    return to;
}

constexpr f32 kSmall = 24.0F;
constexpr f32 kLarge = 1000.0F;

/// A slat 12 cm wide, a metre up, along the camera's axis: 24 cm of shadow two metres to its right.
Scene slat(Sun sun, f32 side) {
    Scene scene(sun);
    scene.ground(side).box(Vec3{-2.0F, 1.0F, 0.0F}, Vec3{0.02F, 0.12F, 6.0F});
    return scene;
}

}  // namespace

CY_TEST_CASE("a small thing near the camera has as sharp a shadow in a large world") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Camera camera = look(Vec3{0.0F, 2.2F, 3.0F}, Vec3{0.0F, 0.0F, 0.0F});
    const Reached small =
        reached(studio, [](Sun sun) { return slat(sun, kSmall); }, camera, "slat-small-world");
    const Reached large =
        reached(studio, [](Sun sun) { return slat(sun, kLarge); }, camera, "slat-large-world");
    const rendering::SunShadowFit& fit = studio.frame().sun_shadows();
    CY_REQUIRE((fit.cascade_count > 0U));
    std::printf(
        "large world: %u cascades, texels of %.1f mm by the camera and %.0f mm for the "
        "world; %.1f MiB, %.3f ms\n",
        fit.cascade_count, static_cast<double>(fit.cascades[0].texel_world_size * 1000.0F),
        static_cast<double>(fit.texel_world_size * 1000.0F),
        static_cast<double>(studio.frame().sun_shadow_bytes()) / (1024.0 * 1024.0),
        studio.frame().sun_shadow_device_ms());
    for (const f32 z : {-1.0F, 0.0F, 1.0F}) {
        // The middle of the shadow is dark, and a hand's breadth beside it nothing is.
        CY_CHECK_LT(light_at(large, camera, Vec3{0.0F, 0.0F, z}), 0.05F);
        CY_CHECK_GT(light_at(large, camera, Vec3{0.25F, 0.0F, z}), 0.95F);
        CY_CHECK_GT(light_at(large, camera, Vec3{-0.25F, 0.0F, z}), 0.95F);
        CY_CHECK_NEAR(edge_near(large, camera, 0.0F, 0.3F, z),
                      edge_near(small, camera, 0.0F, 0.3F, z), 0.02F);
    }
}

CY_TEST_CASE("whatever shaders draw a mesh, it throws and takes the same shadow") {
    const MaterialProject project;
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    if (!studio.frame().skinned_preview_supported()) {
        std::puts("this device's frame draws neither");
        return;
    }
    const Camera camera = look(Vec3{0.0F, 2.2F, 3.0F}, Vec3{0.0F, 0.0F, 0.0F});
    const Vec3 slat_at{-2.0F, 1.0F, 0.0F};
    const Vec3 slat_size{0.02F, 0.12F, 6.0F};
    const Vec3 plate_at{0.0F, -0.1F, 0.0F};
    const Vec3 plate_size{3.0F, 0.2F, 3.0F};
    // Ground half a metre down, a plate over it and a slat over that. Skinned ones are not in the
    // world.
    enum class Drawn : u8 { Plain, Skinned, Imported, Compiled };
    constexpr const char* kMaterials[] = {nullptr, nullptr, MaterialProject::kTwoSided,
                                          MaterialProject::kGraph};
    struct Case {
        const char* name;
        Drawn plate;
        Drawn slat;
    };
    const auto light_on = [&](const Case& one) {
        const auto stage = [&](Sun sun) {
            Scene scene(sun);
            scene.box(Vec3{0.0F, -1.0F, 0.0F}, Vec3{kLarge, 1.0F, kLarge});
            const auto stand = [&](Drawn drawn, Vec3 at, Vec3 size) {
                if (drawn != Drawn::Skinned) {
                    scene.box(at, size, Quat{0.0F, 0.0F, 0.0F, 1.0F},
                              kMaterials[static_cast<usize>(drawn)]);
                }
            };
            stand(one.plate, plate_at, plate_size);
            stand(one.slat, slat_at, slat_size);
            return scene;
        };
        const bool plate = one.plate == Drawn::Skinned;
        const SkinnedBox skinned(plate ? plate_at : slat_at, plate ? plate_size : slat_size);
        const SkinnedPreview preview = skinned.preview(plate ? 1U : 2U);
        const bool posed = plate || one.slat == Drawn::Skinned;
        studio.pose(posed ? &preview : nullptr);
        const Reached light = reached(studio, stage, camera, one.name);
        CY_CHECK_EQ(studio.frame().skinned_draws() > 0U, posed);
        CY_CHECK(studio.frame().material_problems().empty());
        return light;
    };
    const Reached plain = light_on({"plain", Drawn::Plain, Drawn::Plain});
    const Case cases[] = {
        {"skinned-plate", Drawn::Skinned, Drawn::Plain},
        {"skinned-slat", Drawn::Plain, Drawn::Skinned},
        {"imported-plate", Drawn::Imported, Drawn::Plain},
        {"imported-slat", Drawn::Plain, Drawn::Imported},
#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG
        {"compiled-plate", Drawn::Compiled, Drawn::Plain},
        {"compiled-slat", Drawn::Plain, Drawn::Compiled},
#endif
    };
    for (const Case& one : cases) {
        const Reached light = light_on(one);
        for (const f32 z : {-1.0F, 0.0F, 1.0F}) {
            CY_CHECK_LT(light_at(light, camera, Vec3{0.0F, 0.0F, z}), 0.05F);
            CY_CHECK_GT(light_at(light, camera, Vec3{0.25F, 0.0F, z}), 0.95F);
            CY_CHECK_GT(light_at(light, camera, Vec3{-0.25F, 0.0F, z}), 0.95F);
            CY_CHECK_NEAR(edge_near(light, camera, 0.0F, 0.3F, z),
                          edge_near(plain, camera, 0.0F, 0.3F, z), 0.004F);
        }
    }
}

CY_TEST_CASE("a shadow's edge stands still while the camera moves and turns") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    f32 least = 1.0e9F;
    f32 most = -1.0e9F;
    for (u32 step = 0; step < 24; ++step) {
        const f32 t = static_cast<f32>(step);
        // A step is 11 mm to the side and 7 mm on, and a third of a degree.
        const Vec3 eye{0.011F * t, 2.2F, 3.0F - (0.007F * t)};
        const f32 turned = 0.006F * t;
        const Camera camera = look(eye, eye + Vec3{std::sin(turned), -0.72F, -std::cos(turned)});
        const Reached light = reached(studio, [](Sun sun) { return slat(sun, kLarge); }, camera);
        const f32 edge = edge_near(light, camera, 0.0F, 0.3F, 0.0F);
        least = std::min(least, edge);
        most = std::max(most, edge);
    }
    std::printf("the edge is between %.1f and %.1f mm\n", static_cast<double>(least * 1000.0F),
                static_cast<double>(most * 1000.0F));
    CY_CHECK_LT(most, 0.3F);
    // A pixel is 6 mm there. A lattice that moved with the eye would carry the edge half a texel
    // either way.
    CY_CHECK_LT(most - least, 0.002F);
}

CY_TEST_CASE("a shadow's edge stands still while the camera goes nearer") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    f32 least = 1.0e9F;
    f32 most = -1.0e9F;
    for (u32 step = 0; step < 24; ++step) {
        // Three centimetres a step, from 3.7 metres to 3.
        const f32 left = 1.0F - (0.008F * static_cast<f32>(step));
        const Camera camera = look(Vec3{0.0F, 2.2F, 3.0F} * left, Vec3{});
        const Reached light = reached(studio, [](Sun sun) { return slat(sun, kLarge); }, camera);
        const f32 edge = edge_near(light, camera, 0.0F, 0.3F, 0.0F);
        least = std::min(least, edge);
        most = std::max(most, edge);
    }
    std::printf("going nearer, the edge is between %.1f and %.1f mm\n",
                static_cast<double>(least * 1000.0F), static_cast<double>(most * 1000.0F));
    CY_CHECK_LT(most, 0.3F);
    CY_CHECK_LT(most - least, 0.002F);
}

CY_TEST_CASE("a zoom by the lens moves a shadow's edge only where the maps change size") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    f32 texel = 0.0F;
    f32 before = 0.0F;
    u32 sizes = 0;
    for (u32 step = 0; step < 24; ++step) {
        // A hundredth a step.
        const Camera camera =
            look(Vec3{0.0F, 2.2F, 3.0F}, Vec3{}, kFov * std::pow(0.99F, static_cast<f32>(step)));
        const Reached light = reached(studio, [](Sun sun) { return slat(sun, kLarge); }, camera);
        const f32 edge = edge_near(light, camera, 0.0F, 0.3F, 0.0F);
        const f32 now = studio.frame().sun_shadows().cascades[0].texel_world_size;
        const bool resized = now != texel;
        sizes += resized ? 1U : 0U;
        if (step > 0U) {
            // Another lattice puts the edge elsewhere on it, by the texels of both.
            CY_CHECK_LT(std::fabs(edge - before), resized ? now + texel : 0.002F);
        }
        if (resized) {
            std::printf("texels of %.2f mm: the edge at %.1f mm\n",
                        static_cast<double>(now * 1000.0F), static_cast<double>(edge * 1000.0F));
        }
        texel = now;
        before = edge;
    }
    // By a fifth in all, and an eighth of a doubling at a time.
    CY_CHECK_GE(sizes, 2U);
    CY_CHECK_LE(sizes, 4U);
}

CY_TEST_CASE("something close to the camera comes into the picture and changes no distant shadow") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // From forty metres up, a wall on the ground eighty metres away; and a balloon five metres from
    // the eye, beside the picture and then in it.
    const auto scene = [](Sun sun) {
        Scene built(sun);
        built.ground(kLarge)
            .box(Vec3{-4.0F, 1.0F, -70.0F}, Vec3{0.5F, 2.0F, 60.0F})
            .box(Vec3{1.8F, 37.5F, -4.3F}, Vec3{0.3F, 0.3F, 0.3F});
        return built;
    };
    const Vec3 eye{0.0F, 40.0F, 0.0F};
    struct Seen {
        f32 edge = 0.0F;
        f32 softness = 0.0F;
        f32 texel = 0.0F;
    };
    const auto turned = [&](f32 aside) {
        const Camera camera = look(eye, Vec3{aside, 0.0F, -70.0F}, 0.5F);
        const Reached light =
            reached(studio, scene, camera, aside > 0.0F ? "balloon-in" : "balloon-out");
        const rendering::SunShadowFit& fit = studio.frame().sun_shadows();
        const auto lookup =
            rendering::select_sun_cascade({}, fit, length(eye - Vec3{0, 0, -70.0F}));
        Seen seen;
        seen.texel = lookup.index < fit.cascade_count ? fit.cascades[lookup.index].texel_world_size
                                                      : fit.texel_world_size;
        seen.edge = edge_near(light, camera, -2.0F, 2.0F, -70.0F);
        seen.softness = edge_near(light, camera, -2.0F, 2.0F, -70.0F, 0.8F) -
                        edge_near(light, camera, -2.0F, 2.0F, -70.0F, 0.2F);
        return seen;
    };
    const Seen without = turned(-14.0F);
    const Seen with = turned(14.0F);
    std::printf(
        "eighty metres off: texels of %.0f and %.0f mm, the edge at %.0f and %.0f mm\n",
        static_cast<double>(without.texel * 1000.0F), static_cast<double>(with.texel * 1000.0F),
        static_cast<double>(without.edge * 1000.0F), static_cast<double>(with.edge * 1000.0F));
    CY_CHECK_EQ(with.texel, without.texel);
    CY_CHECK_NEAR(with.edge, without.edge, 0.05F);
    CY_CHECK_NEAR(with.softness, without.softness, 0.1F);
}

CY_TEST_CASE("a shadow runs from the camera's feet to the distance without a break") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // A wall of a kilometre along the camera's axis, whose shadow is a band across all the maps.
    const auto wall = [](Sun sun) {
        Scene scene(sun);
        scene.ground(kLarge).box(Vec3{-6.0F, 4.0F, -200.0F}, Vec3{0.5F, 4.0F, 500.0F});
        return scene;
    };
    const Camera camera = look(Vec3{0.0F, 3.0F, 6.0F}, Vec3{0.0F, 0.0F, -12.0F});
    const Reached light = reached(studio, wall, camera, "wall");
    CY_CHECK_EQ(studio.frame().sun_shadows().cascade_count, rendering::kMaxSunCascades);
    f32 darkest_light = 1.0F;
    f32 brightest_shade = 0.0F;
    f32 z = -1.0F;
    // A hundred and seventy steps of three hundredths: from a metre away to a hundred and fifty.
    for (u32 step = 0; step < 170; ++step, z *= 1.03F) {
        // The band is from -2 to 6 metres, and its edges as wide as two or three texels.
        for (const f32 x : {1.0F, 2.0F, 3.0F}) {
            brightest_shade = std::max(brightest_shade, light_at(light, camera, Vec3{x, 0.0F, z}));
        }
        if (z < -16.0F) {
            darkest_light = std::min(darkest_light, light_at(light, camera, Vec3{10.0F, 0.0F, z}));
        }
    }
    std::printf("in the band %.3f at most; beside it %.3f at least\n",
                static_cast<double>(brightest_shade), static_cast<double>(darkest_light));
    CY_CHECK_LT(brightest_shade, 0.02F);
    CY_CHECK_GT(darkest_light, 0.98F);
}

CY_TEST_CASE("where one map gives way to the next, an edge softens gradually") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // The edge of a high slab's shadow, along the camera's axis on the ground, seen through a long
    // lens.
    const auto slab = [](Sun sun) {
        Scene scene(sun);
        scene.ground(kLarge).box(Vec3{-6.0F, 2.0F, -10.0F}, Vec3{0.02F, 2.0F, 40.0F});
        return scene;
    };
    const Vec3 eye{2.0F, 2.0F, 0.0F};
    // From the first map into the second one, which is half as fine.
    const auto softness = [&](f32 distance) {
        const f32 z = -std::sqrt((distance * distance) - 8.0F);
        const Camera camera = look(eye, Vec3{0.0F, 0.0F, z}, 0.12F);
        const Reached light = reached(studio, slab, camera);
        CY_REQUIRE((studio.frame().sun_shadows().cascade_count >= 2U));
        CY_CHECK_EQ(studio.frame().sun_shadows().cascades[0].reach, 8.0F);
        return edge_near(light, camera, -0.15F, 0.15F, z, 0.8F) -
               edge_near(light, camera, -0.15F, 0.15F, z, 0.2F);
    };
    const f32 before = softness(6.0F);
    const f32 half_way = softness(7.4F);
    const f32 after = softness(9.0F);
    std::printf("the edge is %.1f mm wide, then %.1f, then %.1f\n",
                static_cast<double>(before * 1000.0F), static_cast<double>(half_way * 1000.0F),
                static_cast<double>(after * 1000.0F));
    CY_CHECK_GT(half_way, before * 1.15F);
    CY_CHECK_LT(half_way, after * 0.9F);
}

CY_TEST_CASE("what stands behind the camera still throws its shadow into the picture") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const auto tower = [](Sun sun) {
        Scene scene(sun);
        scene.ground(kLarge).box(Vec3{-40.0F, 10.0F, -4.0F}, Vec3{1.0F, 20.0F, 3.0F});
        return scene;
    };
    // Looking away from the sun and the tower, which is forty metres back.
    const Camera camera = look(Vec3{-8.0F, 2.0F, -4.0F}, Vec3{0.0F, 0.0F, -4.0F});
    const Reached light = reached(studio, tower, camera, "tower-behind");
    CY_CHECK_LT(light_at(light, camera, Vec3{-1.0F, 0.0F, -4.0F}), 0.02F);
    CY_CHECK_GT(light_at(light, camera, Vec3{-1.0F, 0.0F, -1.5F}), 0.98F);
    CY_CHECK_GT(light_at(light, camera, Vec3{1.5F, 0.0F, -4.0F}), 0.98F);
}

CY_TEST_CASE("the sun does not shade a surface by itself, whatever its slope and its map") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    for (const f32 away : {4.0F, 12.0F, 40.0F}) {
        for (const f32 degrees : {-60.0F, -30.0F, 0.0F, 20.0F}) {
            // The maps hold the faces turned from the sun, so a board has to have some thickness.
            // Turned about the camera's axis: towards the sun, level, and almost along its light.
            const f32 half = degrees * 0.5F * math::kPi / 180.0F;
            const Quat turn{0.0F, 0.0F, -std::sin(half), std::cos(half)};
            const Vec3 face = turn * Vec3{0.0F, 1.0F, 0.0F};
            const auto board = [&](Sun sun) {
                // As bright on a board along the light as on one across it.
                Scene scene(sun, 60000.0F / dot(face, kSun * -1.0F));
                scene.box(Vec3{}, Vec3{away, away * 0.05F, away}, turn)
                    .box(Vec3{0.0F, -40.0F, -480.0F}, Vec3{4.0F, 4.0F, 4.0F})
                    .box(Vec3{0.0F, -40.0F, 480.0F}, Vec3{4.0F, 4.0F, 4.0F});
                return scene;
            };
            const Camera camera = look((face * away) + Vec3{0.0F, 0.0F, away * 0.2F}, Vec3{});
            const Reached light = reached(studio, board, camera);
            const auto dark = static_cast<u32>(
                std::ranges::count_if(light.part, [](f32 part) { return part < 0.95F; }));
            std::printf("%3.0f m, slope %3.0f: %u lit, %u dark, %u cascades\n",
                        static_cast<double>(away), static_cast<double>(degrees), light.lit, dark,
                        studio.frame().sun_shadows().cascade_count);
            CY_CHECK_GT(light.lit, 3000U);
            CY_CHECK_EQ(dark, 0U);
        }
    }
}

CY_TEST_CASE(
    "a caster is drawn only into the maps its shadow is read from, and the picture is the same") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const auto posts = [](f32 side) {
        Scene built(Sun::Casting);
        built.ground(kLarge);
        for (i32 row = 0; row < 12; ++row) {
            for (i32 column = -5; column <= 5; ++column) {
                built.box(Vec3{static_cast<f32>(column) * 2.3F, side,
                               4.0F - (static_cast<f32>(row * row) * 0.9F)},
                          Vec3{side, side * 2.0F, side});
            }
        }
        return built;
    };
    const auto drawn_with = [&](const Scene& scene, const Camera& camera, bool all, u32& draws) {
        studio.cast_everything(all);
        Picture picture = studio.draw(scene, camera, all ? "cast-all" : "cast-seen");
        const auto& report = studio.frame().recorded();
        draws = report.sun_shadow_draws + report.sun_cascade_draws;
        return picture;
    };
    // Along the rows, down on them from high up, and from between them.
    for (const Vec3 eye :
         {Vec3{0.0F, 2.0F, 9.0F}, Vec3{0.0F, 35.0F, 20.0F}, Vec3{1.1F, 1.2F, -14.0F}}) {
        const Camera camera = look(eye, Vec3{0.0F, 0.0F, -30.0F});
        u32 all = 0;
        u32 seen = 0;
        const Picture whole = drawn_with(posts(0.8F), camera, true, all);
        const Picture picture = drawn_with(posts(0.8F), camera, false, seen);
        std::printf("%u caster draws where all maps take %u\n", seen, all);
        CY_CHECK(picture == whole);
        CY_CHECK_LT(seen, all * 4U / 5U);
    }
    // Pebbles that are smaller than a pixel from up here throw nothing, and nobody misses it.
    const Camera high = look(Vec3{0.0F, 60.0F, 25.0F}, Vec3{0.0F, 0.0F, -15.0F});
    u32 all = 0;
    u32 seen = 0;
    const Picture whole = drawn_with(posts(0.03F), high, true, all);
    const Picture picture = drawn_with(posts(0.03F), high, false, seen);
    f32 most = 0.0F;
    for (usize at = 0; at < whole.size(); ++at) {
        most = std::max(most, std::fabs(luma(whole[at]) - luma(picture[at])));
    }
    std::printf("pebbles: %u draws for %u, %.1f levels at most\n", seen, all,
                static_cast<double>(most));
    CY_CHECK_LT(seen, all / 10U);
    CY_CHECK_LT(most, 12.0F);
}

CY_TEST_CASE("a mesh of many triangles throws the same shadow with a few of them far away") {
    const MaterialProject project;
    Studio studio(project.path());
    if (!studio.usable()) {
        return;
    }
    // Balls and shields, which are as thin as anything is, in rows from the camera to 150 metres.
    const auto rows = [](Sun sun) {
        Scene built(sun);
        built.ground(kLarge);
        const f32 half = 0.35F;
        const Quat leaning{0.0F, 0.0F, std::sin(half), std::cos(half)};
        for (i32 row = 0; row < 13; ++row) {
            const f32 far = 4.0F - (static_cast<f32>(row * row));
            for (i32 column = -4; column <= 4; ++column) {
                const f32 across = static_cast<f32>(column) * 3.1F;
                built.ball(Vec3{across, 1.0F, far}, Vec3{0.8F, 1.8F, 0.6F});
                built.ball(Vec3{across + 1.4F, 0.8F, far}, Vec3{0.9F, 0.05F, 0.9F}, leaning);
            }
        }
        return built;
    };
    // Among the first rows, whose maps are fine and take most triangles, and from high up.
    struct View {
        Vec3 eye;
        u64 most_percent = 0;
    };
    for (const View& from :
         {View{Vec3{0.0F, 3.0F, 9.0F}, 80U}, View{Vec3{0.0F, 30.0F, 20.0F}, 60U}}) {
        const Camera camera = look(from.eye, Vec3{0.0F, 0.0F, -30.0F});
        studio.cast_everything(true);
        const Picture whole = studio.draw(rows(Sun::Casting), camera, "coarse-none");
        studio.cast_everything(false);
        const Picture picture = studio.draw(rows(Sun::Casting), camera, "coarse");
        const auto& report = studio.frame().recorded();
        const u64 few = report.shadow_triangles;
        // What the same draws are with every triangle; a draw of the ground has twelve.
        const u64 fine = u64{report.sun_shadow_draws + report.sun_cascade_draws} *
                         MaterialProject::kBallTriangles;
        u32 changed = 0;
        f32 most = 0.0F;
        f64 sum = 0.0;
        for (usize at = 0; at < whole.size(); ++at) {
            const f32 off = std::fabs(luma(whole[at]) - luma(picture[at]));
            most = std::max(most, off);
            changed += off > 4.0F ? 1U : 0U;
            sum += static_cast<f64>(off);
        }
        const f64 mean = sum / static_cast<f64>(whole.size());
        std::printf(
            "%llu shadow triangles for %llu, %u pixels changed, %.4f levels on average, %.1f at "
            "most\n",
            static_cast<unsigned long long>(few), static_cast<unsigned long long>(fine), changed,
            mean, static_cast<double>(most));
        CY_CHECK_LT(few * 100U, fine * from.most_percent);
        CY_CHECK_LT(changed, 22U);
        // The worst pixel lies on an edge and is the device's own: 4.4 on an RTX 5060, 7.3 on an
        // Apple one. The mean is 0.0013 on both, and 0.0020 with lists half as far off again.
        CY_CHECK_LT(most, 12.0F);
        CY_CHECK_LT(mean, 0.0018);
    }
}

CY_TEST_CASE("a small world has one map and no memory for more, until a large one is drawn") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Camera camera = look(Vec3{0.0F, 2.2F, 3.0F}, Vec3{0.0F, 0.0F, 0.0F});
    const auto small = [](Sun sun) { return slat(sun, 4.0F); };
    const Picture first = studio.draw(small(Sun::Casting), camera);
    CY_CHECK_EQ(studio.frame().sun_shadows().cascade_count, 0U);
    CY_CHECK_EQ(studio.frame().sun_shadow_bytes(), u64{2048} * 2048U * 4U);
    CY_CHECK(studio.draw(slat(Sun::Casting, kLarge), camera) != first);
    CY_CHECK_GT(studio.frame().sun_shadow_bytes(), u64{2048} * 2048U * 4U);
    // The world's map is elsewhere in its texture now, and the picture is the same.
    CY_CHECK(studio.draw(small(Sun::Casting), camera) == first);
}
