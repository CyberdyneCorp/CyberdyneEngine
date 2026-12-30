// SPDX-License-Identifier: MIT
// The bloom of an authored world, in the frame that the viewport, Play and a packaged game draw.
// `smoke.editor_bloom`. The settings alone are unit.editor_bloom_settings', and what the chain does
// to an image is render.bloom's.
//
// CY_BLOOM_SHOTS=<directory> keeps the pictures. CY_BLOOM_COST=1 prints what it costs at 1920x1080.
#include "authored_frame.h"
#include "golden.h"
#include "selection_overlay.h"

#include <cy/backends/rhi/backend.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/gameplay/play/session.h>
#include <cy/import/model.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/resolve.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/servers/physics/reference/server.h>
#include <cy/test/test.h>
#include <cy_features.h>
#include <cy_reflect_generated_scene.h>

#if defined(CY_RENDERER_METAL)
#    include <cy/backends/rhi-metal/backend.h>
#elif defined(CY_RENDERER_VULKAN)
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif

#if defined(CY_UI)
#    include <cy/ui/layout.h>
#    include <cy/ui/paint.h>
#    include <cy/ui/render/ui_renderer.h>
#    include <cy/ui/store.h>
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace cy;
namespace ser = cy::scene::serialization;
using cy::sample::editor_window::AuthoredFrame;
using cy::sample::editor_window::SelectionOverlay;
using cy::sample::first_light::Camera;
using Picture = std::vector<u32>;

/// The exposure value of the frame's own -16 stops.
constexpr f32 kDaylight = 15.7369656F;
/// A street at night, whose white is 2^4 * 1.2 nits.
constexpr f32 kNight = 4.0F;
constexpr f32 kNightWhite = 19.2F;

Allocator& allocator() {
    return system_allocator(MemoryDomain::Gpu);
}

/// A directory with paints that shine, by how many nits.
class Project {
public:
    Project() {
        root_ = std::filesystem::temp_directory_path() /
                ("cy-bloom-" + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::create_directories(root_ / ".cy" / "cooked");
        for (const char* const mesh : {"block", "sphere"}) {
            const std::string file = std::string(mesh) + ".cyprim";
            std::filesystem::copy_file(
                std::filesystem::path(CY_TEST_PROJECT) / "content/beauty/meshes" / file,
                root_ / file, std::filesystem::copy_options::overwrite_existing);
        }
        paint("lamp", 40.0F * kNightWhite);
        paint("lamp-by-day", 40.0F * kNightWhite * std::exp2(4.0F));
        paint("beacon", 1500.0F * kNightWhite);
        paint("dim", 0.3F * kNightWhite);
        paint("furnace", 4.0e6F);
        paint("grey", 0.0F);
    }
    ~Project() {
        std::error_code ignored;
        std::filesystem::remove_all(root_, ignored);
    }
    Project(const Project&) = delete;
    Project& operator=(const Project&) = delete;

    [[nodiscard]] std::string path() const { return root_.string(); }

private:
    void paint(const char* name, f32 nits) const {
        import::StandardMaterial material;
        for (f32& lane : material.emissive) {
            lane = nits;
        }
        material.base_colour[0] = material.base_colour[1] = material.base_colour[2] = 0.4F;
        material.metallic = 0.0F;
        material.roughness = 1.0F;
        Array<u8> payload(allocator());
        Array<u8> cooked(allocator());
        CY_REQUIRE(import::write_cooked_material(material, payload).has_value());
        CY_REQUIRE(assets::write_cooked_asset(assets::AssetKind::Material, assets::VariantKey{},
                                              payload.span(), cooked)
                       .has_value());
        const std::string file = (root_ / ".cy" / "cooked" / name).string() + ".cyasset";
        CY_REQUIRE(
            assets::fs::write_atomic(file.c_str(), cooked.data(), cooked.size()).has_value());
    }

    std::filesystem::path root_;
};

constexpr const char* kTypes = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
  field 5 text "material" ""
type 3 runtime "LightSource"
  field 6 int "kind" ""
  field 7 float "intensity" ""
type 4 runtime "Exposure"
  field 8 text "mode" ""
  field 9 float "ev100" ""
  field 10 float "sky_stops" ""
type 5 runtime "Bloom"
  field 11 bool "enabled" ""
  field 12 float "intensity" ""
  field 13 float "threshold_stops" ""
  field 14 float "scatter" ""
)";

std::string number(f32 value) {
    char text[32];
    (void)std::snprintf(text, sizeof(text), "%.9g ", static_cast<double>(value));
    return text;
}

