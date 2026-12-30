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
#include <cy/import/primitive.h>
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
#include <fstream>
#include <memory>
#include <sstream>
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

/// The ray through the middle of a pixel, one metre long down the camera's axis.
Vec3 ray_through(const Camera& camera, u32 x, u32 y) {
    const Vec3 right = normalize(cross(camera.forward, camera.up));
    const Vec3 up = cross(right, camera.forward);
    const f32 pixel = 2.0F * std::tan(kFov * 0.5F) / static_cast<f32>(kHeight);
    const f32 across = static_cast<f32>(x) + 0.5F - (static_cast<f32>(kWidth) * 0.5F);
    const f32 over = (static_cast<f32>(kHeight) * 0.5F) - static_cast<f32>(y) - 0.5F;
    return camera.forward + (right * (across * pixel)) + (up * (over * pixel));
}

/// `sphere.cyprim` as it is drawn: flat faces, which a smooth normal shades as if they were round.
class BallFaces {
public:
    /// Where a ray meets the ball first.
    struct Hit {
        f32 along = 1.0e9F;
        Vec3 normal;
        /// To the nearest edge of the face, metres.
        f32 inside = 0.0F;
        /// Which triangle of the mesh; -1 for none.
        i32 face = -1;
    };

    explicit BallFaces(Vec3 base) {
        std::ifstream file(CY_EDITOR_ENGINE_ROOT "/content/beauty/meshes/sphere.cyprim");
        std::ostringstream text;
        text << file.rdbuf();
        const auto spec = import::parse_primitive_source(text.str());
        CY_REQUIRE(spec.has_value());
        import::MeshData mesh;
        CY_REQUIRE(import::build_primitive_mesh(*spec, mesh).has_value());
        for (const u32 index : mesh.indices) {
            corners_.push_back(base + mesh.positions[index]);
        }
    }

    [[nodiscard]] Hit first(Vec3 eye, Vec3 ray) const {
        Hit nearest;
        for (usize at = 0; at + 2 < corners_.size(); at += 3) {
            meet(static_cast<i32>(at / 3), &corners_[at], eye, ray, nearest);
        }
        return nearest;
    }

private:
    static void meet(i32 face, const Vec3* corner, Vec3 eye, Vec3 ray, Hit& nearest) {
        const Vec3 across = cross(corner[1] - corner[0], corner[2] - corner[0]);
        const f32 towards = dot(ray, across);
        if (std::abs(towards) < 1.0e-12F) {
            return;
        }
        const f32 along = dot(corner[0] - eye, across) / towards;
        if (along <= 0.0F || along >= nearest.along) {
            return;
        }
        const Vec3 normal = normalize(across);
        const Vec3 at = eye + (ray * along);
        f32 inside = 1.0e9F;
        for (u32 side = 0; side < 3; ++side) {
            const Vec3 edge = corner[(side + 1) % 3] - corner[side];
            inside = std::min(inside, dot(cross(edge, at - corner[side]), normal) / length(edge));
        }
        if (inside >= 0.0F) {
            nearest = Hit{along, towards > 0.0F ? normal * -1.0F : normal, inside, face};
        }
    }

    std::vector<Vec3> corners_;
};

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

