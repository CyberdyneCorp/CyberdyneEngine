// SPDX-License-Identifier: MIT
// What a spot light's shadow map does to the surfaces of an authored world, in the frame that the
// viewport, Play and a packaged game draw. `smoke.editor_spot_shadows`.
//
// THE MEASURE IS A RATIO. Every scene is drawn with the lamp casting, with the same lamp not
// casting, and with it out; what the lamp adds in the first over what it adds in the second is how
// much of it reached the pixel. No fog, no temporal accumulation: a pixel is one evaluation.
// CY_SPOT_SHADOW_SHOTS=<directory> keeps the pictures.
#include "authored_frame.h"
#include "golden.h"

#include <cy/backends/rhi/backend.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/rendering/pipeline/spot_shadows.h>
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
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace cy;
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

std::string number(f32 value) {
    return std::to_string(value) + " ";
}
std::string three(Vec3 value) {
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
};

/// A world's text, an object at a time.
class Scene {
public:
    explicit Scene(Lamp lamp) : lamp_(lamp) {}

    Scene& mesh(const char* mesh, Vec3 at, Vec3 scale, Quat turn = Quat{0.0F, 0.0F, 0.0F, 1.0F}) {
        node("Mesh", at, scale, turn);
        text_ += R"(  component 2
    field 4 "content/beauty/meshes/)" +
                 std::string(mesh) + R"(.cyprim"
)";
        return *this;
    }
    /// A box about its middle, `size` metres long each way.
    Scene& box(Vec3 middle, Vec3 size, Quat turn = Quat{0.0F, 0.0F, 0.0F, 1.0F}) {
        const Vec3 base = middle - turn * Vec3{0.0F, size.y * 0.5F, 0.0F};
        return mesh("block", base,
                    Vec3{size.x / kBlockSide, size.y / kBlockHeight, size.z / kBlockSide}, turn);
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
                 (lamp_ == Lamp::Casting ? "true" : "false") + "\n";
        return *this;
    }
    [[nodiscard]] const std::string& text() const { return text_; }

private:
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
type 3 runtime "LightSource"
  field 5 int "kind" ""
  field 6 float "intensity" ""
  field 7 float "range" ""
  field 8 float "inner_cone" ""
  field 9 float "outer_cone" ""
  field 10 bool "casts_shadow" ""
)";
};

Camera look(Vec3 eye, Vec3 at) {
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
Vec3 on_ground(const Camera& camera, f32 x, f32 y) {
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

f32 luma(u32 texel) {
    return (0.2126F * static_cast<f32>(texel & 0xFFU)) +
           (0.7152F * static_cast<f32>((texel >> 8U) & 0xFFU)) +
           (0.0722F * static_cast<f32>((texel >> 16U) & 0xFFU));
}

void count_errors(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "spot shadows: %s\n", message);
    }
}

/// A device and a frame on it.
class Studio {
public:
    Studio() : allocator_(system_allocator(MemoryDomain::Gpu)), schema_(allocator_) {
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
        CY_REQUIRE(frame_->initialize(kWidth, kHeight, CY_TEST_PROJECT, false).has_value());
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

/// How much of the lamp reaches each pixel, and 1 where it adds too little to tell.
struct Reached {
    std::vector<f32> part;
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
        if (whole > 20.0F) {
            ++result.lit;
            result.part[at] = (luma(casting[at]) - luma(out[at])) / whole;
        }
    }
    return result;
}

/// The pixel a point of the ground is at.
struct Pixel {
    u32 x = 0;
    u32 y = 0;
};
Pixel pixel_of(const Camera& camera, Vec3 at) {
    const Vec3 right = normalize(cross(camera.forward, camera.up));
    const Vec3 up = cross(right, camera.forward);
    const Vec3 eye{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                   static_cast<f32>(camera.position[2])};
    const Vec3 from = at - eye;
    const f32 scale =
        static_cast<f32>(kHeight) * 0.5F / (std::tan(kFov * 0.5F) * dot(from, camera.forward));
    return {static_cast<u32>((static_cast<f32>(kWidth) * 0.5F) + (dot(from, right) * scale)),
            static_cast<u32>((static_cast<f32>(kHeight) * 0.5F) - (dot(from, up) * scale))};
}

/// A slab over half of a lamp's circle on the ground.
Scene half_covered(Lamp lamp) {
    Scene scene(lamp);
    scene.ground().box(Vec3{-1.0F, 2.0F, 0.0F}, Vec3{2.0F, 0.1F, 4.0F}).spot(Spot{});
    return scene;
}

}  // namespace