struct Glow {
    f32 intensity = 0.2F;
    f32 threshold_stops = 0.0F;
    f32 scatter = 0.7F;
    bool enabled = true;
};

/// A world's text, an object at a time.
class Scene {
public:
    Scene& mesh(const char* mesh, const char* material, Vec3 at, Vec3 scale) {
        placed(at, scale, Quat{0.0F, 0.0F, 0.0F, 1.0F});
        text_ += std::string("  component 2\n    field 4 \"") + mesh + ".cyprim\"\n    field 5 \"" +
                 material + "\"\n";
        return *this;
    }
    Scene& sun(f32 illuminance) {
        placed(Vec3{0.0F, 20.0F, 0.0F}, Vec3{1.0F, 1.0F, 1.0F},
               Quat::look_rotation(normalize(Vec3{-0.5F, -0.6F, -0.4F}), Vec3{0.0F, 0.0F, 1.0F}));
        text_ += "  component 3\n    field 6 0\n    field 7 " + number(illuminance) + "\n";
        return *this;
    }
    Scene& exposure(const char* mode, f32 ev100, f32 sky_stops) {
        node();
        text_ += std::string("  component 4\n    field 8 \"") + mode + "\"\n    field 9 " +
                 number(ev100) + "\n    field 10 " + number(sky_stops) + "\n";
        return *this;
    }
    Scene& bloom(const Glow& glow = {}) {
        node();
        text_ += std::string("  component 5\n    field 11 ") + (glow.enabled ? "true" : "false") +
                 "\n    field 12 " + number(glow.intensity) + "\n    field 13 " +
                 number(glow.threshold_stops) + "\n    field 14 " + number(glow.scatter) + "\n";
        return *this;
    }
    [[nodiscard]] std::string text() const { return kTypes + text_; }

private:
    void node() { text_ += "node " + std::to_string(nodes_++) + " - \"test\" \"Object\"\n"; }
    void placed(Vec3 at, Vec3 scale, Quat turn) {
        node();
        text_ += "  component 1\n    field 1 " + number(turn.x) + number(turn.y) + number(turn.z) +
                 number(turn.w) + "\n    field 2 " + number(at.x) + number(at.y) + number(at.z) +
                 "\n    field 3 " + number(scale.x) + number(scale.y) + number(scale.z) + "\n";
    }

    u32 nodes_ = 0;
    std::string text_;
};

/// A floor and a block, unlit but for a weak sun `stops` brighter than the night's.
Scene ground(f32 stops = 0.0F) {
    Scene scene;
    scene.mesh("block", "grey", Vec3{0.0F, -1.0F, 0.0F}, Vec3{30.0F, 1.0F, 30.0F})
        .mesh("block", "grey", Vec3{2.2F, 0.0F, -1.0F}, Vec3{1.0F, 1.0F, 1.0F})
        .sun(4.0F * std::exp2(stops));
    return scene;
}
/// The same with a lamp in the middle of the picture.
Scene lamp(const char* material = "lamp", f32 size = 0.3F, f32 stops = 0.0F) {
    return ground(stops).mesh("sphere", material, Vec3{0.0F, 1.5F, 0.0F}, Vec3{size, size, size});
}
Scene night(Scene scene) {
    return scene.exposure("manual", kNight, -14.0F);
}

struct Extent {
    u32 width = 640;
    u32 height = 360;
};

Camera camera_at(Vec3 eye, Vec3 forward) {
    Camera camera;
    camera.position[0] = static_cast<f64>(eye.x);
    camera.position[1] = static_cast<f64>(eye.y);
    camera.position[2] = static_cast<f64>(eye.z);
    camera.forward = normalize(forward);
    camera.up = Vec3{0.0F, 1.0F, 0.0F};
    camera.fov_y_radians = 0.9F;
    camera.near_plane = 0.1F;
    return camera;
}
const Camera kAhead = camera_at(Vec3{0.0F, 1.5F, 9.0F}, Vec3{0.0F, 0.0F, -1.0F});

/// The brightness of a texel, in levels of 255.
f64 level(u32 texel) {
    return (0.2126 * (texel & 0xFFU)) + (0.7152 * ((texel >> 8U) & 0xFFU)) +
           (0.0722 * ((texel >> 16U) & 0xFFU));
}
f64 mean(const Picture& picture) {
    f64 total = 0.0;
    for (const u32 texel : picture) {
        total += level(texel);
    }
    return total / static_cast<f64>(picture.size());
}
/// The mean level of the texels `from` to `to` of them away from a point of a picture.
f64 ring(const Picture& picture, const Extent& extent, Vec2 centre, f32 from, f32 to) {
    f64 total = 0.0;
    u32 count = 0;
    for (u32 y = 0; y < extent.height; ++y) {
        for (u32 x = 0; x < extent.width; ++x) {
            const f32 away = std::hypot(static_cast<f32>(x) + 0.5F - centre.x,
                                        static_cast<f32>(y) + 0.5F - centre.y);
            if (away >= from && away < to) {
                total += level(picture[(static_cast<usize>(y) * extent.width) + x]);
                ++count;
            }
        }
    }
    return count == 0 ? 0.0 : total / count;
}
constexpr Vec2 kMiddle{320.0F, 180.0F};

