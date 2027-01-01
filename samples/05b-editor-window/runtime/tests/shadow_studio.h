// SPDX-License-Identifier: MIT
#pragma once
// A device, a frame of the authored world on it, and small worlds with a light in them: what the
// tests of the lights' shadow maps draw. CY_SPOT_SHADOW_SHOTS=<directory> keeps the pictures.
#include "authored_frame.h"
#include "golden.h"

#include <cy/backends/rhi/backend.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/resolve.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/terrain/region.h>
#include <cy/test/test.h>
#include <cy_features.h>
#include <cy_reflect_generated_scene.h>

#if defined(CY_RENDERER_METAL)
#    include <cy/backends/rhi-metal/backend.h>
#elif defined(CY_RENDERER_VULKAN)
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace cy::sample::shadow_studio {

/// Painted plants, posed characters and the materials of imported models are drawn in authored
/// worlds on Vulkan alone, so nothing of them throws a shadow elsewhere.
#if defined(CY_RENDERER_METAL)
inline constexpr bool kDrawsModels = false;
#else
inline constexpr bool kDrawsModels = true;
#endif

namespace ser = cy::scene::serialization;
using cy::sample::editor_window::AuthoredFrame;
using cy::sample::first_light::Camera;
using Picture = std::vector<u32>;

constexpr u32 kWidth = 640;
constexpr u32 kHeight = 360;
constexpr f32 kFov = 0.9F;
/// `block.cyprim`: its sides and height, standing on its origin.
constexpr f32 kBlockSide = 1.7F;
constexpr f32 kBlockHeight = 0.95F;

inline std::string number(f32 value) {
    return std::to_string(value) + " ";
}
inline std::string three(Vec3 value) {
    return number(value.x) + number(value.y) + number(value.z);
}

enum class Lamp : u8 { Casting, Through, Out };

struct Spot {
    std::string name = "Spot";
    Vec3 at{0.0F, 5.0F, 0.0F};
    Vec3 towards{0.0F, -1.0F, 0.0F};
    f32 outer = 0.5F;
    f32 intensity = 3.0e6F;
    f32 range = 40.0F;
    /// Metres across.
    f32 size = 0.0F;
};

struct Sun {
    Vec3 towards{0.4F, -1.0F, -0.3F};
    /// Degrees across the sky.
    f32 size = 0.0F;
    f32 intensity = 1.0e5F;
};

/// A point light that casts while it has a size.
struct Lantern {
    std::string name = "Lantern";
    Vec3 at{0.0F, 2.0F, 0.0F};
    f32 size = 0.1F;
    f32 intensity = 6.0e6F;
    f32 range = 20.0F;
};

/// A world's text, an object at a time.
class Scene {
public:
    explicit Scene(Lamp lamp) : lamp_(lamp) {}

    Scene& mesh(const char* mesh, Vec3 at, Vec3 scale, Quat turn = Quat{0.0F, 0.0F, 0.0F, 1.0F}) {
        node("Mesh", at, scale, turn);
        return shown_by("content/beauty/meshes/" + std::string(mesh) + ".cyprim");
    }
    /// A mesh that the project cooked.
    Scene& cooked(const char* mesh, Vec3 at) {
        node("Mesh", at, Vec3{1.0F, 1.0F, 1.0F}, Quat{0.0F, 0.0F, 0.0F, 1.0F});
        return shown_by(mesh);
    }
    /// Where `Studio::ground` is drawn.
    Scene& terrain() {
        node("Terrain", Vec3{}, Vec3{1.0F, 1.0F, 1.0F}, Quat{0.0F, 0.0F, 0.0F, 1.0F});
        text_ += "  component 5\n    field 15 \"\"\n";
        return *this;
    }
    /// A box about its middle, `size` metres long each way.
    Scene& box(Vec3 middle, Vec3 size, Quat turn = Quat{0.0F, 0.0F, 0.0F, 1.0F}) {
        const Vec3 base = middle - turn * Vec3{0.0F, size.y * 0.5F, 0.0F};
        return mesh("block", base,
                    Vec3{size.x / kBlockSide, size.y / kBlockHeight, size.z / kBlockSide}, turn);
    }
    /// The mesh said last, in a material of the project's.
    Scene& made_of(const std::string& material) {
        text_ += "    field 12 \"" + material + "\"\n";
        return *this;
    }
    Scene& fog(f32 visibility) {
        node("Fog", Vec3{}, Vec3{1.0F, 1.0F, 1.0F}, Quat{0.0F, 0.0F, 0.0F, 1.0F});
        text_ += "  component 4\n    field 13 true\n    field 14 " + number(visibility) + "\n";
        return *this;
    }
    Scene& exposure(const char* mode, f32 ev100) {
        node("Exposure", Vec3{}, Vec3{1.0F, 1.0F, 1.0F}, Quat{0.0F, 0.0F, 0.0F, 1.0F});
        text_ += std::string("  component 6\n    field 16 \"") + mode + "\"\n    field 17 " +
                 number(ev100) + "\n";
        return *this;
    }
    Scene& bloom(f32 intensity) {
        node("Bloom", Vec3{}, Vec3{1.0F, 1.0F, 1.0F}, Quat{0.0F, 0.0F, 0.0F, 1.0F});
        text_ += "  component 7\n    field 18 true\n    field 19 " + number(intensity) + "\n";
        return *this;
    }
    /// Its top at zero.
    Scene& ground() { return box(Vec3{0.0F, -0.5F, 0.0F}, Vec3{60.0F, 1.0F, 60.0F}); }
    Scene& spot(const Spot& spot) {
        const Vec3 up =
            std::fabs(spot.towards.y) > 0.99F ? Vec3{0.0F, 0.0F, 1.0F} : Vec3{0.0F, 1.0F, 0.0F};
        node(spot.name.c_str(), spot.at, Vec3{1.0F, 1.0F, 1.0F},
             Quat::look_rotation(normalize(spot.towards), up));
        text_ += "  component 3\n    field 5 2\n    field 6 " +
                 number(lamp_ == Lamp::Out ? 0.0F : spot.intensity) + "\n    field 7 " +
                 number(spot.range) + "\n    field 8 " + number(spot.outer * 0.95F) +
                 "\n    field 9 " + number(spot.outer) + "\n    field 10 " +
                 (lamp_ == Lamp::Casting ? "true" : "false") + "\n" + sized(spot.size);
        return *this;
    }
    Scene& sun(const Sun& sun) {
        node("Sun", Vec3{0.0F, 5.0F, 0.0F}, Vec3{1.0F, 1.0F, 1.0F},
             Quat::look_rotation(normalize(sun.towards), Vec3{0.0F, 0.0F, 1.0F}));
        text_ += "  component 3\n    field 5 0\n    field 6 " +
                 number(lamp_ == Lamp::Out ? 0.0F : sun.intensity) + "\n    field 10 " +
                 (lamp_ == Lamp::Casting ? "true" : "false") + "\n" + sized(sun.size);
        return *this;
    }
    Scene& lantern(const Lantern& lantern) {
        node(lantern.name.c_str(), lantern.at, Vec3{1.0F, 1.0F, 1.0F},
             Quat{0.0F, 0.0F, 0.0F, 1.0F});
        text_ += "  component 3\n    field 5 1\n    field 6 " +
                 number(lamp_ == Lamp::Out ? 0.0F : lantern.intensity) + "\n    field 7 " +
                 number(lantern.range) + "\n    field 10 " +
                 (lamp_ == Lamp::Casting ? "true" : "false") + "\n" + sized(lantern.size);
        return *this;
    }
    [[nodiscard]] const std::string& text() const { return text_; }

private:
    Scene& shown_by(const std::string& mesh) {
        text_ += "  component 2\n    field 4 \"" + mesh + "\"\n";
        return *this;
    }
    [[nodiscard]] static std::string sized(f32 size) {
        return size > 0.0F ? "    field 11 " + number(size) + "\n" : std::string();
    }
    void node(const char* name, Vec3 at, Vec3 scale, Quat turn) {
        text_ += "node " + std::to_string(nodes_++) + R"( - "test" ")" + name +
                 "\"\n  component 1\n    field 1 " + number(turn.x) + number(turn.y) +
                 number(turn.z) + number(turn.w) + "\n    field 2 " + three(at) + "\n    field 3 " +
                 three(scale) + "\n";
    }

    Lamp lamp_;
    u32 nodes_ = 0;
    std::string text_ = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
  field 12 text "material" ""
type 3 runtime "LightSource"
  field 5 int "kind" ""
  field 6 float "intensity" ""
  field 7 float "range" ""
  field 8 float "inner_cone" ""
  field 9 float "outer_cone" ""
  field 10 bool "casts_shadow" ""
  field 11 float "source_width" ""
type 4 runtime "VolumetricFog"
  field 13 bool "enabled" ""
  field 14 float "visibility_metres" ""
type 5 runtime "TerrainAuthoring"
  field 15 text "source" ""
type 6 runtime "Exposure"
  field 16 text "mode" ""
  field 17 float "ev100" ""
type 7 runtime "Bloom"
  field 18 bool "enabled" ""
  field 19 float "intensity" ""
)";
};

