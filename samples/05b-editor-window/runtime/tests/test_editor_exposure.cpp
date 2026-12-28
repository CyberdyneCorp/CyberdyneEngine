// SPDX-License-Identifier: MIT
// The exposure of an authored world, in the frame that the viewport, Play and a packaged game draw.
// `smoke.editor_exposure`. The settings alone are unit.editor_exposure_settings'.
//
// THE MAIN CASE NEEDS NO REFERENCE PICTURE: a scene with every light twelve stops darker, seen at
// an exposure twelve stops lower, is the same picture. Whatever in the frame has a brightness of
// its own that the setting does not reach stands out twelve stops too bright.
// CY_EXPOSURE_SHOTS=<directory> keeps the pictures.
#include "authored_frame.h"
#include "golden.h"

#include <cy/backends/rhi/backend.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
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
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {
using namespace cy;
namespace ser = cy::scene::serialization;
using cy::sample::editor_window::AuthoredFrame;
using cy::sample::first_light::Camera;
using Picture = std::vector<u32>;

constexpr u32 kWidth = 640;
constexpr u32 kHeight = 360;
/// The exposure value of the frame's own -16 stops.
constexpr f32 kDaylight = 15.7369656F;
constexpr f32 kSun = 20000.0F;

constexpr const char* kTypes = R"(cyworld 1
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
type 4 runtime "Exposure"
  field 11 bool "enabled" ""
  field 12 text "mode" ""
  field 13 float "ev100" ""
  field 14 float "compensation_stops" ""
  field 15 float "min_ev100" ""
  field 16 float "max_ev100" ""
  field 17 float "brightening_per_second" ""
  field 18 float "darkening_per_second" ""
  field 19 float "sky_stops" ""
type 5 runtime "CloudVolume"
  field 20 bool "enabled" ""
  field 21 text "cover" ""
type 6 runtime "VolumetricFog"
  field 22 float "visibility_metres" ""
type 7 runtime "Ocean"
  field 23 bool "enabled" ""
  field 24 float "clarity" ""
  field 25 float "scattering_scale" ""
  field 26 float "sea_level_metres" ""
)";

std::string number(f32 value) {
    char text[32];
    (void)std::snprintf(text, sizeof(text), "%.9g ", static_cast<double>(value));
    return text;
}
std::string three(Vec3 value) {
    return number(value.x) + number(value.y) + number(value.z);
}

/// A world's text, an object at a time.
class Scene {
public:
    Scene& mesh(const char* mesh, Vec3 at, Vec3 scale) {
        placed("Mesh", at, scale, Quat{0.0F, 0.0F, 0.0F, 1.0F});
        text_ += "  component 2\n    field 4 \"content/beauty/meshes/" + std::string(mesh) +
                 ".cyprim\"\n";
        return *this;
    }
    Scene& sun(f32 illuminance) {
        return light(0, Vec3{0.0F, 20.0F, 0.0F}, Vec3{-0.5F, -0.6F, -0.4F}, illuminance);
    }
    Scene& spot(f32 candela) {
        return light(2, Vec3{-2.0F, 9.0F, 1.0F}, Vec3{0.1F, -1.0F, -0.1F}, candela);
    }
    /// `fields` are lines of the component.
    Scene& exposure(const std::string& fields) {
        node("Exposure");
        text_ += "  component 4\n" + fields;
        return *this;
    }
    Scene& manual(f32 ev100, f32 sky_stops = 0.0F) {
        return exposure("    field 13 " + number(ev100) + "\n    field 19 " + number(sky_stops) +
                        "\n");
    }
    Scene& automatic(const std::string& fields = "") {
        return exposure("    field 12 \"automatic\"\n" + fields);
    }
    Scene& clouds() {
        node("Sky");
        text_ += "  component 5\n    field 20 true\n    field 21 \"partly_cloudy\"\n";
        return *this;
    }
    Scene& fog() {
        node("Fog");
        text_ += "  component 6\n    field 22 60\n";
        return *this;
    }
    Scene& ocean() {
        node("Ocean");
        text_ +=
            "  component 7\n    field 23 true\n    field 24 1\n    field 25 1\n    field 26 0\n";
        return *this;
    }
    [[nodiscard]] std::string text() const { return kTypes + text_; }

private:
    void node(const char* name) {
        text_ += "node " + std::to_string(nodes_++) + R"( - "test" ")" + name + "\"\n";
    }
    void placed(const char* name, Vec3 at, Vec3 scale, Quat turn) {
        node(name);
        text_ += "  component 1\n    field 1 " + number(turn.x) + number(turn.y) + number(turn.z) +
                 number(turn.w) + "\n    field 2 " + three(at) + "\n    field 3 " + three(scale) +
                 "\n";
    }
    Scene& light(u32 kind, Vec3 at, Vec3 towards, f32 intensity) {
        placed("Light", at, Vec3{1.0F, 1.0F, 1.0F},
               Quat::look_rotation(normalize(towards), Vec3{0.0F, 0.0F, 1.0F}));
        text_ += "  component 3\n    field 5 " + std::to_string(kind) + "\n    field 6 " +
                 number(intensity) + "\n    field 7 30\n    field 8 0.5\n    field 9 0.6\n" +
                 "    field 10 true\n";
        return *this;
    }

    u32 nodes_ = 0;
    std::string text_;
};