u32 worst_difference(const Picture& a, const Picture& b) {
    CY_REQUIRE_EQ(a.size(), b.size());
    u32 worst = 0;
    for (usize at = 0; at < a.size(); ++at) {
        for (const u32 shift : {0U, 8U, 16U}) {
            const u32 one = (a[at] >> shift) & 0xFFU;
            const u32 two = (b[at] >> shift) & 0xFFU;
            worst = std::max(worst, one > two ? one - two : two - one);
        }
    }
    return worst;
}

void count_errors(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "bloom: %s\n", message);
    }
}

struct Shot {
    f32 seconds = 0.0F;
    const char* name = nullptr;
    Camera camera = kAhead;
};

/// A device and a frame on it.
class Studio {
public:
    explicit Studio(Extent extent = {}, bool temporal = false, bool validated = true)
        : extent_(extent), schema_(allocator()) {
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
        description.application_name = "the bloom of an authored world";
        description.enable_validation = validated;
        description.enable_synchronisation_validation = validated;
        rhi::BackendSelection selection;
        auto made = rhi::create_device(allocator(), backend, description, selection);
        if (!made) {
            std::puts("no requested graphics device on this machine");
            return;
        }
        device_ = *made;
        device_->set_validation_callback(&count_errors, &errors_);
        frame_ = std::make_unique<AuthoredFrame>(allocator(), *device_);
        CY_REQUIRE(
            frame_->initialize(extent.width, extent.height, project_.path().c_str(), temporal)
                .has_value());
    }
    ~Studio() {
        CY_CHECK_EQ(errors_, 0U);
        frame_.reset();
        if (device_ != nullptr) {
            rhi::destroy_device(allocator(), device_);
        }
    }
    Studio(const Studio&) = delete;
    Studio& operator=(const Studio&) = delete;

    [[nodiscard]] bool usable() const noexcept { return frame_ != nullptr; }
    [[nodiscard]] AuthoredFrame& frame() noexcept { return *frame_; }
    [[nodiscard]] const ser::AuthoringSchema& schema() const noexcept { return schema_; }

    void read(const Scene& scene, ser::World& world) const {
        CY_REQUIRE(ser::read_world(scene.text(), "bloom.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema_).has_value());
    }

    [[nodiscard]] Picture draw(const Scene& scene, const Shot& shot = {}) {
        ser::World world(allocator());
        read(scene, world);
        return draw(world, shot);
    }
    [[nodiscard]] Picture draw(const ser::World& world, const Shot& shot = {}) {
        CY_REQUIRE(frame_->render(world, shot.camera, false, nullptr, shot.seconds).has_value());
        CY_CHECK(frame_->material_problems().empty());
        const auto pixels = frame_->pixels();
        CY_REQUIRE_EQ(pixels.size(), static_cast<usize>(extent_.width) * extent_.height);
        Picture picture(pixels.begin(), pixels.end());
        keep(picture, shot.name);
        return picture;
    }
    /// The picture once an automatic exposure has metered it, seen by a camera of its own.
    [[nodiscard]] Picture settled(const Scene& scene, const Shot& shot = {}) {
        frame_->look_through(++camera_);
        (void)draw(scene, shot);
        (void)draw(scene, shot);
        return draw(scene, shot);
    }

    /// How the frame knows a node of a scene.
    [[nodiscard]] static u64 identity(const Scene& scene, usize node) {
        ser::World world(allocator());
        CY_REQUIRE(ser::read_world(scene.text(), "bloom.cyworld", world).has_value());
        return world.nodes()[node].identity;
    }

private:
    void keep(const Picture& picture, const char* name) const {
        const char* const directory = std::getenv("CY_BLOOM_SHOTS");
        if (directory == nullptr || name == nullptr) {
            return;
        }
        cy::render_test::Image image(allocator());
        image.width = extent_.width;
        image.height = extent_.height;
        CY_REQUIRE(image.texels.append({picture.data(), picture.size()}).has_value());
        const std::string file = std::string(directory) + "/" + name + ".png";
        CY_CHECK(cy::render_test::write_png(file.c_str(), image).has_value());
    }

    Project project_;
    Extent extent_;
    reflect::TypeRegistry types_;
    ser::AuthoringSchema schema_;
    rhi::Device* device_ = nullptr;
    std::unique_ptr<AuthoredFrame> frame_;
    u32 errors_ = 0;
    u64 camera_ = 100;
};

}  // namespace

CY_TEST_CASE("a bloom that is off, or of no intensity, is the frame without one, byte for byte") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Picture without = studio.draw(night(lamp()));
    CY_CHECK(!studio.frame().bloom().active());
    CY_CHECK(studio.draw(night(lamp()).bloom({.enabled = false})) == without);
    CY_CHECK(studio.draw(night(lamp()).bloom({.intensity = 0.0F})) == without);
    CY_CHECK(!studio.frame().bloom().active());
    CY_CHECK(studio.draw(night(lamp()).bloom()) != without);
    CY_CHECK(studio.frame().bloom().active());
    // Nor does one leave anything behind.
    CY_CHECK(studio.draw(night(lamp())) == without);
}

