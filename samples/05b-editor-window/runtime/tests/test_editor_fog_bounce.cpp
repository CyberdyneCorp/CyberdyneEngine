// SPDX-License-Identifier: MIT
// The light that an authored world's surfaces throw back, in its fog: `smoke.editor_fog_bounce`.
// CY_EDITOR_FOG_CAPTURE=<path> writes each picture beside it.
//
// Two tunnels side by side with a wall between them, and nothing at their far end. A lamp shines on
// the red wall of the left one. A pixel that looks through a tunnel at its far end shows what is in
// the fog and nothing else, for no surface is behind it.

#include "authored_frame.h"
#include "authored_gi_world.h"
#include "golden.h"

#include <cy/backends/rhi/backend.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/import/model.h>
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
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {
using namespace cy;
namespace ser = cy::scene::serialization;
using cy::sample::editor_window::AuthoredFrame;
using cy::sample::editor_window::AuthoredGi;
using cy::sample::editor_window::AuthoredGiWorld;

constexpr u32 kWidth = 640;
constexpr u32 kHeight = 360;
/// Long enough for the picture's own history and for the fog's to be as long as they get.
constexpr u32 kSettled = 32;

Allocator& allocator() {
    return system_allocator(MemoryDomain::Gpu);
}

/// A directory with a box and three cooked paints in it.
class Project {
public:
    Project() {
        root_ = std::filesystem::temp_directory_path() /
                ("cy-fog-bounce-" + std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::create_directories(root_ / ".cy" / "cooked");
        std::filesystem::copy_file(std::filesystem::path(CY_GI_TEST_DATA) / "gi_box.cyprim",
                                   root_ / "box.cyprim",
                                   std::filesystem::copy_options::overwrite_existing);
        paint("red", 0.8F, 0.04F, 0.04F);
        paint("grey", 0.5F, 0.5F, 0.5F);
        paint("black", 0.0F, 0.0F, 0.0F);
    }
    ~Project() {
        std::error_code ignored;
        std::filesystem::remove_all(root_, ignored);
    }
    Project(const Project&) = delete;
    Project& operator=(const Project&) = delete;

    [[nodiscard]] std::string path() const { return root_.string(); }

private:
    void paint(const char* name, f32 red, f32 green, f32 blue) const {
        import::StandardMaterial material;
        material.base_colour[0] = red;
        material.base_colour[1] = green;
        material.base_colour[2] = blue;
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

/// A world's text, a node at a time.
class Scene {
public:
    Scene() {
        text_ = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
  field 5 text "material" ""
type 3 runtime "LightSource"
  field 10 int "kind" ""
  field 15 float "intensity" ""
  field 16 float "range" ""
type 4 runtime "GiSettings"
  field 20 text "mode" ""
type 5 runtime "VolumetricFog"
  field 30 bool "enabled" ""
  field 31 float "visibility_metres" ""
  field 32 float "falloff_height_metres" ""
  field 33 float "max_distance_metres" ""
  field 34 text "quality" ""
type 6 runtime "CloudVolume"
  field 40 bool "enabled" ""
  field 41 text "cover" ""
type 7 runtime "GiVolume"
  field 50 float "weight" ""
  field 51 int "sets" ""
  field 52 float "diffuse_intensity" ""
)";
    }
    Scene& box(const char* paint, const char* at, const char* size) {
        node();
        place(at, size);
        text_ += std::string("  component 2\n    field 4 \"box.cyprim\"\n    field 5 \"") + paint +
                 "\"\n";
        return *this;
    }
    Scene& lamp(const char* at, const char* intensity, const char* range) {
        node();
        place(at, "1 1 1");
        text_ += std::string("  component 3\n    field 10 1\n    field 15 ") + intensity +
                 "\n    field 16 " + range + "\n";
        return *this;
    }
    Scene& gi(const char* mode) {
        node();
        text_ += std::string("  component 4\n    field 20 \"") + mode + "\"\n";
        return *this;
    }
    /// All of the GI's diffuse light times `intensity`, which is applied to it as it runs.
    Scene& dimmed(const char* intensity) {
        node();
        place("0 0 -10", "100 100 100");
        text_ += std::string("  component 7\n    field 50 1\n    field 51 8\n    field 52 ") +
                 intensity + "\n";
        return *this;
    }
    Scene& fog(const char* quality) {
        node();
        text_ += std::string(
                     "  component 5\n    field 30 true\n    field 31 60\n    field 32 200\n"
                     "    field 33 40\n    field 34 \"") +
                 quality + "\"\n";
        return *this;
    }
    Scene& sky() {
        node();
        text_ += "  component 6\n    field 40 true\n    field 41 \"clear\"\n";
        return *this;
    }
    [[nodiscard]] const std::string& text() const noexcept { return text_; }

private:
    void node() {
        text_ +=
            "node " + std::to_string(count_) + " - \"test\" \"N" + std::to_string(count_) + "\"\n";
        ++count_;
    }
    void place(const char* at, const char* size) {
        text_ += std::string("  component 1\n    field 1 0 0 0 1\n    field 2 ") + at +
                 "\n    field 3 " + size + "\n";
    }

    std::string text_;
    u32 count_ = 0;
};

/// The tunnels, sixteen metres wide together and twelve long, from four metres before the camera.
Scene tunnels(const char* lamp) {
    Scene scene;
    scene.box("grey", "0 -0.25 -10", "16 0.5 12")
        .box("grey", "0 5.25 -10", "16 0.5 12")
        .box("red", "-8.25 2.5 -10", "0.5 6 12")
        .box("grey", "0 2.5 -10", "0.5 5 12")
        .box("grey", "8.25 2.5 -10", "0.5 6 12")
        // It reaches the red wall and not the pixels below, so all of its light there was thrown.
        .lamp("-6.2 2.5 -11", lamp, "3");
    return scene;
}
constexpr const char* kLamp = "6000000";
constexpr const char* kOut = "0";

struct Colour {
    f32 red = 0.0F;
    f32 green = 0.0F;
};

using Picture = std::vector<u32>;

f32 linear(u32 byte) {
    const f32 value = static_cast<f32>(byte & 0xFFU) / 255.0F;
    return value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
}

/// The mean of the pixels at most so many from (x, y).
Colour patch(const Picture& picture, u32 x, u32 y, u32 columns, u32 rows) {
    Colour sum;
    for (u32 row = y - rows; row < y + rows; ++row) {
        for (u32 column = x - columns; column < x + columns; ++column) {
            const u32 texel = picture[(static_cast<usize>(row) * kWidth) + column];
            sum.red += linear(texel);
            sum.green += linear(texel >> 8U);
        }
    }
    const auto count = static_cast<f32>(4U * columns * rows);
    return {sum.red / count, sum.green / count};
}
/// Out through the left tunnel, and as far to the other side through the right one.
Colour left_of(const Picture& picture) {
    return patch(picture, 272, 186, 8, 8);
}
Colour right_of(const Picture& picture) {
    return patch(picture, 368, 186, 8, 8);
}
/// Out through the middle of the right one, four metres from the wall between them.
Colour far_right_of(const Picture& picture) {
    return patch(picture, 440, 186, 8, 8);
}
/// The first pixels of the right one, along the wall between them.
Colour beside_wall(const Picture& picture) {
    return patch(picture, 349, 186, 3, 20);
}

void keep(const Picture& picture, const char* name) {
    const char* const output = std::getenv("CY_EDITOR_FOG_CAPTURE");
    if (output == nullptr) {
        return;
    }
    cy::render_test::Image image(allocator());
    image.width = kWidth;
    image.height = kHeight;
    CY_REQUIRE(image.texels.append({picture.data(), picture.size()}).has_value());
    const std::string file = std::string(output) + "-" + name + ".png";
    CY_CHECK(cy::render_test::write_png(file.c_str(), image).has_value());
}

void count_errors(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "fog bounce: %s\n", message);
    }
}

/// A frame that draws a world as the viewport and a packaged game do: the GI first, then the fog.
class Studio {
public:
    explicit Studio(const Project& project) : project_(project.path()), schema_(allocator()) {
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
        description.application_name = "volumetric fog bounce smoke";
        description.enable_validation = true;
        description.enable_synchronisation_validation = true;
        rhi::BackendSelection selection;
        auto made = rhi::create_device(allocator(), backend, description, selection);
        if (!made) {
            std::puts("no requested graphics device on this machine");
            return;
        }
        device_ = *made;
        device_->set_validation_callback(&count_errors, &errors_);
        frame_ = std::make_unique<AuthoredFrame>(allocator(), *device_);
        CY_REQUIRE(frame_->initialize(kWidth, kHeight, project_.c_str()).has_value());
        if (!frame_->global_illumination_supported()) {
            std::puts("no requested graphics device on this machine: it draws no GI");
            frame_.reset();
        }
    }
    ~Studio() {
        CY_CHECK_EQ(errors_, 0U);
        frame_.reset();
        gi_.reset();
        if (device_ != nullptr) {
            rhi::destroy_device(allocator(), device_);
        }
    }
    Studio(const Studio&) = delete;
    Studio& operator=(const Studio&) = delete;

    [[nodiscard]] bool has_gpu() const noexcept { return frame_ != nullptr; }
    [[nodiscard]] const AuthoredFrame& frame() const noexcept { return *frame_; }
    /// How many times the GI was built from nothing.
    [[nodiscard]] u64 rebuilds() const { return gi_->lit()->rebuilds(); }

    /// `scene` is the world from here on.
    void open(const Scene& scene) {
        auto next = std::make_unique<ser::World>(allocator());
        CY_REQUIRE(ser::read_world(scene.text(), "fog.cyworld", *next).has_value());
        CY_REQUIRE(ser::resolve_against(*next, schema_).has_value());
        if (gi_ == nullptr) {
            gi_ = std::make_unique<AuthoredGiWorld>(allocator(), project_);
        }
        gi_->bind(next.get());
        world_ = std::move(next);
    }
    /// So many frames of it, and the last one's picture. Without `gi` the frame is never told of
    /// one, whatever the world says.
    Picture draw(u32 frames, const char* name = nullptr, bool gi = true) {
        cy::sample::first_light::Camera camera;
        camera.position[1] = 2.0;
        camera.forward = normalize(Vec3{0.0F, 0.02F, -1.0F});
        camera.up = {0.0F, 1.0F, 0.0F};
        camera.fov_y_radians = 0.9F;
        for (u32 index = 0; index < frames; ++index) {
            AuthoredGi lit;
            bool admitted = false;
            if (gi) {
                gi_->set_sky_radiance(frame_->ambient_radiance(false));
                admitted = gi_->lights_frame() && gi_->advance(Vec3{0.0F, 2.0F, 0.0F}, lit);
            }
            CY_REQUIRE(frame_->set_global_illumination(admitted ? &lit : nullptr).has_value());
            CY_REQUIRE(frame_->render(*world_, camera, false, nullptr, 0.0F).has_value());
        }
        const auto pixels = frame_->pixels();
        CY_REQUIRE_EQ(pixels.size(), static_cast<usize>(kWidth) * kHeight);
        Picture picture(pixels.begin(), pixels.end());
        if (name != nullptr) {
            keep(picture, name);
        }
        return picture;
    }

private:
    std::string project_;
    reflect::TypeRegistry types_;
    ser::AuthoringSchema schema_;
    rhi::Device* device_ = nullptr;
    std::unique_ptr<ser::World> world_;
    std::unique_ptr<AuthoredGiWorld> gi_;
    std::unique_ptr<AuthoredFrame> frame_;
    u32 errors_ = 0;
};

}  // namespace

