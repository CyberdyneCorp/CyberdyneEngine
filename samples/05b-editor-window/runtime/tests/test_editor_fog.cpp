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
#include <memory>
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

std::string haze(const char* enabled, const char* quality = "medium") {
    return std::string("node 5 - \"test\" \"Fog\"\n  component 5\n    field 10 ") + enabled +
           "\n    field 11 200\n    field 12 30\n    field 13 600\n    field 14 \"" + quality +
           "\"\n";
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

    [[nodiscard]] const AuthoredFrame& frame() const noexcept { return *frame_; }

    /// The scene with `fog` in it. Empty without a device, or when a frame of it failed.
    [[nodiscard]] Picture draw(const std::string& fog, const char* name = nullptr) {
        if (frame_ == nullptr || !draw_frames(fog)) {
            return {};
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
    [[nodiscard]] bool draw_frames(const std::string& fog) {
        ser::World world(allocator_);
        CY_REQUIRE(ser::read_world(std::string(kScene) + fog, "fog.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, engine_.schema).has_value());
        cy::sample::first_light::Camera camera;
        camera.position[1] = 2.0;
        camera.forward = normalize(Vec3{0.0F, 0.12F, -1.0F});
        camera.up = {0.0F, 1.0F, 0.0F};
        camera.fov_y_radians = 0.9F;
        for (u32 index = 0; index < kFrames; ++index) {
            const Status drawn =
                frame_->render(world, camera, false, nullptr, static_cast<f32>(index) / 60.0F);
            CY_REQUIRE(drawn.has_value());
            if (!drawn) {
                std::fprintf(stderr, "%s\n", drawn.error().message);
                return false;
            }
        }
        return true;
    }

    Allocator& allocator_;
    EngineTypes engine_;
    rhi::Device* device_ = nullptr;
    std::unique_ptr<AuthoredFrame> frame_;
    u32 errors_ = 0;
};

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
    // The sky is behind the haze as the posts are: much of it at the horizon, little overhead.
    const f32 low = std::fabs(patch(hazy, 40, 220) - patch(clear, 40, 220));
    const f32 high = std::fabs(patch(hazy, 40, 12) - patch(clear, 40, 12));
    std::printf("sky changed: low %.1f, high %.1f\n", static_cast<double>(low),
                static_cast<double>(high));
    CY_CHECK(low > high);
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
    CY_CHECK(changed(left, 0, kWidth / 2) > 1500U);
    CY_CHECK(changed(left, kWidth / 2, kWidth) < 50U);
    CY_CHECK(changed(right, 0, kWidth / 2) < 50U);
    CY_CHECK(changed(right, kWidth / 2, kWidth) > 1500U);
}

CY_TEST_CASE("every quality is the same fog") {
    Studio studio;
    const Picture reference = studio.draw(haze("true", "ultra"), "ultra");
    if (reference.empty()) {
        return;
    }
    for (const char* const quality : {"low", "medium", "high"}) {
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