inline Camera look(Vec3 eye, Vec3 at) {
    Camera camera;
    camera.position[0] = static_cast<f64>(eye.x);
    camera.position[1] = static_cast<f64>(eye.y);
    camera.position[2] = static_cast<f64>(eye.z);
    camera.forward = normalize(at - eye);
    camera.up =
        std::fabs(camera.forward.y) > 0.99F ? Vec3{0.0F, 0.0F, -1.0F} : Vec3{0.0F, 1.0F, 0.0F};
    camera.fov_y_radians = kFov;
    camera.near_plane = 0.1F;
    return camera;
}

/// Where the ray through a pixel meets the ground.
inline Vec3 on_ground(const Camera& camera, f32 x, f32 y) {
    const Vec3 right = normalize(cross(camera.forward, camera.up));
    const Vec3 up = cross(right, camera.forward);
    const f32 tall = std::tan(kFov * 0.5F);
    const f32 across =
        ((2.0F * x / static_cast<f32>(kWidth)) - 1.0F) * tall * (f32{kWidth} / f32{kHeight});
    const f32 along = (1.0F - (2.0F * y / static_cast<f32>(kHeight))) * tall;
    const Vec3 ray = camera.forward + (right * across) + (up * along);
    const Vec3 eye{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                   static_cast<f32>(camera.position[2])};
    return eye + (ray * (-eye.y / ray.y));
}