CY_TEST_CASE("what stands in a spot's light throws its shadow on the ground, with no fog") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Camera camera = look(Vec3{0.0F, 3.0F, 7.0F}, Vec3{0.0F, 0.0F, 0.0F});
    const Reached light = reached(studio, half_covered, camera, "half-covered");
    const Pixel behind = pixel_of(camera, Vec3{-0.8F, 0.0F, 1.0F});
    const Pixel beside = pixel_of(camera, Vec3{0.8F, 0.0F, 1.0F});
    std::printf("reached: %.3f behind the slab, %.3f beside it\n",
                static_cast<double>(light.at(behind.x, behind.y)),
                static_cast<double>(light.at(beside.x, beside.y)));
    CY_CHECK_GT(light.lit, 10000U);
    CY_CHECK_NEAR(light.at(behind.x, behind.y), 0.0F, 0.01F);
    CY_CHECK_NEAR(light.at(beside.x, beside.y), 1.0F, 0.01F);
    CY_CHECK(!studio.frame().fog().active());
}

CY_TEST_CASE("a frame in which no spot casts reads no map, before one has and after") {
    const Camera camera = look(Vec3{0.0F, 3.0F, 7.0F}, Vec3{0.0F, 0.0F, 0.0F});
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Picture before = studio.draw(half_covered(Lamp::Through), camera);
    // A lamp out of the picture casts nothing into it.
    const Camera away = look(Vec3{0.0F, 3.0F, 60.0F}, Vec3{0.0F, 3.0F, 90.0F});
    CY_CHECK(studio.draw(half_covered(Lamp::Casting), away) ==
             studio.draw(half_covered(Lamp::Through), away));
    CY_CHECK_EQ(studio.frame().spot_shadow_device_ms(), 0.0);
    CY_CHECK(studio.draw(half_covered(Lamp::Casting), camera) != before);
    CY_CHECK(studio.draw(half_covered(Lamp::Through), camera) == before);
    CY_CHECK_EQ(studio.frame().unshadowed_spots().size(), 0U);
}

CY_TEST_CASE("a surface with nothing before it does not shadow itself, whatever its slope") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // Lamps from close and narrow to far and as wide as a map takes.
    struct Lit {
        f32 away;
        f32 outer;
        f32 intensity;
    };
    for (const Lit lit : {Lit{2.0F, 0.3F, 6.0e5F}, Lit{6.0F, 0.6F, 6.0e6F}, Lit{6.0F, 1.2F, 6.0e6F},
                          Lit{20.0F, 0.5F, 6.0e7F}}) {
        for (const f32 degrees : {0.0F, 20.0F, 40.0F, 60.0F, 70.0F, 80.0F, 85.0F}) {
            const f32 half = degrees * 0.5F * math::kPi / 180.0F;
            const Quat turn{std::sin(half), 0.0F, 0.0F, std::cos(half)};
            const auto board = [&](Lamp lamp) {
                Scene scene(lamp);
                Spot spot;
                spot.at = Vec3{0.0F, lit.away, 0.0F};
                spot.outer = lit.outer;
                // As bright on a steep board as on a level one.
                spot.intensity = lit.intensity / std::cos(half * 2.0F);
                scene.box(Vec3{}, Vec3{3.0F, 0.05F, 3.0F}, turn).spot(spot);
                return scene;
            };
            // From above the board's face, whichever way it is turned.
            const Vec3 face = turn * Vec3{0.0F, 1.0F, 0.0F};
            const Camera camera = look((face * 3.0F) + Vec3{0.4F, 0.3F, 0.0F}, Vec3{});
            const Reached light = reached(studio, board, camera);
            const f32 least = *std::ranges::min_element(light.part);
            const auto dark = static_cast<u32>(
                std::ranges::count_if(light.part, [](f32 part) { return part < 0.95F; }));
            std::printf("%4.0f m, cone %.1f, slope %2.0f: %u lit, %u dark, least %.3f\n",
                        static_cast<double>(lit.away), static_cast<double>(lit.outer),
                        static_cast<double>(degrees), light.lit, dark, static_cast<double>(least));
            CY_CHECK_GT(light.lit, 3000U);
            CY_CHECK_EQ(dark, 0U);
        }
    }
}