/// Some things to see: a floor and two blocks on it.
Scene objects() {
    Scene scene;
    scene.mesh("block", Vec3{0.0F, -0.95F, 0.0F}, Vec3{30.0F, 1.0F, 30.0F})
        .mesh("block", Vec3{-1.5F, 0.0F, 0.0F}, Vec3{0.8F, 1.5F, 0.8F})
        .mesh("pillar", Vec3{2.0F, 0.0F, -1.0F}, Vec3{0.8F, 0.8F, 0.8F});
    return scene;
}
Scene daylit(f32 sun = kSun) {
    return objects().sun(sun);
}

Camera camera_at(Vec3 eye) {
    Camera camera;
    camera.position[0] = static_cast<f64>(eye.x);
    camera.position[1] = static_cast<f64>(eye.y);
    camera.position[2] = static_cast<f64>(eye.z);
    camera.forward = normalize(Vec3{0.0F, -0.2F, -1.0F});
    camera.up = Vec3{0.0F, 1.0F, 0.0F};
    camera.fov_y_radians = 0.9F;
    camera.near_plane = 0.1F;
    return camera;
}
constexpr Vec3 kEye{0.0F, 3.0F, 9.0F};

f64 mean(const Picture& picture) {
    f64 total = 0.0;
    for (const u32 texel : picture) {
        total += (0.2126 * (texel & 0xFFU)) + (0.7152 * ((texel >> 8U) & 0xFFU)) +
                 (0.0722 * ((texel >> 16U) & 0xFFU));
    }
    return total / static_cast<f64>(picture.size());
}

struct Difference {
    u32 worst = 0;
    f64 mean = 0.0;
};
Difference between(const Picture& a, const Picture& b) {
    CY_REQUIRE_EQ(a.size(), b.size());
    Difference out;
    for (usize at = 0; at < a.size(); ++at) {
        for (const u32 shift : {0U, 8U, 16U}) {
            const u32 one = (a[at] >> shift) & 0xFFU;
            const u32 two = (b[at] >> shift) & 0xFFU;
            const u32 apart = one > two ? one - two : two - one;
            out.worst = std::max(out.worst, apart);
            out.mean += apart;
        }
    }
    out.mean /= static_cast<f64>(a.size() * 3U);
    return out;
}

void count_errors(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "exposure: %s\n", message);
    }
}

struct Shot {
    f32 seconds = 0.0F;
    bool editor_lighting = false;
    const char* name = nullptr;
};

/// A device and a frame on it.
class Studio {
public:
    explicit Studio(bool temporal = false)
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
        description.application_name = "the exposure of an authored world";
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
        CY_REQUIRE(frame_->initialize(kWidth, kHeight, CY_TEST_PROJECT, temporal).has_value());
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
    [[nodiscard]] AuthoredFrame& frame() noexcept { return *frame_; }

