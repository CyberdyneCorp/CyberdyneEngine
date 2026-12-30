// SPDX-License-Identifier: MIT
// The fog objects of an authored world in the frame that the viewport, Play and a packaged game
// draw. `smoke.editor_volumetric_fog`. CY_EDITOR_FOG_CAPTURE=<path> writes each picture beside it.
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
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

namespace {
using namespace cy;
namespace ser = cy::scene::serialization;
using cy::sample::editor_window::AuthoredFrame;

constexpr u32 kWidth = 640;
constexpr u32 kHeight = 360;
/// Frames drawn for a picture: the temporal resolve settles in fewer.
constexpr u32 kFrames = 12;

/// A sun from behind the camera's left shoulder, a clear sky, and a post 6, 60 and 240 m away.
constexpr const char* kScene = R"(cyworld 1
type 1 runtime "CloudVolume"
  field 1 bool "enabled" ""
  field 2 text "cover" ""
  field 3 text "quality" ""
type 2 runtime "Transform"
  field 4 quat "rotation" ""
  field 5 vec3 "translation" ""
  field 6 vec3 "scale" ""
type 3 runtime "MeshRenderer"
  field 7 text "mesh" ""
type 4 runtime "LightSource"
  field 8 int "kind" ""
  field 9 float "intensity" ""
type 5 runtime "VolumetricFog"
  field 10 bool "enabled" ""
  field 11 float "visibility_metres" ""
  field 12 float "falloff_height_metres" ""
  field 13 float "max_distance_metres" ""
  field 14 text "quality" ""
  field 21 float "noise_strength" ""
  field 22 float "noise_scale_metres" ""
type 6 runtime "FogVolume"
  field 15 text "shape" ""
  field 16 float "visibility_metres" ""
node 0 - "test" "Sky"
  component 1
    field 1 true
    field 2 "clear"
    field 3 "balanced"
node 1 - "test" "Sun"
  component 2
    field 4 -0.35 -0.25 0 0.9028
    field 5 0 0 0
    field 6 1 1 1
  component 4
    field 8 0
    field 9 100000
node 2 - "test" "Near"
  component 2
    field 4 0 0 0 1
    field 5 -1.6 0 -6
    field 6 1 6 1
  component 3
    field 7 "content/beauty/meshes/block.cyprim"
node 3 - "test" "Middle"
  component 2
    field 4 0 0 0 1
    field 5 0 0 -60
    field 6 8 60 8
  component 3
    field 7 "content/beauty/meshes/block.cyprim"
node 4 - "test" "Far"
  component 2
    field 4 0 0 0 1
    field 5 64 0 -240
    field 6 32 240 32
  component 3
    field 7 "content/beauty/meshes/block.cyprim"
)";

/// Dusk: a point lamp on the left, and on the right a spot shining straight down with a slab across
/// the left half of its cone. `casts` is the spot's own switch.
std::string dusk(const char* casts, bool fog, bool lamps = true) {
    std::string text = std::string() + R"(cyworld 1
type 2 runtime "Transform"
  field 4 quat "rotation" ""
  field 5 vec3 "translation" ""
  field 6 vec3 "scale" ""
type 3 runtime "MeshRenderer"
  field 7 text "mesh" ""
type 4 runtime "LightSource"
  field 8 int "kind" ""
  field 9 float "intensity" ""
  field 17 float "range" ""
  field 18 float "inner_cone" ""
  field 19 float "outer_cone" ""
  field 20 bool "casts_shadow" ""
type 5 runtime "VolumetricFog"
  field 10 bool "enabled" ""
  field 11 float "visibility_metres" ""
  field 12 float "falloff_height_metres" ""
  field 13 float "max_distance_metres" ""
  field 14 text "quality" ""
node 0 - "test" "Ground"
  component 2
    field 4 0 0 0 1
    field 5 0 -1 -12
    field 6 60 1 60
  component 3
    field 7 "content/beauty/meshes/block.cyprim"
node 1 - "test" "Point"
  component 2
    field 4 0 0 0 1
    field 5 -4 3 -12
    field 6 1 1 1
  component 4
    field 8 1
    field 9 )" + std::string(lamps ? "1500000" : "0") +
                       R"(
    field 17 12
    field 20 false