inline f32 luma(u32 texel) {
    return (0.2126F * static_cast<f32>(texel & 0xFFU)) +
           (0.7152F * static_cast<f32>((texel >> 8U) & 0xFFU)) +
           (0.0722F * static_cast<f32>((texel >> 16U) & 0xFFU));
}

inline void count_errors(rhi::ValidationSeverity severity, const char* message,
                         void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "spot shadows: %s\n", message);
    }
}

/// A device and a frame on it.
class Studio {
public:
    /// `project` is where the meshes and the materials are.
    explicit Studio(const std::string& project = CY_TEST_PROJECT, bool temporal = false)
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
        description.application_name = "spot shadows on surfaces";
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
        CY_REQUIRE(frame_->initialize(kWidth, kHeight, project.c_str(), temporal).has_value());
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

    [[nodiscard]] Status add_overlay(cy::sample::editor_window::FrameOverlay& overlay) {
        return frame_->add_overlay(overlay);
    }
    /// Take up what a project's files hold now, as the editor does twice a second.
    void take_up_imports() { CY_REQUIRE(frame_->take_up_imports().has_value()); }
    void ground(const terrain::RegionSnapshot& snapshot, f32 metres) {
        CY_REQUIRE(frame_->set_terrain(&snapshot, metres, snapshot.revision).has_value());
    }
    void plant(const foliage::PaintedFoliage& painted, Span<const std::string> keys) {
        CY_REQUIRE(frame_->set_foliage(&painted, keys).has_value());
    }
    void pose(const cy::sample::editor_window::SkinnedPreview* character) {
        CY_REQUIRE(frame_->set_skinned_preview(character).has_value());
    }
    /// How the frame knows a node of a scene.
    [[nodiscard]] static u64 identity(const Scene& scene, usize node) {
        ser::World world(system_allocator(MemoryDomain::Renderer));
        CY_REQUIRE(ser::read_world(scene.text(), "spots.cyworld", world).has_value());
        return world.nodes()[node].identity;
    }