CY_TEST_CASE("a lamp far brighter than the picture glows, and nothing else changes") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Extent extent;
    const Picture without = studio.draw(night(lamp()), {.name = "lamp-off"});
    const Picture with = studio.draw(night(lamp()).bloom(), {.name = "lamp-on"});
    const auto gained = [&](f32 from, f32 to) {
        return ring(with, extent, kMiddle, from, to) - ring(without, extent, kMiddle, from, to);
    };
    const f64 near = gained(20.0F, 30.0F);
    const f64 far = gained(60.0F, 80.0F);
    std::printf("glow: %.1f levels near the lamp, %.1f farther away\n", near, far);
    CY_CHECK_GT(near, 20.0);
    CY_CHECK_GT(near, far * 2.0);
    CY_CHECK_GT(far, 0.0);
    // A lamp no brighter than the picture shows, and the ground, give nothing.
    CY_CHECK(studio.draw(night(lamp("dim")).bloom()) == studio.draw(night(lamp("dim"))));
}

CY_TEST_CASE("the three numbers do what they say") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const auto level_at = [&studio](const Glow& glow, f32 from, f32 to) {
        return ring(studio.draw(night(lamp()).bloom(glow)), Extent{}, kMiddle, from, to);
    };
    CY_CHECK_GT(level_at({.intensity = 0.4F}, 20.0F, 30.0F),
                level_at({.intensity = 0.1F}, 20.0F, 30.0F) + 10.0);
    CY_CHECK_GT(level_at({.scatter = 0.9F}, 60.0F, 80.0F),
                level_at({.scatter = 0.4F}, 60.0F, 80.0F) + 10.0);
    // The lamp is 5.3 stops above white.
    CY_CHECK(studio.draw(night(lamp()).bloom({.threshold_stops = 7.0F})) ==
             studio.draw(night(lamp())));
    CY_CHECK_LT(level_at({.threshold_stops = 5.0F}, 20.0F, 30.0F),
                level_at({.threshold_stops = 0.0F}, 20.0F, 30.0F) - 5.0);
}

CY_TEST_CASE("the glow is the same at any exposure that shows the same picture") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Picture night_time = studio.draw(night(lamp()).bloom());
    const Picture brighter = studio.draw(
        lamp("lamp-by-day", 0.3F, 4.0F).exposure("manual", kNight + 4.0F, -10.0F).bloom());
    CY_CHECK_LE(worst_difference(night_time, brighter), 1U);
}

CY_TEST_CASE("automatic exposure meters the scene without its glow, and the glow follows it") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const auto metered = [&studio](const Scene& scene, const char* name) {
        const Picture picture = studio.settled(scene, {.name = name});
        return std::make_pair(studio.frame().exposure().stops_in_force(), picture);
    };
    const auto dark = [](const char* paint, f32 stops) {
        return lamp(paint, 0.3F, stops).exposure("automatic", kDaylight, stops - 14.0F);
    };
    const auto [stops, without] = metered(dark("lamp", 0.0F), "automatic-off");
    const auto [bloomed, with] =
        metered(dark("lamp", 0.0F).bloom({.intensity = 1.0F}), "automatic-on");
    std::printf("metered: %.6f stops, and %.6f with a bloom of all the light\n",
                static_cast<double>(stops), static_cast<double>(bloomed));
    CY_CHECK_NEAR(stops, bloomed, 1.0e-4F);
    CY_CHECK_GT(ring(with, Extent{}, kMiddle, 20.0F, 30.0F),
                ring(without, Extent{}, kMiddle, 20.0F, 30.0F) + 10.0);
    // The glow is what a manual exposure of what was metered has, by night and four stops up.
    const auto by_hand = [&studio](const char* paint, f32 up, f32 metered_stops) {
        return studio.draw(lamp(paint, 0.3F, up)
                               .exposure("manual", kDaylight - 16.0F - metered_stops, up - 14.0F)
                               .bloom({.intensity = 1.0F}));
    };
    CY_CHECK_LE(worst_difference(with, by_hand("lamp", 0.0F, bloomed)), 2U);
    const auto [day_stops, day] =
        metered(dark("lamp-by-day", 4.0F).bloom({.intensity = 1.0F}), "automatic-day");
    CY_CHECK_LT(day_stops, bloomed - 3.0F);
    CY_CHECK_LE(worst_difference(day, by_hand("lamp-by-day", 4.0F, day_stops)), 2U);
}