// A FACE IS THE MESH'S, NOT THE BALL'S. Near the terminator the smooth normal still lights faces
// that the mesh turns from the lamp by a degree or so. So a pixel is held to the lit side by the
// face drawn there, and not by how far round the ball it is; the two views after the first bring
// more such faces into the lamp's light.
//
// A METAL DEVICE FAILED THIS at 354,289 and 345,73 and 345,286, wholly dark on faces turned to the
// lamp and 0.2 to 0.4 pixels from an edge. `render.spot_shadow_bias` holds the rule that mended it.
CY_TEST_CASE("a ball is not shadowed where its faces are turned to the lamp") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // `sphere.cyprim` in a lamp from its right; seen from the front, half of it is lit.
    constexpr f32 kRadius = 0.62F;
    constexpr Vec3 kBase{0.0F, -kRadius, 0.0F};
    constexpr Vec3 kEye{0.0F, 0.0F, 2.0F};
    // Nearer an edge than this, pixels, a device may draw either face; nearer edge-on to the lamp
    // than this, the sine of the angle, a face is on neither side.
    constexpr f32 kOnEdge = 0.05F;
    constexpr f32 kEdgeOn = 0.002F;
    struct View {
        const char* name = "";
        Vec3 lamp;
        f32 intensity = 0.0F;
    };
    struct Judged {
        f32 part = 1.0F;
        f32 whole = 0.0F;
        f32 facing = 0.0F;
        /// To the nearest edge of its face, pixels.
        f32 inside = 0.0F;
        u32 x = 0;
        u32 y = 0;
    };
    const BallFaces faces(kBase);
    const Camera camera = look(kEye, Vec3{});
    const f32 pixel = 2.0F * std::tan(kFov * 0.5F) / static_cast<f32>(kHeight);
    const auto face_at = [&](u32 x, u32 y) {
        return faces.first(kEye, ray_through(camera, x, y)).face;
    };
    // The faces of the pixel's two by two, by rows: what its derivatives are taken over.
    const auto print = [&](const char* side, const std::vector<Judged>& pixels) {
        for (usize at = 0; at < std::min<usize>(pixels.size(), 4); ++at) {
            const Judged& one = pixels[at];
            const u32 left = one.x & ~1U;
            const u32 top = one.y & ~1U;
            std::printf(
                "     %s: %.3f of %.1f levels at %u,%u, facing the lamp by %.4f; face %d, "
                "%.2f px from its edge, in faces %d %d %d %d\n",
                side, static_cast<double>(one.part), static_cast<double>(one.whole), one.x, one.y,
                static_cast<double>(one.facing), face_at(one.x, one.y),
                static_cast<double>(one.inside), face_at(left, top), face_at(left + 1, top),
                face_at(left, top + 1), face_at(left + 1, top + 1));
        }
    };
    for (const View& view : {View{"ball", Vec3{4.0F, 0.0F, 0.0F}, 1.5e7F},
                             View{"lamp 3 cm nearer the eye", Vec3{4.0F, 0.0F, 0.03F}, 1.5e7F},
                             View{"lamp 8 times as bright", Vec3{4.0F, 0.0F, 0.0F}, 1.2e8F}}) {
        const auto ball = [&](Lamp lamp) {
            Scene scene(lamp);
            scene.mesh("sphere", kBase, Vec3{1.0F, 1.0F, 1.0F})
                .spot(Spot{.at = view.lamp,
                           .towards = normalize(view.lamp * -1.0F),
                           .intensity = view.intensity});
            return scene;
        };
        const Reached light = reached(studio, ball, camera);
        std::vector<Judged> faced;
        std::vector<Judged> turned;
        for (u32 at = 0; at < light.part.size(); ++at) {
            if (light.whole[at] <= kEnoughLight) {
                continue;
            }
            Judged one{.part = light.part[at],
                       .whole = light.whole[at],
                       .x = at % kWidth,
                       .y = at / kWidth};
            const Vec3 ray = ray_through(camera, one.x, one.y);
            const BallFaces::Hit hit = faces.first(kEye, ray);
            one.inside = hit.inside / (pixel * hit.along);
            if (one.inside < kOnEdge) {
                continue;
            }
            one.facing = dot(hit.normal, normalize(view.lamp - (kEye + (ray * hit.along))));
            if (std::abs(one.facing) > kEdgeOn) {
                (one.facing > 0.0F ? faced : turned).push_back(one);
            }
        }
        std::ranges::sort(faced, {}, &Judged::part);
        std::ranges::sort(turned, {}, &Judged::part);
        const auto dark =
            std::ranges::count_if(faced, [](const Judged& one) { return one.part < 0.95F; });
        std::printf(
            "%s: %u lit, %zu on faces turned to the lamp, %d of them dark; %zu on faces "
            "turned from it\n",
            view.name, light.lit, faced.size(), static_cast<int>(dark), turned.size());
        print("darkest", faced);
        print("turned from it", turned);
        // Nearly all of what is lit is judged.
        CY_CHECK_GT(faced.size(), static_cast<usize>(light.lit) * 9 / 10);
        CY_CHECK_GT(light.lit, 5000U);
        CY_CHECK_EQ(dark, 0);
    }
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