    [[nodiscard]] Picture draw(const Scene& scene, const Camera& camera,
                               const char* name = nullptr) {
        ser::World world(allocator_);
        CY_REQUIRE(ser::read_world(scene.text(), "spots.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema_).has_value());
        CY_REQUIRE(frame_->render(world, camera, false, nullptr, 0.0F).has_value());
        const auto pixels = frame_->pixels();
        CY_REQUIRE_EQ(pixels.size(), static_cast<usize>(kWidth) * kHeight);
        Picture picture(pixels.begin(), pixels.end());
        keep(picture, name);
        return picture;
    }

private:
    void keep(const Picture& picture, const char* name) const {
        const char* const directory = std::getenv("CY_SPOT_SHADOW_SHOTS");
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

/// What a lamp must add to a pixel for its share to be told, levels of 255.
constexpr f32 kEnoughLight = 20.0F;

/// How much of the lamp reaches each pixel, and 1 where it adds too little to tell.
struct Reached {
    std::vector<f32> part;
    /// What the lamp adds with nothing in its way, levels of 255.
    std::vector<f32> whole;
    /// The pixels the lamp lights when nothing is in its way.
    u32 lit = 0;

    [[nodiscard]] f32 at(u32 x, u32 y) const { return part[(static_cast<usize>(y) * kWidth) + x]; }
};

/// `build(lamp)` is the scene with the lamp in that state.
template <typename Build>
Reached reached(Studio& studio, const Build& build, const Camera& camera,
                const char* name = nullptr) {
    const Picture casting = studio.draw(build(Lamp::Casting), camera, name);
    const Picture through = studio.draw(build(Lamp::Through), camera);
    const Picture out = studio.draw(build(Lamp::Out), camera);
    Reached result;
    result.part.resize(casting.size(), 1.0F);
    for (usize at = 0; at < casting.size(); ++at) {
        const f32 whole = luma(through[at]) - luma(out[at]);
        result.whole.push_back(whole);
        if (whole > kEnoughLight) {
            ++result.lit;
            result.part[at] = (luma(casting[at]) - luma(out[at])) / whole;
        }
    }
    return result;
}

/// Where in the picture a point is, pixels from its upper left corner.
inline Vec2 place_of(const Camera& camera, Vec3 at) {
    const Vec3 right = normalize(cross(camera.forward, camera.up));
    const Vec3 up = cross(right, camera.forward);
    const Vec3 eye{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                   static_cast<f32>(camera.position[2])};
    const Vec3 from = at - eye;
    const f32 scale =
        static_cast<f32>(kHeight) * 0.5F / (std::tan(kFov * 0.5F) * dot(from, camera.forward));
    return Vec2{(static_cast<f32>(kWidth) * 0.5F) + (dot(from, right) * scale),
                (static_cast<f32>(kHeight) * 0.5F) - (dot(from, up) * scale)};
}

/// The pixel a point of the ground is at.
struct Pixel {
    u32 x = 0;
    u32 y = 0;
};
inline Pixel pixel_of(const Camera& camera, Vec3 at) {
    const Vec2 place = place_of(camera, at);
    return {static_cast<u32>(place.x), static_cast<u32>(place.y)};
}

/// The ray through the middle of a pixel, one metre long down the camera's axis.
inline Vec3 ray_through(const Camera& camera, u32 x, u32 y) {
    const Vec3 right = normalize(cross(camera.forward, camera.up));
    const Vec3 up = cross(right, camera.forward);
    const f32 pixel = 2.0F * std::tan(kFov * 0.5F) / static_cast<f32>(kHeight);
    const f32 across = static_cast<f32>(x) + 0.5F - (static_cast<f32>(kWidth) * 0.5F);
    const f32 over = (static_cast<f32>(kHeight) * 0.5F) - static_cast<f32>(y) - 0.5F;
    return camera.forward + (right * (across * pixel)) + (up * (over * pixel));
}

}  // namespace cy::sample::shadow_studio