CY_TEST_CASE("what is brighter than the frame can hold glows, and leaves no hole") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Picture without = studio.draw(night(lamp("furnace")));
    const Picture with = studio.draw(night(lamp("furnace")).bloom(), {.name = "furnace"});
    // The glow takes light only from the lamp itself.
    u32 darker = 0;
    for (usize at = 0; at < with.size(); ++at) {
        darker += level(with[at]) < level(without[at]) - 1.0 ? 1U : 0U;
    }
    CY_CHECK_EQ(darker, 0U);
    CY_CHECK_GT(ring(with, Extent{}, kMiddle, 20.0F, 30.0F), 200.0);
}

// A frame has one size for as long as its device has it: an editor's runtime and a packaged game
// are given theirs when they start, and a window that is resized stretches the finished picture
// (samples/play/presenter.h).
CY_TEST_CASE("a picture of any size has it") {
    constexpr Extent kExtents[] = {{1, 1},    {2, 3},     {7, 5},    {401, 17},
                                   {17, 401}, {641, 359}, {1279, 33}};
    for (const Extent& extent : kExtents) {
        Studio studio(extent);
        if (!studio.usable()) {
            return;
        }
        const Picture without = studio.draw(night(lamp("lamp", 1.5F)));
        const Picture with = studio.draw(night(lamp("lamp", 1.5F)).bloom());
        CY_CHECK(studio.frame().bloom().active());
        // Of six texels none is the lamp.
        CY_CHECK((extent.height < 5U || with != without));
        std::printf("%u x %u: mean level %.2f, and %.2f with bloom\n", extent.width, extent.height,
                    mean(without), mean(with));
    }
}

CY_TEST_CASE("the widest glow is the same share of a picture of any height") {
    f64 shares[2] = {};
    constexpr Extent kSizes[] = {{480, 270}, {1920, 1080}};
    for (u32 size = 0; size < 2; ++size) {
        Studio studio(kSizes[size]);
        if (!studio.usable()) {
            return;
        }
        const Picture with = studio.draw(night(lamp()).bloom({.scatter = 0.9F}));
        const auto wide = static_cast<f32>(kSizes[size].height);
        shares[size] = ring(with, kSizes[size], Vec2{wide * 16.0F / 18.0F, wide * 0.5F},
                            wide * 0.2F, wide * 0.25F);
    }
    std::printf("far glow: %.2f at 270 rows, %.2f at 1080\n", shares[0], shares[1]);
    CY_CHECK_NEAR(shares[0], shares[1], shares[0] * 0.15);
}

/// How many texels a mark drawn over the picture covers, and how many beyond it changed because of
/// it in the picture with a bloom.
struct Marked {
    u32 line = 0;
    u32 beyond = 0;
};
/// The threshold is so low that a white mark would glow if bloom saw it.
constexpr Glow kAllGlows{.intensity = 1.0F, .threshold_stops = -6.0F};

template <class Mark>
Marked marked(Studio& studio, const char* name, const Mark& mark) {
    const Scene plain = night(lamp());
    const Scene bloomed = Scene(plain).bloom(kAllGlows);
    const Picture without = studio.draw(plain);
    const Picture glowing = studio.draw(bloomed);
    mark(plain);
    const Picture over = studio.draw(plain);
    const Picture both = studio.draw(bloomed, {.name = name});
    Marked out;
    for (usize at = 0; at < both.size(); ++at) {
        const bool covered = over[at] != without[at];
        out.line += covered ? 1U : 0U;
        out.beyond += !covered && both[at] != glowing[at] ? 1U : 0U;
    }
    std::printf("%s: %u texels of it, %u changed beyond it\n", name, out.line, out.beyond);
    return out;
}