    [[nodiscard]] Picture draw(const Scene& scene, const Shot& shot = {}, Vec3 eye = kEye) {
        ser::World world(allocator_);
        CY_REQUIRE(ser::read_world(scene.text(), "exposure.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema_).has_value());
        CY_REQUIRE(
            frame_->render(world, camera_at(eye), shot.editor_lighting, nullptr, shot.seconds)
                .has_value());
        const auto pixels = frame_->pixels();
        CY_REQUIRE_EQ(pixels.size(), static_cast<usize>(kWidth) * kHeight);
        Picture picture(pixels.begin(), pixels.end());
        keep(picture, shot.name);
        return picture;
    }
    /// The picture once an automatic exposure has metered it, seen by a camera of its own.
    [[nodiscard]] Picture settled(const Scene& scene, const Shot& shot = {}) {
        frame_->look_through(++camera_);
        (void)draw(scene, shot);
        return draw(scene, shot);
    }

private:
    void keep(const Picture& picture, const char* name) const {
        const char* const directory = std::getenv("CY_EXPOSURE_SHOTS");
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
    u64 camera_ = 100;
};

}  // namespace

CY_TEST_CASE("an exposure that is off is the frame without one, byte for byte") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const std::string off = "    field 11 false\n    field 13 4\n    field 19 -8\n";
    for (const bool editor : {false, true}) {
        const Shot shot{.editor_lighting = editor};
        const Picture without = studio.draw(daylit().clouds(), shot);
        CY_CHECK(studio.draw(daylit().clouds().exposure(off), shot) == without);
        CY_CHECK(studio.draw(daylit().clouds().exposure(off + "    field 12 \"automatic\"\n"),
                             shot) == without);
        // Nor does one leave anything behind.
        (void)studio.settled(daylit().clouds().automatic(), shot);
        CY_CHECK(studio.draw(daylit().clouds(), shot) == without);
    }
}

CY_TEST_CASE("a scene twelve stops darker, exposed for it, is the same picture") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const f32 dimmed = std::exp2(-12.0F);
    const auto land = [](f32 light) { return daylit(kSun * light).spot(6.0e6F * light); };
    const auto sea = [&land](f32 light) { return land(light).ocean(); };
    const auto check = [&studio, dimmed](const char* what, const auto& build, u32 bound) {
        const Picture day = studio.draw(build(1.0F).manual(kDaylight), {.name = what});
        const std::string dark = std::string(what) + "-dark";
        const Picture night =
            studio.draw(build(dimmed).manual(kDaylight - 12.0F, -12.0F), {.name = dark.c_str()});
        const Difference apart = between(day, night);
        std::printf("%s: mean level %.1f, worst channel %u, mean %.4f\n", what, mean(day),
                    apart.worst, apart.mean);
        CY_CHECK_GT(mean(day), 20.0);
        CY_CHECK_LE(apart.worst, bound);
    };
    check("land", land, 1U);
    check("clouds", [&land](f32 light) { return land(light).clouds(); }, 1U);
    check("fog", [&land](f32 light) { return land(light).fog(); }, 1U);
    check("fog-and-clouds", [&land](f32 light) { return land(light).clouds().fog(); }, 1U);
    check("sea", sea, 2U);
}

CY_TEST_CASE("a lower exposure value is a brighter picture, and the default is the daylight one") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Picture without = studio.draw(daylit());
    CY_CHECK_LE(between(without, studio.draw(daylit().exposure(""))).worst, 1U);
    const f64 darker = mean(studio.draw(daylit().manual(kDaylight + 1.0F)));
    const f64 brighter = mean(studio.draw(daylit().manual(kDaylight - 1.0F)));
    std::printf("mean level %.1f, a stop over %.1f, a stop under %.1f\n", mean(without), darker,
                brighter);
    CY_CHECK_LT(darker, mean(without) * 0.75);
    CY_CHECK_GT(brighter, mean(without) * 1.25);
}

CY_TEST_CASE("the Editor view shows a world with an exposure as its game does") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Scene dusk = daylit(3.0F).spot(2000.0F).manual(4.0F, -12.0F);
    CY_CHECK(studio.draw(dusk, {.editor_lighting = true}) ==
             studio.draw(dusk, {.editor_lighting = false}));
    // A world with no light yet is seen by the editor's own, which is as bright at any exposure.
    const Shot editor{.editor_lighting = true};
    const Picture unlit = studio.draw(objects().manual(kDaylight, -40.0F), editor);
    CY_CHECK_GT(mean(unlit), 20.0);
    CY_CHECK_LE(between(unlit, studio.draw(objects().manual(4.0F, -40.0F), editor)).worst, 1U);
}