CY_TEST_CASE("a ball is shadowed on its far side only") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // `sphere.cyprim` in a lamp from its right; seen from the front, half of it is lit.
    constexpr f32 kRadius = 0.62F;
    const auto ball = [](Lamp lamp) {
        Scene scene(lamp);
        scene.mesh("sphere", Vec3{0.0F, -kRadius, 0.0F}, Vec3{1.0F, 1.0F, 1.0F})
            .spot(Spot{.at = Vec3{4.0F, 0.0F, 0.0F},
                       .towards = Vec3{-1.0F, 0.0F, 0.0F},
                       .intensity = 1.5e7F});
        return scene;
    };
    const Camera camera = look(Vec3{0.0F, 0.0F, 2.0F}, Vec3{});
    const Reached light = reached(studio, ball, camera, "ball");
    // The mesh is flat between its rings, and shaded as if it were round: past this much of the
    // way round, what is lit by the shading is turned from the lamp by the mesh.
    constexpr f32 kGrazing = 0.12F;
    u32 dark = 0;
    u32 faced = 0;
    for (u32 y = 0; y < kHeight; ++y) {
        const Pixel edge = pixel_of(camera, Vec3{kRadius * kGrazing, 0.0F, 0.0F});
        for (u32 x = edge.x; x < kWidth; ++x) {
            ++faced;
            dark += light.at(x, y) < 0.95F ? 1U : 0U;
        }
    }
    std::printf("ball: %u lit, %u of %u dark on the lit side\n", light.lit, dark, faced);
    CY_CHECK_GT(light.lit, 5000U);
    CY_CHECK_EQ(dark, 0U);
}

CY_TEST_CASE("a shadow begins where the object that throws it stands") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // On the ground, lit from the -Z side; the shadow lies towards the camera from z = 0.5. The low
    // one is what a bias of more than a few texels takes the shadow from.
    constexpr f32 kFoot = 0.5F;
    const Spot lamp{
        .at = Vec3{0.0F, 5.0F, -5.0F}, .towards = Vec3{0.0F, -1.0F, 1.0F}, .intensity = 3.0e7F};
    const f32 texel =
        2.0F * 7.4F * std::tan(0.5F) / static_cast<f32>(rendering::pipeline::kSpotShadowTile);
    // Close, so that a map texel is several pixels.
    const Camera camera = look(Vec3{0.0F, 0.8F, 1.6F}, Vec3{0.0F, 0.0F, kFoot + 0.1F});
    for (const f32 height : {1.0F, 0.12F}) {
        const auto block = [&](Lamp state) {
            Scene scene(state);
            scene.ground()
                .box(Vec3{0.0F, height * 0.5F, 0.0F}, Vec3{1.0F, height, 1.0F})
                .spot(lamp);
            return scene;
        };
        const Reached light =
            reached(studio, block, camera, height == 1.0F ? "contact" : "contact-low");
        // Every row of the ground from the foot out to half way along the shadow.
        f32 most = 0.0F;
        u32 rows = 0;
        for (u32 row = 0; row < kHeight; ++row) {
            const Vec3 at = on_ground(camera, f32{kWidth} * 0.5F, static_cast<f32>(row) + 0.5F);
            if (at.z > kFoot + 0.002F && at.z < kFoot + (height * 0.5F)) {
                most = std::max(most, light.at(kWidth / 2, row));
                ++rows;
            }
        }
        std::printf(
            "%.2f m high, %u rows from its foot out: at most %.3f of the light; a map "
            "texel is %.1f mm\n",
            static_cast<double>(height), rows, static_cast<double>(most),
            static_cast<double>(texel * 1000.0F));
        CY_CHECK_GE(rows, 10U);
        CY_CHECK_LT(most, 0.02F);
    }
}