CY_TEST_CASE("light thrown back by a red wall is in the fog before it, and not behind a wall") {
    const Project project;
    Studio studio(project);
    if (!studio.has_gpu()) {
        return;
    }
    const auto picture = [&studio](const char* lamp, const char* mode, const char* name) {
        studio.open(tunnels(lamp).fog("high").gi(mode));
        const Picture drawn = studio.draw(kSettled, name);
        CY_CHECK_EQ(studio.frame().fog().lit_by_gi(), std::string(mode) == "dynamic");
        return drawn;
    };
    const Picture flat_out = picture(kOut, "none", "flat-out");
    const Picture flat_lit = picture(kLamp, "none", "flat-lit");
    const Picture out = picture(kOut, "dynamic", "out");
    const Picture lit = picture(kLamp, "dynamic", "lit");
    // The lamp's own light does not come this far: without the GI the fog here is what it was.
    CY_CHECK_NEAR(left_of(flat_lit).red, left_of(flat_out).red, 0.002F);

    const f32 red = left_of(lit).red - left_of(out).red;
    const f32 green = left_of(lit).green - left_of(out).green;
    const f32 leaked = right_of(lit).red - right_of(out).red;
    const f32 far = far_right_of(lit).red - far_right_of(out).red;
    const f32 beside = beside_wall(lit).red - beside_wall(out).red;
    std::printf(
        "the lamp's wall gives the fog before it %.5f of red and %.5f of green, over %.5f; "
        "behind the other wall %.4f of that red in the middle, %.4f by the wall and "
        "%.4f along it\n",
        static_cast<double>(red), static_cast<double>(green), static_cast<double>(left_of(out).red),
        static_cast<double>(far / red), static_cast<double>(leaked / red),
        static_cast<double>(beside / red));
    CY_CHECK_GT(red, 0.02F);
    CY_CHECK_GT(red, 2.0F * green);
    // The grid's points are most of a metre apart, and the wall is half of one.
    CY_CHECK_LT(std::fabs(far), 0.05F * red);
    CY_CHECK_LT(std::fabs(leaked), 0.1F * red);
    CY_CHECK_LT(std::fabs(beside), 0.25F * red);
    // And the walls keep out the sky that the ambient has everywhere.
    CY_CHECK_LT(right_of(out).green, 0.8F * right_of(flat_out).green);
}