CY_TEST_CASE("a selection's outline does not glow") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    SelectionOverlay outline(allocator());
    CY_REQUIRE(studio.frame().add_overlay(outline).has_value());
    const Marked seen = marked(studio, "outline", [&](const Scene& scene) {
        CY_REQUIRE(outline.marks()
                       .select(Studio::identity(scene, 1), rendering::selection::HighlightColour{})
                       .has_value());
    });
    CY_CHECK_GT(seen.line, 100U);
    CY_CHECK_EQ(seen.beyond, 0U);
}

#if defined(CY_UI)
/// A white panel, drawn where `ViewportInterface` draws a game's interface.
class Panel final : public cy::sample::editor_window::FrameOverlay {
public:
    Panel() : store_(allocator()), buffer_(allocator()), renderer_(allocator()) {
        const auto screen = store_.create(ui::kNoElement, Name::intern("screen"));
        CY_REQUIRE(screen.has_value());
        store_.layout_input(*screen)->model = ui::LayoutModel::Absolute;
        const auto panel = store_.create(*screen, Name::intern("panel"));
        CY_REQUIRE(panel.has_value());
        ui::LayoutInput* const placed = store_.layout_input(*panel);
        placed->model = ui::LayoutModel::Absolute;
        placed->offset_min = Vec2{40.0F, 40.0F};
        placed->offset_max = Vec2{130.0F, 100.0F};
        store_.paint(*panel)->background = 0xFFFFFFFFU;
    }

    void show() noexcept { shown_ = true; }

    [[nodiscard]] Status create(
        const cy::sample::editor_window::OverlayTarget& target) noexcept override {
        viewport_ = Vec2{static_cast<f32>(target.width), static_cast<f32>(target.height)};
        ui::render::UiRendererDescription description;
        description.width = target.width;
        description.height = target.height;
        description.output_format = target.format;
        return renderer_.create(*target.device, description);
    }
    [[nodiscard]] Status declare(const rendering::pipeline::FrameRecorder& /*recorder*/,
                                 Span<const rendering::ResourceId> /*skinned*/,
                                 rendering::assembly::FrameSinks& sinks) noexcept override {
        if (!shown_) {
            return ok();
        }
        ui::ScaleSettings scale;
        scale.mode = ui::ScaleMode::FixedPixel;
        ui::LayoutReport laid;
        ui::FlattenReport flat;
        Status made = ui::layout(store_, scale, viewport_, nullptr, laid);
        made = made ? ui::flatten(store_, ui::Rect{0.0F, 0.0F, viewport_.x, viewport_.y}, buffer_,
                                  flat)
                    : made;
        made = made ? renderer_.submit(buffer_, 1.0F) : made;
        sinks.ui = renderer_.stage();
        return made;
    }

private:
    ui::ElementStore store_;
    ui::PrimitiveBuffer buffer_;
    ui::render::UiRenderer renderer_;
    Vec2 viewport_;
    bool shown_ = false;
};

CY_TEST_CASE("a game's interface does not glow") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    Panel panel;
    CY_REQUIRE(studio.frame().add_overlay(panel).has_value());
    const Marked seen = marked(studio, "interface", [&](const Scene& /*scene*/) { panel.show(); });
    CY_CHECK_EQ(seen.line, 90U * 60U);
    CY_CHECK_EQ(seen.beyond, 0U);
}
#endif

CY_TEST_CASE("a world that is played glows as it does in the editor, where its lamps are now") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    // The floor, the block and the sun are before the lamp.
    constexpr usize kLamp = 3;
    constexpr f32 kAside = -2.0F;
    const Scene scene = night(lamp()).bloom();
    const Picture edited = studio.draw(scene);
    const Picture moved = studio.draw(
        night(ground().mesh("sphere", "lamp", Vec3{kAside, 1.5F, 0.0F}, Vec3{0.3F, 0.3F, 0.3F}))
            .bloom());
    CY_REQUIRE(moved != edited);

    ser::World world(allocator());
    studio.read(scene, world);
    const auto solver = physics::reference::create_server(allocator());
    CY_REQUIRE(solver.has_value());
    CY_REQUIRE((*solver)->initialize().has_value());
    {
        gameplay::PlaySession session(allocator(), world);
        gameplay::PlayConfiguration configuration;
        configuration.physics = *solver;
        configuration.schema = &studio.schema();
        CY_REQUIRE(session.enter(configuration).has_value());
        studio.frame().set_playing(true);
        CY_REQUIRE(session.tick().has_value());
        CY_CHECK(studio.draw(world) == edited);
        CY_CHECK(studio.frame().bloom().active());

        const scene::Node played =
            session.tree()->node(session.entity_for(world.nodes()[kLamp].identity));
        Transform stands = played.local_transform();
        stands.translation.x = kAside;
        CY_REQUIRE(played.set_local_transform(stands).has_value());
        CY_REQUIRE(session.tick().has_value());
        CY_CHECK(studio.draw(world, {.name = "played"}) == moved);

        CY_REQUIRE(session.stop().has_value());
        studio.frame().set_playing(false);
        CY_CHECK(studio.draw(world) == edited);
    }
    (*solver)->shutdown();
    physics::reference::destroy_server(*solver, allocator());
}