CY_TEST_CASE("a shadow's edge is soft and stands still while the camera moves") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // The slab's edge at x = 0, straight under the lamp, falls on the ground at x = 0.
    constexpr u32 kSteps = 24;
    const u32 row = kHeight * 2 / 3;
    f32 lowest = 1.0F;
    f32 highest = -1.0F;
    f32 widest = 0.0F;
    f32 narrowest = 1.0F;
    for (u32 step = 0; step < kSteps; ++step) {
        const f32 part = static_cast<f32>(step) / static_cast<f32>(kSteps);
        const Camera camera = look(Vec3{0.3F + (0.11F * part), 2.2F + (0.07F * part), 4.0F + part},
                                   Vec3{0.05F * part, 0.0F, 0.0F});
        const Reached light = reached(studio, half_covered, camera);
        const auto crossing = [&](f32 level) {
            for (u32 x = 1; x < kWidth; ++x) {
                const f32 left = light.at(x - 1U, row);
                const f32 right = light.at(x, row);
                if (left < level && right >= level) {
                    const f32 between = (level - left) / (right - left);
                    return on_ground(camera, static_cast<f32>(x) - 0.5F + between,
                                     static_cast<f32>(row) + 0.5F)
                        .x;
                }
            }
            return 1.0e6F;
        };
        const f32 at = crossing(0.5F);
        const f32 width = crossing(0.9F) - crossing(0.1F);
        lowest = std::min(lowest, at);
        highest = std::max(highest, at);
        widest = std::max(widest, width);
        narrowest = std::min(narrowest, width);
    }
    const f32 texel =
        2.0F * 5.0F * std::tan(0.5F) / static_cast<f32>(rendering::pipeline::kSpotShadowTile);
    std::printf(
        "over %u camera places the edge is at %.2f to %.2f mm and %.1f to %.1f mm wide; "
        "a map texel is %.1f mm\n",
        kSteps, static_cast<double>(lowest * 1000.0F), static_cast<double>(highest * 1000.0F),
        static_cast<double>(narrowest * 1000.0F), static_cast<double>(widest * 1000.0F),
        static_cast<double>(texel * 1000.0F));
    CY_CHECK_LT(highest - lowest, 0.25F * texel);
    CY_CHECK_LT(std::fabs(highest), 2.0F * texel);
    CY_CHECK_GT(narrowest, 1.0F * texel);
    CY_CHECK_LT(widest, 4.0F * texel);
}

CY_TEST_CASE("eight spots have a map each, and the ninth is named") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    constexpr u32 kSpots = rendering::pipeline::kMaxSpotShadows + 1U;
    const auto place = [](u32 index) {
        const u32 row = index / 3U;
        return Vec3{(static_cast<f32>(index % 3U) - 1.0F) * 3.0F, 0.0F,
                    (static_cast<f32>(row) - 1.0F) * 3.0F};
    };
    // A slab under every second lamp. The dimmest is the one left out.
    const auto lamps = [&](Lamp lamp) {
        Scene scene(lamp);
        scene.ground();
        for (u32 index = 0; index < kSpots; ++index) {
            Spot spot;
            spot.name = "Lamp " + std::to_string(index);
            spot.at = place(index) + Vec3{0.0F, 4.0F, 0.0F};
            spot.outer = 0.3F;
            spot.intensity = index == 4U ? 1.5e6F : 2.0e6F;
            scene.spot(spot);
            if (index % 2U == 0U) {
                scene.box(place(index) + Vec3{0.0F, 0.6F, 0.0F}, Vec3{0.6F, 0.05F, 0.6F});
            }
        }
        return scene;
    };
    const Camera camera = look(Vec3{0.0F, 9.0F, 9.0F}, Vec3{});
    const Reached light = reached(studio, lamps, camera, "nine-spots");
    for (u32 index = 0; index < kSpots; ++index) {
        // In front of the slab as the camera sees it, and still behind it as the lamp does.
        const Pixel under = pixel_of(camera, place(index) + Vec3{0.0F, 0.0F, 0.0F});
        const bool shaded = index % 2U == 0U && index != 4U;
        std::printf("lamp %u: %.3f\n", index, static_cast<double>(light.at(under.x, under.y)));
        CY_CHECK_NEAR(light.at(under.x, under.y), shaded ? 0.0F : 1.0F, 0.02F);
    }
    // Once, however many frames it goes without.
    (void)studio.draw(lamps(Lamp::Casting), camera);
    const auto unshadowed = studio.frame().unshadowed_spots();
    CY_REQUIRE_EQ(unshadowed.size(), 1U);
    CY_CHECK_EQ(unshadowed[0].object, std::string("Lamp 4"));
}