CY_TEST_CASE("a world that no wall closes has the fog it had: the sky is in it once") {
    // One black box, which throws nothing back, under a clear sky. All of the light in the fog is
    // the sky's: the ambient has it without the GI, and the grid in the ambient's place with it.
    const Project project;
    Studio studio(project);
    if (!studio.has_gpu()) {
        return;
    }
    const auto world = [] { return Scene().box("black", "0 -3 -12", "4 1 4").fog("high").sky(); };
    studio.open(world());
    const Picture without = studio.draw(kSettled, "open-without");
    studio.open(world().gi("dynamic"));
    const Picture with = studio.draw(kSettled, "open-with");
    CY_CHECK(studio.frame().fog().lit_by_gi());
    const Colour before = left_of(without);
    const Colour after = left_of(with);
    std::printf("in the open: %.4f with the GI, %.4f without\n", static_cast<double>(after.green),
                static_cast<double>(before.green));
    CY_CHECK_GT(before.green, 0.05F);
    CY_CHECK_NEAR(after.green, before.green, 0.03F * before.green);
    CY_CHECK_NEAR(after.red, before.red, 0.03F * before.red);
}

CY_TEST_CASE("a world whose GI lights no surface at run time keeps the ambient, byte for byte") {
    const Project project;
    Studio studio(project);
    if (!studio.has_gpu()) {
        return;
    }
    // The first picture is drawn by the calls that there were before there was a GI to ask for.
    studio.open(tunnels(kLamp).fog("medium"));
    const Picture plain = studio.draw(12, nullptr, false);
    for (const char* mode : {"", "none", "baked", "probe"}) {
        Studio other(project);
        Scene scene = tunnels(kLamp).fog("medium");
        other.open(*mode == '\0' ? scene : scene.gi(mode));
        CY_CHECK(other.draw(12) == plain);
        CY_CHECK(!other.frame().fog().lit_by_gi());
    }
}