CY_TEST_CASE("a view of the GI does not glow") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Extent extent;
    const std::vector<u32> texels(static_cast<usize>(extent.width) * extent.height, 0xFFFFFFFFU);
    CY_REQUIRE(studio.frame()
                   .set_gi_overlay(render::DebugViewMode::GiIndirectDiffuse,
                                   {texels.data(), texels.size()}, extent.width, extent.height)
                   .has_value());
    const Glow all{.intensity = 1.0F, .threshold_stops = -8.0F};
    CY_CHECK(studio.draw(night(lamp()).bloom(all)) == studio.draw(night(lamp())));
}

/// What the camera sees of a small lamp as it turns by an angle a frame, up a little too.
struct Turning {
    Camera camera;
    Vec2 lamp;
};
Turning turning(u32 frame, f32 per_frame) {
    const f32 turn = static_cast<f32>(frame) * per_frame;
    const f32 focal = 180.0F / std::tan(0.45F);
    return {camera_at(Vec3{0.0F, 1.5F, 9.0F}, Vec3{std::sin(turn), turn * 0.37F, -std::cos(turn)}),
            Vec2{320.0F - (std::tan(turn) * focal), 180.0F + (turn * 0.37F * focal)}};
}

constexpr u32 kTurn = 72;
/// The frames a history takes to fill.
constexpr u32 kSettled = 24;

/// How much a run of numbers moves, as shares of its mean.
struct Steadiness {
    f64 mean = 0.0;
    f64 range = 0.0;
    f64 step = 0.0;
};
Steadiness steadiness_of(const std::vector<f64>& values) {
    Steadiness out;
    for (usize at = 0; at < values.size(); ++at) {
        out.mean += values[at] / static_cast<f64>(values.size());
        out.step = std::max(out.step, at == 0 ? 0.0 : std::fabs(values[at] - values[at - 1]));
    }
    const auto [least, most] = std::ranges::minmax(values);
    out.range = (most - least) / out.mean;
    out.step /= out.mean;
    return out;
}

CY_TEST_CASE("a small lamp's glow holds still while the camera moves") {
    // Three texels across, before a night sky, forty and fifteen hundred times what the picture
    // shows as white: it covers a texel more or less from one frame to the next.
    // By a third of a texel a frame, and by enough that the picture's own history is dropped.
    constexpr f32 kSlow = 0.00087F;
    constexpr f32 kFast = 0.0095F;
    for (const auto& [paint, per_frame] :
         {std::pair{"lamp", kSlow}, std::pair{"beacon", kSlow}, std::pair{"beacon", kFast}}) {
        Studio studio({}, true);
        if (!studio.usable()) {
            return;
        }
        const auto turn = [&studio, angle = per_frame](const Scene& scene, u64 camera) {
            studio.frame().look_through(camera);
            std::vector<Picture> pictures;
            pictures.reserve(kTurn);
            for (u32 frame = 0; frame < kTurn; ++frame) {
                pictures.push_back(studio.draw(scene, {static_cast<f32>(frame) / 60.0F, nullptr,
                                                       turning(frame, angle).camera}));
            }
            return pictures;
        };
        const std::vector<Picture> without = turn(night(lamp(paint, 0.06F)), 1);
        const std::vector<Picture> with = turn(night(lamp(paint, 0.06F)).bloom(), 2);
        std::vector<f64> glow;
        std::vector<f64> itself;
        for (u32 frame = kSettled; frame < kTurn; ++frame) {
            const Vec2 at = turning(frame, per_frame).lamp;
            itself.push_back(ring(without[frame], Extent{}, at, 0.0F, 8.0F));
            glow.push_back(ring(with[frame], Extent{}, at, 5.0F, 16.0F) -
                           ring(without[frame], Extent{}, at, 5.0F, 16.0F));
        }
        const Steadiness lit = steadiness_of(glow);
        const Steadiness seen = steadiness_of(itself);
        std::printf(
            "%s: a glow of %.1f levels moves by %.3f of itself in a frame at most and %.3f "
            "in all; the lamp by %.3f and %.3f\n",
            paint, lit.mean, lit.step, lit.range, seen.step, seen.range);
        CY_CHECK_GT(lit.mean, 5.0);
        // It was 0.54, 0.49 and 0.16 before the glow had a history.
        CY_CHECK_LT(lit.step, 0.12);
        CY_CHECK_LT(lit.range, 0.6);
    }
}