node 2 - "test" "Spot"
  component 2
    field 4 -0.7071068 0 0 0.7071068
    field 5 4 6 -12
    field 6 1 1 1
  component 4
    field 8 2
    field 9 )" + std::string(lamps ? "30000000" : "0") +
                       R"(
    field 17 14
    field 18 0.35
    field 19 0.42
    field 20 )";
    text += std::string(casts) + "\n";
    // Its left half is behind the slab from the slab down.
    text += std::string(
                "node 3 - \"test\" \"Slab\"\n  component 2\n    field 4 0 0 0 1\n    field 5 ") +
            "1.6 4 -12\n    field 6 3 0.1 3\n  component 3\n    field 7 "
            "\"content/beauty/meshes/block.cyprim\"\n";
    text += std::string("node 4 - \"test\" \"Fog\"\n  component 5\n    field 10 ") +
            (fog ? "true" : "false") +
            "\n    field 11 150\n    field 12 40\n    field 13 80\n    field 14 \"high\"\n";
    return text;
}

std::string haze(const char* enabled, const char* quality = "medium") {
    return std::string("node 5 - \"test\" \"Fog\"\n  component 5\n    field 10 ") + enabled +
           "\n    field 11 200\n    field 12 30\n    field 13 600\n    field 14 \"" + quality +
           "\"\n";
}

/// The haze gathered into banks.
std::string banks(const char* strength) {
    return haze("true") + "    field 21 " + strength + "\n    field 22 15\n";
}

/// A ball of mist two metres across, `ordinal` nodes after the scene's.
std::string mist(const char* at, u32 ordinal = 0) {
    return "node " + std::to_string(5 + ordinal) +
           " - \"test\" \"Mist\"\n  component 2\n    field 4 0 0 0 1\n    field 5 " + at +
           "\n    field 6 2 2 2\n  component 6\n    field 15 \"sphere\"\n    field 16 3\n";
}

void count_errors(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "fog viewport: %s\n", message);
    }
}

/// `world` with an exposure of its own.
std::string exposed(std::string world, const char* mode, f32 ev100) {
    const usize nodes = world.find("node 0 ");
    CY_REQUIRE(nodes != std::string::npos);
    world.insert(nodes,
                 "type 9 runtime \"Exposure\"\n  field 40 text \"mode\" \"\"\n"
                 "  field 41 float \"ev100\" \"\"\n");
    u32 count = 0;
    for (usize at = world.find("\nnode "); at != std::string::npos;
         at = world.find("\nnode ", at + 1)) {
        ++count;
    }
    return world + "node " + std::to_string(count) +
           " - \"test\" \"Exposure\"\n  component 9\n    field 40 \"" + mode + "\"\n    field 41 " +
           std::to_string(ev100) + "\n";
}

using Picture = std::vector<u32>;

f32 luma(u32 texel) {
    return (0.2126F * static_cast<f32>(texel & 0xFFU)) +
           (0.7152F * static_cast<f32>((texel >> 8U) & 0xFFU)) +
           (0.0722F * static_cast<f32>((texel >> 16U) & 0xFFU));
}

/// The mean luma of the 8x8 pixels about (x, y).
f32 patch(const Picture& picture, u32 x, u32 y) {
    f32 sum = 0.0F;
    for (u32 row = y - 4; row < y + 4; ++row) {
        for (u32 column = x - 4; column < x + 4; ++column) {
            sum += luma(picture[(static_cast<usize>(row) * kWidth) + column]);
        }
    }
    return sum / 64.0F;
}

u32 differing(const Picture& a, const Picture& b) {
    u32 count = 0;
    for (usize index = 0; index < a.size(); ++index) {
        count += a[index] != b[index] ? 1U : 0U;
    }
    return count;
}