CY_TEST_CASE("the grid's own changes keep the fog's history, and its coming and going end it") {
    const Project project;
    Studio studio(project);
    if (!studio.has_gpu()) {
        return;
    }
    const auto kept = [&studio] { return studio.frame().fog().history_kept(); };
    studio.open(tunnels(kLamp).fog("high"));
    const Picture never = studio.draw(kSettled);
    CY_CHECK(kept());

    studio.open(tunnels(kOut).fog("high").gi("dynamic"));
    (void)studio.draw(1);
    CY_CHECK(!kept());
    const f32 dark = left_of(studio.draw(kSettled)).red;
    studio.open(tunnels(kLamp).fog("high").gi("dynamic"));
    // A steady room: no frame of it begins again, and none is seen to differ from the last.
    Picture last = studio.draw(2U * kSettled);
    const f32 lit = left_of(last).red - dark;
    f32 unsteady = 0.0F;
    for (u32 frame = 0; frame < 16; ++frame) {
        const Picture next = studio.draw(1);
        CY_CHECK(kept());
        unsteady = std::max(unsteady, std::fabs(left_of(next).red - left_of(last).red) / lit);
        last = next;
    }

    // The lamp goes out, which makes the GI again and the grid with it: no light of the old one.
    studio.open(tunnels(kOut).fog("high").gi("dynamic"));
    const Picture put_out = studio.draw(1);
    std::printf("a steady room's fog changes by %.4f from one frame to the next\n",
                static_cast<double>(unsteady));
    CY_CHECK_LT(unsteady, 0.02F);
    CY_CHECK_NEAR(left_of(put_out).red, dark, 0.05F * lit);

    // Lit again, and the GI is taken away: its light is gone with it, in that frame.
    studio.open(tunnels(kLamp).fog("high").gi("dynamic"));
    (void)studio.draw(kSettled);
    studio.open(tunnels(kLamp).fog("high").gi("none"));
    const Picture taken = studio.draw(1, "taken-away");
    CY_CHECK(!kept());
    CY_CHECK(!studio.frame().fog().lit_by_gi());
    CY_CHECK_NEAR(left_of(taken).red, left_of(never).red, 0.02F * lit);
}