CY_TEST_CASE("a light that appears glows at once") {
    // One that is switched on, and one that a wall in front of it no longer hides.
    const auto walled = [](f32 aside) {
        return lamp().mesh("block", "grey", Vec3{0.0F, 0.5F, aside}, Vec3{2.0F, 2.0F, 0.2F});
    };
    struct Arrival {
        const char* name = nullptr;
        Scene before;
        Scene after;
    };
    const Arrival arrivals[] = {{"switched on", night(lamp("dim")), night(lamp())},
                                {"uncovered", night(walled(3.0F)), night(walled(60.0F))}};
    constexpr u32 kDark = 20;
    Studio studio({}, true);
    if (!studio.usable()) {
        return;
    }
    u64 camera = 1;
    for (const auto& [name, before, after] : arrivals) {
        std::vector<f64> levels[2];
        for (const bool bloomed : {false, true}) {
            studio.frame().look_through(camera++);
            for (u32 frame = 0; frame < kDark + 40; ++frame) {
                Scene scene = frame < kDark ? before : after;
                const Picture picture = studio.draw(bloomed ? scene.bloom() : scene,
                                                    {.seconds = static_cast<f32>(frame) / 60.0F});
                levels[bloomed ? 1 : 0].push_back(ring(picture, Extent{}, kMiddle, 20.0F, 30.0F));
            }
        }
        const auto glow = [&levels](u32 frame) {
            return levels[1][kDark + frame] - levels[0][kDark + frame];
        };
        std::printf(
            "%s: a glow of %.1f levels in the first frame, %.1f in the second, %.1f in the "
            "tenth and %.1f in the end\n",
            name, glow(0), glow(1), glow(9), glow(39));
        CY_CHECK_GT(glow(39), 20.0);
        // The picture's own history hides a little of what appears. A glow without a history has
        // 0.87 of itself in its first frame here; a tenth of the light, as it had, was 0.22 to
        // 0.29.
        CY_CHECK_GT(glow(0), glow(39) * 0.75);
        CY_CHECK_GT(glow(9), glow(39) * 0.85);
        CY_CHECK_LT(glow(0), glow(39) * 1.2);
    }
}

CY_TEST_CASE("a glow does not stay where its lamp was") {
    // Towards the lamp for a while, and then in one frame far enough to have it out of the picture.
    const auto turned = [](Studio& studio, const Scene& scene) {
        for (u32 frame = 0; frame < 12; ++frame) {
            (void)studio.draw(scene, {.seconds = static_cast<f32>(frame) / 60.0F});
        }
        return studio.draw(
            scene, {0.2F, nullptr, camera_at(Vec3{0.0F, 1.5F, 9.0F}, Vec3{1.0F, 0.0F, -0.6F})});
    };
    Studio dark({}, true);
    Studio glowing({}, true);
    if (!dark.usable() || !glowing.usable()) {
        return;
    }
    const Scene scene = night(lamp("beacon"));
    CY_CHECK_LE(worst_difference(turned(glowing, Scene(scene).bloom()), turned(dark, scene)), 1U);
}

CY_TEST_CASE("what it costs, when asked") {
    if (std::getenv("CY_BLOOM_COST") == nullptr) {
        return;
    }
    Studio studio({1920, 1080}, true, false);
    if (!studio.usable()) {
        return;
    }
    studio.frame().keep_pixels(false);
    const Scene scene = night(lamp()).bloom();
    ser::World world(allocator());
    CY_REQUIRE(ser::read_world(scene.text(), "bloom.cyworld", world).has_value());
    std::vector<f64> costs;
    for (u32 frame = 0; frame < 640; ++frame) {
        CY_REQUIRE(studio.frame()
                       .render(world, kAhead, false, nullptr, static_cast<f32>(frame) / 60.0F)
                       .has_value());
        if (frame >= 40) {
            costs.push_back(studio.frame().bloom().device_ms());
        }
    }
    std::ranges::sort(costs);
    std::printf("bloom at 1920x1080: median %.3f ms, 99th percentile %.3f, worst %.3f\n",
                costs[costs.size() / 2], costs[costs.size() * 99 / 100], costs.back());
    CY_CHECK_GT(costs.front(), 0.0);
}