CY_TEST_CASE("automatic exposure finds a dark scene and a bright one, within its range") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Scene day = daylit().automatic();
    const Picture bright = studio.settled(day, {.name = "automatic-day"});
    const Scene night = daylit(kSun * std::exp2(-10.0F)).automatic("    field 19 -10\n");
    const Picture dark = studio.settled(night, {.name = "automatic-night"});
    const Difference apart = between(bright, dark);
    std::printf("automatic: day %.1f, night %.1f, worst channel %u\n", mean(bright), mean(dark),
                apart.worst);
    CY_CHECK_GT(mean(bright), 40.0);
    // A histogram's bin is a sixteenth of a stop.
    CY_CHECK_LE(apart.worst, 8U);
    // Held to a range that ends five stops above the night, which it then shows as night.
    const Scene held =
        daylit(kSun * std::exp2(-10.0F)).automatic("    field 15 9\n    field 19 -10\n");
    CY_CHECK_LT(mean(studio.settled(held)), mean(dark) * 0.5);
    // Two stops brighter than metered.
    CY_CHECK_GT(mean(studio.settled(daylit().automatic("    field 14 2\n"))), mean(bright) * 1.3);
}

CY_TEST_CASE("an automatic exposure is drawn the same however long a machine takes") {
    std::vector<Picture> runs;
    for (const u32 pause : {0U, 30U}) {
        Studio studio(true);
        if (!studio.usable()) {
            return;
        }
        Picture last;
        // The scene darkens on the way, so that the exposure is still moving at the end.
        for (u32 frame = 0; frame < 12; ++frame) {
            const f32 sun = frame < 4 ? kSun : kSun * 0.05F;
            last = studio.draw(daylit(sun).automatic(), {static_cast<f32>(frame) / 30.0F});
            std::this_thread::sleep_for(std::chrono::milliseconds(pause));
        }
        runs.push_back(last);
        // A still picture stays as it is while nothing moves.
        const Shot still{11.0F / 30.0F};
        const Picture one = studio.draw(daylit(kSun * 0.05F).automatic(), still);
        for (u32 frame = 0; frame < 3; ++frame) {
            (void)studio.draw(daylit(kSun * 0.05F).automatic(), still);
        }
        CY_CHECK_LE(
            std::fabs(mean(studio.draw(daylit(kSun * 0.05F).automatic(), still)) - mean(one)), 0.5);
    }
    CY_CHECK(runs[0] == runs[1]);
}

CY_TEST_CASE("automatic exposure follows by the second and not by the frame") {
    std::vector<f64> levels;
    for (const u32 rate : {20U, 160U}) {
        Studio studio;
        if (!studio.usable()) {
            return;
        }
        (void)studio.settled(daylit().automatic());
        const Scene darker = daylit(kSun * 0.05F).automatic("    field 19 -4\n");
        // Half a second of it, at one stop in e a second: well on its way and not there.
        Picture last;
        for (u32 frame = 0; frame <= rate / 2U; ++frame) {
            last = studio.draw(darker, {static_cast<f32>(frame) / static_cast<f32>(rate)});
        }
        levels.push_back(mean(last));
        const f64 arrived = [&] {
            Studio fresh;
            return mean(fresh.settled(darker));
        }();
        std::printf("%u frames a second: level %.2f of %.2f\n", rate, levels.back(), arrived);
        CY_CHECK_LT(levels.back(), arrived * 0.9);
    }
    CY_CHECK_NEAR(levels[0], levels[1], levels[1] * 0.06);
}

CY_TEST_CASE("another camera is metered anew, and a step is not") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const Scene slow = daylit(kSun * 0.05F).automatic("    field 18 0.01\n    field 19 -4\n");
    (void)studio.settled(daylit().automatic("    field 18 0.01\n"));
    // The same camera a moment later: far too slow to have followed.
    (void)studio.draw(slow);
    const f64 before = mean(studio.draw(slow));
    studio.frame().look_through(7);
    CY_CHECK_NEAR(mean(studio.draw(slow)), before, before * 0.05);
    CY_CHECK_GT(mean(studio.draw(slow)), before * 1.5);
}

CY_TEST_CASE("a view of the GI is not metered") {
    Studio studio;
    if (!studio.usable()) {
        return;
    }
    const std::vector<u32> texels(static_cast<usize>(kWidth) * kHeight, 0xFF408020U);
    const auto overlay = [&](render::DebugViewMode mode) {
        CY_REQUIRE(studio.frame()
                       .set_gi_overlay(mode, {texels.data(), texels.size()}, kWidth, kHeight)
                       .has_value());
    };
    overlay(render::DebugViewMode::GiIndirectDiffuse);
    const Picture without = studio.draw(daylit());
    CY_CHECK_LE(between(without, studio.settled(daylit().automatic())).worst, 1U);
    CY_CHECK_LE(between(without, studio.draw(daylit().manual(5.0F))).worst, 1U);
    overlay(render::DebugViewMode::Off);
}