void keep(const Picture& picture, const char* name) {
    const char* const output = std::getenv("CY_EDITOR_FOG_CAPTURE");
    if (output == nullptr) {
        return;
    }
    cy::render_test::Image image(system_allocator(MemoryDomain::Gpu));
    image.width = kWidth;
    image.height = kHeight;
    CY_REQUIRE(image.texels.append({picture.data(), picture.size()}).has_value());
    const std::string file = std::string(output) + "-" + name + ".png";
    CY_CHECK(cy::render_test::write_png(file.c_str(), image).has_value());
}

/// The engine's own component types, which a world is resolved against to be placed.
struct EngineTypes {
    EngineTypes() : schema(system_allocator(MemoryDomain::Gpu)) {
        CY_REQUIRE(reflect::register_scene_types(types).has_value());
        CY_REQUIRE(ser::build_authoring_schema(types, schema).has_value());
    }
    reflect::TypeRegistry types;
    ser::AuthoringSchema schema;
};

/// A device and a frame on it. A device has one frame: its texture table takes one sampler.
class Studio {
public:
    Studio() : allocator_(system_allocator(MemoryDomain::Gpu)) {
#if defined(CY_RENDERER_METAL)
        (void)rhi::metal::register_metal_backend();
        constexpr auto backend = rhi::metal::kMetalBackendName;
#else
        (void)rhi::vulkan::register_vulkan_backend();
        constexpr auto backend = "vulkan";
#endif
        rhi::DeviceDescription description;
        description.application_name = "volumetric fog editor smoke";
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
        CY_REQUIRE(frame_->initialize(kWidth, kHeight, CY_TEST_PROJECT).has_value());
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

    [[nodiscard]] bool has_gpu() const noexcept { return frame_ != nullptr; }
    [[nodiscard]] const AuthoredFrame& frame() const noexcept { return *frame_; }

    /// The scene with `fog` in it. Empty without a device, or when a frame of it failed. `from` is
    /// the time of the first of its frames.
    [[nodiscard]] Picture draw(const std::string& fog, const char* name = nullptr,
                               f32 from = 0.0F) {
        from_ = from;
        return draw_world(std::string(kScene) + fog, name);
    }
    /// A whole world of its own.
    [[nodiscard]] Picture draw_world(const std::string& text, const char* name = nullptr) {
        if (frame_ == nullptr) {
            return {};
        }
        for (u32 index = 0; index < kFrames; ++index) {
            step(text, 0.0F, from_ + (static_cast<f32>(index) / 60.0F));
        }
        return taken(name);
    }
    /// One frame of `text`, the camera turned by so many degrees to the right.
    void step(const std::string& text, f32 turned, f32 seconds = 0.0F) {
        ser::World world(allocator_);
        CY_REQUIRE(ser::read_world(text, "fog.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, engine_.schema).has_value());
        const f32 angle = turned * (std::numbers::pi_v<f32> / 180.0F);
        cy::sample::first_light::Camera camera;
        camera.position[1] = 2.0;
        camera.forward = normalize(Vec3{std::sin(angle), 0.12F, -std::cos(angle)});
        camera.up = {0.0F, 1.0F, 0.0F};
        camera.fov_y_radians = 0.9F;
        const Status drawn = frame_->render(world, camera, false, nullptr, seconds);
        if (!drawn) {
            std::fprintf(stderr, "%s\n", drawn.error().message);
        }
        CY_REQUIRE(drawn.has_value());
    }
    /// The last frame's picture.
    [[nodiscard]] Picture taken(const char* name = nullptr) {
        const auto pixels = frame_->pixels();
        CY_REQUIRE_EQ(pixels.size(), static_cast<usize>(kWidth) * kHeight);
        Picture picture(pixels.begin(), pixels.end());
        if (name != nullptr) {
            keep(picture, name);
        }
        return picture;
    }

private:
    Allocator& allocator_;
    EngineTypes engine_;
    rhi::Device* device_ = nullptr;
    std::unique_ptr<AuthoredFrame> frame_;
    u32 errors_ = 0;
    f32 from_ = 0.0F;
};

/// The share of the 16x4 blocks in rows 8 to 56, all sky, that are one colour from side to side.
f32 flat_share(const Picture& picture) {
    u32 flat = 0;
    u32 blocks = 0;
    for (u32 row = 8; row < 56; row += 4) {
        for (u32 column = 16; column + 32 <= kWidth; column += 16) {
            const u32 first = picture[(static_cast<usize>(row) * kWidth) + column];
            bool same = true;
            for (u32 texel = 0; texel < 64; ++texel) {
                const usize at =
                    (static_cast<usize>(row + (texel / 16)) * kWidth) + column + (texel % 16);
                same = same && picture[at] == first;
            }
            flat += same ? 1U : 0U;
            ++blocks;
        }
    }
    return static_cast<f32>(flat) / static_cast<f32>(blocks);
}

/// The dusk world with its point lamp at `x`. It reaches five metres, so not into the spot's cone.
std::string dusk_with_lamp_at(f32 x) {
    std::string text = dusk("true", true);
    const auto set = [&text](const std::string& from, const std::string& to) {
        const usize at = text.find(from);
        CY_REQUIRE(at != std::string::npos);
        text.replace(at, from.size(), to);
    };
    set("field 5 -4 3 -12", "field 5 " + std::to_string(x) + " 3 -12");
    set("field 17 12", "field 17 5");
    return text;
}

/// A part of the picture with the sky behind it, in blocks of four pixels.
struct Region {
    u32 left;
    u32 top;
    u32 columns;
    u32 rows;
};
/// The first metre and a half of the spot's cone, down to the slab, and the point lamp's glow.
constexpr Region kTip{380, 88, 30, 17};
constexpr Region kGlow{132, 148, 30, 17};

std::vector<f32> blocks(const Picture& picture, const Region& region) {
    std::vector<f32> out;
    for (u32 row = 0; row < region.rows; ++row) {
        for (u32 column = 0; column < region.columns; ++column) {
            f32 sum = 0.0F;
            for (u32 texel = 0; texel < 16; ++texel) {
                const usize y = region.top + (row * 4) + (texel / 4);
                const usize x = region.left + (column * 4) + (texel % 4);
                sum += luma(picture[(y * kWidth) + x]);
            }
            out.push_back(sum / 16.0F);
        }
    }
    return out;
}

f32 brightest(const std::vector<f32>& values) {
    return *std::ranges::max_element(values);
}

/// Root mean square, over the brightest of `truth`.
f32 off(const std::vector<f32>& values, const std::vector<f32>& truth) {
    f32 sum = 0.0F;
    for (usize index = 0; index < values.size(); ++index) {
        const f32 difference = values[index] - truth[index];
        sum += difference * difference;
    }
    return std::sqrt(sum / static_cast<f32>(values.size())) / brightest(truth);
}

/// The brightest, or darkest, of the nine blocks about each.
std::vector<f32> spread(const std::vector<f32>& values, const Region& region, bool bright) {
    std::vector<f32> out = values;
    for (u32 index = 0; index < values.size(); ++index) {
        const u32 x = index % region.columns;
        const u32 y = index / region.columns;
        for (u32 row = std::max(y, 1U) - 1U; row <= std::min(y + 1U, region.rows - 1U); ++row) {
            for (u32 column = std::max(x, 1U) - 1U; column <= std::min(x + 1U, region.columns - 1U);
                 ++column) {
                const f32 value = values[(static_cast<usize>(row) * region.columns) + column];
                out[index] = bright ? std::max(out[index], value) : std::min(out[index], value);
            }
        }
    }
    return out;
}

/// A moment as a frame with no past draws it, and as one that has seen nothing else for long does.
struct Pictures {
    Picture alone;
    Picture settled;
};

Pictures pictures_of(const std::string& world, f32 turned) {
    Pictures out;
    Studio studio;
    studio.step(world, turned);
    CY_CHECK(!studio.frame().fog().history_kept());
    out.alone = studio.taken();
    for (u32 index = 0; index < 63; ++index) {
        studio.step(world, turned);
    }
    CY_CHECK(studio.frame().fog().history_kept());
    out.settled = studio.taken();
    return out;
}

/// The most a block changes from one frame to the next, over the brightest.
f32 step_between(const Picture& last, const Picture& next, const Region& region) {
    const std::vector<f32> a = blocks(last, region);
    const std::vector<f32> b = blocks(next, region);
    f32 most = 0.0F;
    for (usize block = 0; block < a.size(); ++block) {
        most = std::max(most, std::fabs(a[block] - b[block]));
    }
    return most / brightest(b);
}

/// The furthest `picture` is outside what those two are within a block of there, over the
/// brightest: light that was left where a lamp was, or a shadow.
f32 astray(const Picture& picture, const Pictures& now, const Region& region) {
    const std::vector<f32> values = blocks(picture, region);
    const std::vector<f32> alone = blocks(now.alone, region);
    const std::vector<f32> settled = blocks(now.settled, region);
    const std::vector<f32> high[] = {spread(alone, region, true), spread(settled, region, true)};
    const std::vector<f32> low[] = {spread(alone, region, false), spread(settled, region, false)};
    f32 most = 0.0F;
    for (usize index = 0; index < values.size(); ++index) {
        most = std::max({most, values[index] - std::max(high[0][index], high[1][index]),
                         std::min(low[0][index], low[1][index]) - values[index]});
    }
    return most / brightest(settled);
}

}  // namespace

CY_TEST_CASE("fog that is off is the frame without fog, byte for byte") {
    const Picture clear = Studio().draw("", "clear");
    if (clear.empty()) {
        return;
    }
    Studio studio;
    CY_CHECK_EQ(differing(clear, studio.draw(haze("false") + mist("0 2 -4", 1))), 0U);
    CY_CHECK(!studio.frame().fog().active());
    CY_CHECK(differing(clear, studio.draw(haze("true"))) > kWidth * kHeight / 3);
    CY_CHECK(studio.frame().fog().active());
    (void)studio.draw("");
    CY_CHECK(!studio.frame().fog().active());
}

CY_TEST_CASE("a haze takes the far post into the horizon and leaves the near one") {
    Studio studio;
    const Picture clear = studio.draw("");
    if (clear.empty()) {
        return;
    }
    const Picture hazy = studio.draw(haze("true"), "haze");
    // Each post against the sky beside it, at the same height.
    struct Post {
        u32 on;
        u32 beside;
        u32 row;
    };
    const auto contrast = [](const Picture& picture, const Post& post) {
        return std::fabs(patch(picture, post.on, post.row) - patch(picture, post.beside, post.row));
    };
    constexpr Post kNear{200, 80, 200};
    constexpr Post kFar{425, 560, 200};
    const f32 near_kept = contrast(hazy, kNear) / contrast(clear, kNear);
    const f32 far_kept = contrast(hazy, kFar) / contrast(clear, kFar);
    std::printf("contrast kept: near %.3f, far %.3f\n", static_cast<double>(near_kept),
                static_cast<double>(far_kept));
    CY_CHECK(contrast(clear, kNear) > 20.0F);
    CY_CHECK(contrast(clear, kFar) > 20.0F);
    CY_CHECK(near_kept > 0.5F);
    CY_CHECK(far_kept < 0.15F);
    // The sky is behind the haze too. It is the haze's own colour at the horizon, so look higher.
    const f32 sky = std::fabs(patch(hazy, 40, 12) - patch(clear, 40, 12));
    std::printf("sky changed by %.1f levels\n", static_cast<double>(sky));
    CY_CHECK(sky > 5.0F);
}

CY_TEST_CASE("a local volume is where its object is, and nowhere else") {
    // A frame of its own for each, so that all of them are jittered alike.
    const Picture clear = Studio().draw("");
    if (clear.empty()) {
        return;
    }
    const Picture left = Studio().draw(mist("-5.5 3 -8"), "mist-left");
    const Picture right = Studio().draw(mist("5.5 3 -8"), "mist-right");
    const auto changed = [&clear](const Picture& picture, u32 from, u32 to) {
        u32 count = 0;
        for (u32 row = 0; row < kHeight; ++row) {
            for (u32 column = from; column < to; ++column) {
                const usize at = (static_cast<usize>(row) * kWidth) + column;
                count += std::fabs(luma(picture[at]) - luma(clear[at])) > 3.0F ? 1U : 0U;
            }
        }
        return count;
    };
    CY_CHECK(changed(left, 0, kWidth / 2) > 500U);
    CY_CHECK(changed(left, kWidth / 2, kWidth) < 50U);
    CY_CHECK(changed(right, 0, kWidth / 2) < 50U);
    CY_CHECK(changed(right, kWidth / 2, kWidth) > 500U);
}

CY_TEST_CASE("every quality is the same fog") {
    Studio studio;
    const Picture reference = studio.draw(haze("true", "ultra"), "ultra");
    if (reference.empty()) {
        return;
    }
    for (const char* const quality : {"low", "medium", "high", "ultra"}) {
        const Picture picture = studio.draw(haze("true", quality));
        f32 worst = 0.0F;
        for (u32 row = 20; row + 20 < kHeight; row += 20) {
            for (u32 column = 20; column + 20 < kWidth; column += 20) {
                worst = std::max(
                    worst, std::fabs(patch(picture, column, row) - patch(reference, column, row)));
            }
        }
        std::printf("%s: %.3f ms on the device, worst patch %.2f levels from ultra\n", quality,
                    studio.frame().fog().device_ms(), static_cast<double>(worst));
        CY_CHECK(worst < 4.0F);
    }
}

CY_TEST_CASE("a point lamp glows in the fog and a spot's cone has the shadow of what is in it") {
    // A frame of its own for each, so that all of them are jittered alike.
    const Picture dark = Studio().draw_world(dusk("true", true, false));
    if (dark.empty()) {
        return;
    }
    (void)Studio().draw_world(dusk("true", false), "dusk-clear");
    const Picture through = Studio().draw_world(dusk("false", true), "dusk-unshadowed");
    Studio studio;
    const Picture shaded = studio.draw_world(dusk("true", true), "dusk");
    std::printf("two lamps: march %.3f ms, spot shadow maps %.3f ms on the device\n",
                studio.frame().fog().device_ms(), studio.frame().spot_shadow_device_ms());
    // Under the slab, half way down to the ground: behind it, and in the light that passes it.
    const auto added = [&dark](const Picture& picture, u32 x, u32 y) {
        return patch(picture, x, y) - patch(dark, x, y);
    };
    const f32 behind = added(shaded, 420, 215);
    const f32 beside = added(shaded, 460, 215);
    std::printf("the cone adds %.1f levels behind the slab, %.1f beside it; unshadowed %.1f %.1f\n",
                static_cast<double>(behind), static_cast<double>(beside),
                static_cast<double>(added(through, 420, 215)),
                static_cast<double>(added(through, 460, 215)));
    CY_CHECK(added(through, 420, 215) > 6.0F);
    CY_CHECK(beside > 6.0F);
    CY_CHECK(behind < 1.0F);
    // The point's glow falls off from it on every side, and does not need a surface behind it.
    std::printf("the glow: %.1f at the lamp, %.1f beside it\n",
                static_cast<double>(added(shaded, 196, 193)),
                static_cast<double>(added(shaded, 230, 193)));
    CY_CHECK(added(shaded, 196, 193) > 20.0F);
    CY_CHECK(added(shaded, 230, 193) > 1.0F);
    CY_CHECK(added(shaded, 230, 193) < added(shaded, 196, 193) * 0.4F);
}

CY_TEST_CASE("a foggy sky has no bands: no step of it is a line one can follow") {
    // A dark one, where a step of eight bits is tens of rows wide.
    const Picture sky = Studio().draw_world(dusk("true", true, false), "dusk-sky");
    if (sky.empty()) {
        return;
    }
    const f32 flat = flat_share(sky);
    // Another pass resolves a frame whose exposure is metered.
    const Picture metered = Studio().draw_world(
        exposed(dusk("true", true, false), "automatic", 15.74F), "dusk-metered");
    const f32 flat_metered = flat_share(metered);
    std::printf("%.3f of the foggy sky is flat, %.3f with a metered exposure\n",
                static_cast<double>(flat), static_cast<double>(flat_metered));
    CY_CHECK(flat < 0.1F);
    CY_CHECK(flat_metered < 0.1F);
}

CY_TEST_CASE("mist drifts with the frame's time, and at a given time is the same picture") {
    const Picture even = Studio().draw(haze("true"));
    if (even.empty()) {
        return;
    }
    // Without strength there is no mist, whatever else the object says.
    CY_CHECK_EQ(differing(even, Studio().draw(banks("0"))), 0U);
    const Picture mist = Studio().draw(banks("1"), "mist-0s");
    CY_CHECK(differing(even, mist) > kWidth * kHeight / 3);
    CY_CHECK_EQ(differing(mist, Studio().draw(banks("1"))), 0U);
    // Four seconds on the wind has carried it twelve metres, most of a bank.
    const Picture later = Studio().draw(banks("1"), "mist-4s", 4.0F);
    u32 moved = 0;
    for (u32 row = 20; row + 20 < kHeight; row += 20) {
        for (u32 column = 20; column + 20 < kWidth; column += 20) {
            moved +=
                std::fabs(patch(mist, column, row) - patch(later, column, row)) > 1.0F ? 1U : 0U;
        }
    }
    std::printf("%u patches of the mist moved\n", moved);
    CY_CHECK(moved > 50U);
    CY_CHECK_EQ(differing(even, Studio().draw(haze("true"), nullptr, 4.0F)), 0U);
}

CY_TEST_CASE("a camera that turns keeps the fog's history, and stops without a jump") {
    const std::string world = dusk("true", true);
    // How well one frame alone does depends on where its froxels fall, so over the last few poses.
    constexpr u32 kPoses = 5;
    // A slow look round at sixty frames a second, and a quick one: so many frames away and back
    // again, twice.
    struct Look {
        f32 degrees;
        u32 away;
    };
    for (const Look look : {Look{1.0F, 10U}, Look{3.0F, 5U}}) {
        Studio studio;
        if (!studio.has_gpu()) {
            return;
        }
        for (u32 index = 0; index < 24; ++index) {
            studio.step(world, 0.0F);
        }
        const u32 count = look.away * 4U;
        f32 alone = 0.0F;
        f32 with = 0.0F;
        f32 share = 0.0F;
        for (u32 index = 1; index <= count; ++index) {
            const u32 phase = index % (2U * look.away);
            const u32 steps = std::min(phase, (2U * look.away) - phase);
            const f32 turned = -static_cast<f32>(steps) * look.degrees;
            studio.step(world, turned);
            CY_CHECK(studio.frame().fog().history_kept());
            if (index + kPoses <= count) {
                continue;
            }
            const Picture seen = studio.taken(index == count ? "turned" : nullptr);
            const Pictures now = pictures_of(world, turned);
            const std::vector<f32> truth = blocks(now.settled, kTip);
            alone += off(blocks(now.alone, kTip), truth) / static_cast<f32>(kPoses);
            with += off(blocks(seen, kTip), truth) / static_cast<f32>(kPoses);
            share = std::max({share, astray(seen, now, kTip), astray(seen, now, kGlow)});
        }
        // Then it stands: each frame is all but the last one, from the first.
        Picture last = studio.taken();
        f32 jump = 0.0F;
        for (u32 index = 0; index < 24; ++index) {
            studio.step(world, 0.0F);
            Picture next = studio.taken();
            jump =
                std::max({jump, step_between(last, next, kTip), step_between(last, next, kGlow)});
            last = std::move(next);
        }
        std::printf(
            "turning by %.0f degrees a frame: the tip is %.4f off alone, %.4f with the history; "
            "%.4f astray at worst; %.4f from one frame to the next at most on stopping\n",
            static_cast<double>(look.degrees), static_cast<double>(alone),
            static_cast<double>(with), static_cast<double>(share), static_cast<double>(jump));
        CY_CHECK(with < alone);
        // 0.0094 on an RTX 5060 and 0.0104 on CI's Mac. A mean that is not held to its ceiling, so
        // that light creeps into the shadow, is 0.0175 and more astray.
        CY_CHECK(share < 0.0125F);
        CY_CHECK(jump < 0.03F);
        // And one frame alone finds the tip of a cone narrower than its froxels.
        CY_CHECK(alone < 0.015F);
    }
}

CY_TEST_CASE("a lamp that moves leaves the rest of the fog its history, and nothing behind it") {
    Studio studio;
    if (!studio.has_gpu()) {
        return;
    }
    // Three metres a second.
    constexpr f32 kStep = 0.05F;
    f32 x = -4.0F - (24.0F * kStep);
    for (u32 index = 0; index < 24; ++index) {
        studio.step(dusk_with_lamp_at(x), 0.0F);
    }
    for (u32 index = 0; index < 24; ++index) {
        x += kStep;
        studio.step(dusk_with_lamp_at(x), 0.0F);
        CY_CHECK(studio.frame().fog().history_kept());
    }
    const Picture moved = studio.taken("lamp-moved");
    const Pictures now = pictures_of(dusk_with_lamp_at(x), 0.0F);
    const std::vector<f32> truth = blocks(now.settled, kTip);
    const f32 alone = off(blocks(now.alone, kTip), truth);
    const f32 with = off(blocks(moved, kTip), truth);
    std::printf("beside a moving lamp the spot's tip is %.4f off alone, %.4f with the history\n",
                static_cast<double>(alone), static_cast<double>(with));
    CY_CHECK(with < alone);
    for (const Region& region : {kTip, kGlow}) {
        const f32 share = astray(moved, now, region);
        std::printf("  %.4f astray at worst\n", static_cast<double>(share));
        CY_CHECK(share < 0.03F);
    }
}

CY_TEST_CASE("an exposure that changes every frame leaves the fog its history") {
    // At a night's exposure, with lamps as bright as real ones.
    std::string world = dusk("true", true);
    for (const char* const lamp : {"field 9 1500000", "field 9 30000000"}) {
        const usize at = world.find(lamp);
        CY_REQUIRE(at != std::string::npos);
        world.replace(at, std::strlen(lamp),
                      std::strcmp(lamp, "field 9 1500000") == 0 ? "field 9 600" : "field 9 9000");
    }
    for (const char* const mode : {"manual", "automatic"}) {
        Studio studio;
        if (!studio.has_gpu()) {
            return;
        }
        const auto frame_at = [&](u32 index, f32 ev100) {
            studio.step(exposed(world, mode, ev100), 0.0F, static_cast<f32>(index) / 60.0F);
        };
        for (u32 index = 0; index < 48; ++index) {
            // Three stops up and down, in steps of an eighth.
            const u32 phase = index % 48U;
            frame_at(index, 2.2F + (0.125F * static_cast<f32>(std::min(phase, 48U - phase))));
            CY_CHECK_EQ(studio.frame().fog().history_kept(), index > 0U);
        }
        frame_at(48, 3.7F);
        const Picture changing = studio.taken(mode);
        // The same moment, after as long at one exposure.
        Studio steady;
        for (u32 index = 0; index <= 48; ++index) {
            steady.step(exposed(world, mode, 3.7F), 0.0F, static_cast<f32>(index) / 60.0F);
        }
        const std::vector<f32> truth = blocks(steady.taken(), kTip);
        const f32 share = off(blocks(changing, kTip), truth);
        std::printf("%s exposure, changing: the tip is %.4f off; the brightest is %.0f\n", mode,
                    static_cast<double>(share), static_cast<double>(brightest(truth)));
        CY_CHECK(brightest(truth) > 40.0F);
        if (std::strcmp(mode, "manual") == 0) {
            CY_CHECK(share < 0.001F);
        }
    }
}