CY_TEST_CASE("the fog goes with a GI that dims, and neither trails it nor begins again") {
    const Project project;
    Studio studio(project);
    if (!studio.has_gpu()) {
        return;
    }
    const auto world = [](const char* intensity) {
        return tunnels(kLamp).fog("high").gi("dynamic").dimmed(intensity);
    };
    studio.open(world("0.2"));
    const f32 low = left_of(studio.draw(2U * kSettled)).red;
    studio.open(world("1"));
    const f32 high = left_of(studio.draw(3U * kSettled)).red;
    CY_REQUIRE(high > 1.5F * low);

    const u64 built = studio.rebuilds();
    studio.open(world("0.2"));
    f32 last = high;
    f32 largest = 0.0F;
    u32 frames = 0;
    for (; frames < 60U && last > low + (0.05F * (high - low)); ++frames) {
        const f32 now = left_of(studio.draw(1)).red;
        CY_CHECK(studio.frame().fog().history_kept());
        largest = std::max(largest, (last - now) / (high - low));
        last = now;
    }
    CY_CHECK_EQ(studio.rebuilds(), built);
    std::printf("dimmed to a fifth: %.4f to %.4f in %u frames, by %.3f of it a frame at most\n",
                static_cast<double>(high), static_cast<double>(low), frames,
                static_cast<double>(largest));
    // An eighth of it a frame, and the fog's own history behind that.
    CY_CHECK_LT(frames, 30U);
    CY_CHECK_LT(largest, 0.25F);
    // As near as two runs of the GI's own rays are to each other.
    CY_CHECK_NEAR(left_of(studio.draw(kSettled)).red, low, 0.1F * (high - low));
}
