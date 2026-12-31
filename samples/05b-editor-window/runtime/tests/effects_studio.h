// SPDX-License-Identifier: MIT
#pragma once
// A world written an object at a time, and the authored frame that draws it: for the cases of
// `smoke.editor_effects`, one file for each effect of samples/effects.
//
// CY_EFFECT_SHOTS=<directory> keeps every picture that has a name.
#include "authored_frame.h"
#include "authored_gi_world.h"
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
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

namespace cy::effects_test {

namespace ser = cy::scene::serialization;
using cy::sample::editor_window::AuthoredFrame;
using cy::sample::editor_window::AuthoredGiWorld;
using cy::sample::first_light::Camera;
using Picture = std::vector<u32>;

/// `block.cyprim`: its sides and height, standing on its origin.
inline constexpr f32 kBlockSide = 1.7F;
inline constexpr f32 kBlockHeight = 0.95F;
inline constexpr const char* kBlock = "content/beauty/meshes/block.cyprim";

inline Allocator& allocator() {
    return system_allocator(MemoryDomain::Gpu);
}

inline std::string number(f32 value) {
    char text[32];
    (void)std::snprintf(text, sizeof(text), "%.9g", static_cast<double>(value));
    return text;
}
inline std::string three(Vec3 value) {
    return number(value.x) + " " + number(value.y) + " " + number(value.z);
}
inline std::string four(Quat value) {
    return number(value.x) + " " + number(value.y) + " " + number(value.z) + " " + number(value.w);
}
inline std::string quoted(const std::string& text) {
    return "\"" + text + "\"";
}

/// One field of a component: its type and value as a world file writes them.
struct Field {
    const char* type;
    const char* name;
    std::string value;
};

/// A world's text. Every component is a type of its own, which the format allows.
class Scene {
public:
    /// Begin an object; the components that follow are its.
    Scene& object(const char* name = "Object") {
        nodes_ += "node " + std::to_string(node_count_++) + " - \"test\" " + quoted(name) + "\n";
        return *this;
    }
    Scene& with(const char* component, std::initializer_list<Field> fields) {
        const u32 type = type_of(component, fields);
        nodes_ += "  component " + std::to_string(type) + "\n";
        u32 field = types_[type - 1U].first_field;
        for (const Field& each : fields) {
            nodes_ += "    field " + std::to_string(field++) + " " + each.value + "\n";
        }
        return *this;
    }
    Scene& at(Vec3 place, Vec3 scale = Vec3{1.0F, 1.0F, 1.0F},
              Quat turn = Quat{0.0F, 0.0F, 0.0F, 1.0F}) {
        return with("Transform", {{"quat", "rotation", four(turn)},
                                  {"vec3", "translation", three(place)},
                                  {"vec3", "scale", three(scale)}});
    }
    /// A box about its middle, `size` metres long each way.
    Scene& box(Vec3 middle, Vec3 size, Quat turn = Quat{0.0F, 0.0F, 0.0F, 1.0F}) {
        const Vec3 base = middle - turn * Vec3{0.0F, size.y * 0.5F, 0.0F};
        return object("Box")
            .at(base, Vec3{size.x / kBlockSide, size.y / kBlockHeight, size.z / kBlockSide}, turn)
            .with("MeshRenderer", {{"text", "mesh", quoted(kBlock)}});
    }
    /// The way its light goes.
    Scene& sun(Vec3 way, f32 lux, bool shadow = true) {
        return object("Sun")
            .at(Vec3{}, Vec3{1.0F, 1.0F, 1.0F},
                Quat::look_rotation(normalize(way), Vec3{0.0F, 1.0F, 0.0F}))
            .with("LightSource", {{"int", "kind", "0"},
                                  {"float", "intensity", number(lux)},
                                  {"bool", "casts_shadow", shadow ? "true" : "false"}});
    }
    [[nodiscard]] std::string text() const {
        std::string out = "cyworld 1\n";
        for (usize index = 0; index < types_.size(); ++index) {
            out += "type " + std::to_string(index + 1U) + " runtime " + quoted(types_[index].name) +
                   "\n" + types_[index].fields;
        }
        return out + nodes_;
    }

private:
    struct Type {
        std::string name;
        std::string fields;
        std::string shape;
        u32 first_field = 0;
    };
    /// The number of a component of these fields, declared the first time it is used.
    u32 type_of(const char* component, std::initializer_list<Field> fields) {
        std::string shape = component;
        for (const Field& each : fields) {
            shape += std::string(" ") + each.name;
        }
        for (usize index = 0; index < types_.size(); ++index) {
            if (types_[index].shape == shape) {
                return static_cast<u32>(index) + 1U;
            }
            CY_REQUIRE(types_[index].name != component);
        }
        Type type;
        type.name = component;
        type.shape = shape;
        type.first_field = next_field_;
        for (const Field& each : fields) {
            type.fields += "  field " + std::to_string(next_field_++) + " " + each.type + " " +
                           quoted(each.name) + " \"\"\n";
        }
        types_.push_back(type);
        return static_cast<u32>(types_.size());
    }

    std::vector<Type> types_;
    std::string nodes_;
    u32 node_count_ = 0;
    u32 next_field_ = 1;
};

struct Extent {
    u32 width = 640;
    u32 height = 360;
};

inline Vec3 eye_of(const Camera& camera) {
    return Vec3{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                static_cast<f32>(camera.position[2])};
}

inline Camera look(Vec3 eye, Vec3 at, f32 fov = 0.9F) {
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

/// The brightness of a texel, in levels of 255.
inline f32 level(u32 texel) {
    return (0.2126F * static_cast<f32>(texel & 0xFFU)) +
           (0.7152F * static_cast<f32>((texel >> 8U) & 0xFFU)) +
           (0.0722F * static_cast<f32>((texel >> 16U) & 0xFFU));
}

/// Where on the picture a place is, pixels from its corner.
inline Vec2 seen_at(const Camera& camera, Vec3 place, const Extent& extent = {}) {
    const Vec3 right = normalize(cross(camera.forward, camera.up));
    const Vec3 up = cross(right, camera.forward);
    const Vec3 from = place - eye_of(camera);
    const f32 half = static_cast<f32>(extent.height) * 0.5F;
    const f32 scale = half / (std::tan(camera.fov_y_radians * 0.5F) * dot(from, camera.forward));
    return {(static_cast<f32>(extent.width) * 0.5F) + (dot(from, right) * scale),
            half - (dot(from, up) * scale)};
}

/// The mean level of the three by three pixels about a place.
inline f32 level_at(const Picture& picture, const Camera& camera, Vec3 place,
                    const Extent& extent = {}) {
    const Vec2 spot = seen_at(camera, place, extent);
    CY_REQUIRE((spot.x > 2.0F && spot.y > 2.0F && spot.x < static_cast<f32>(extent.width) - 2.0F &&
                spot.y < static_cast<f32>(extent.height) - 2.0F));
    const auto column = static_cast<usize>(spot.x);
    const auto row = static_cast<usize>(spot.y);
    f32 total = 0.0F;
    for (usize y = row - 1U; y <= row + 1U; ++y) {
        for (usize x = column - 1U; x <= column + 1U; ++x) {
            total += level(picture[(y * extent.width) + x]);
        }
    }
    return total / 9.0F;
}

/// The largest change of a channel between two pictures.
inline u32 worst_difference(const Picture& a, const Picture& b) {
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

inline void count_errors(rhi::ValidationSeverity severity, const char* message,
                         void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "effects: %s\n", message);
    }
}

/// A device and a frame on it.
class Studio {
public:
    explicit Studio(bool temporal = false, Extent extent = {},
                    std::string project = CY_TEST_PROJECT, bool motion = false)
        : extent_(extent), project_(std::move(project)), schema_(allocator()) {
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
        description.application_name = "the effects of an authored world";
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
        CY_REQUIRE(
            frame_->initialize(extent.width, extent.height, project_.c_str(), temporal, motion)
                .has_value());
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

    [[nodiscard]] bool usable() const noexcept { return frame_ != nullptr; }
    [[nodiscard]] AuthoredFrame& frame() noexcept { return *frame_; }
    [[nodiscard]] const Extent& extent() const noexcept { return extent_; }

    /// Light the pictures of `world` by its global illumination from here on, where the device can.
    /// The world is to be there until the next call, or as long as this is.
    [[nodiscard]] bool light_by_gi(const ser::World* world) {
        if (!frame_->global_illumination_supported()) {
            return false;
        }
        if (gi_ == nullptr) {
            gi_ = std::make_unique<AuthoredGiWorld>(allocator(), project_);
        }
        gi_->bind(world);
        return true;
    }
    void read(const Scene& scene, ser::World& world) const {
        CY_REQUIRE(ser::read_world(scene.text(), "effects.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema_).has_value());
    }
    [[nodiscard]] Picture draw(const Scene& scene, const Camera& camera, const char* name = nullptr,
                               f32 seconds = 0.0F) {
        ser::World world(allocator());
        read(scene, world);
        return draw(world, camera, name, seconds);
    }
    [[nodiscard]] Picture draw(const ser::World& world, const Camera& camera,
                               const char* name = nullptr, f32 seconds = 0.0F) {
        cy::sample::editor_window::AuthoredGi lit;
        bool admitted = false;
        if (gi_ != nullptr) {
            gi_->set_sky_radiance(frame_->ambient_radiance(false));
            (void)gi_->follow(frame_->hidden_nodes());
            admitted = gi_->lights_frame() && gi_->advance(eye_of(camera), lit);
        }
        CY_REQUIRE(frame_->set_global_illumination(admitted ? &lit : nullptr).has_value());
        const Status drawn = frame_->render(world, camera, false, nullptr, seconds);
        if (!drawn) {
            std::fprintf(stderr, "effects: %s\n", drawn.error().message);
        }
        CY_REQUIRE(drawn.has_value());
        const auto pixels = frame_->pixels();
        CY_REQUIRE_EQ(pixels.size(), static_cast<usize>(extent_.width) * extent_.height);
        Picture picture(pixels.begin(), pixels.end());
        keep(picture, name);
        return picture;
    }

private:
    void keep(const Picture& picture, const char* name) const {
        const char* const directory = std::getenv("CY_EFFECT_SHOTS");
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

    Extent extent_;
    std::string project_;
    reflect::TypeRegistry types_;
    ser::AuthoringSchema schema_;
    rhi::Device* device_ = nullptr;
    std::unique_ptr<AuthoredFrame> frame_;
    std::unique_ptr<AuthoredGiWorld> gi_;
    u32 errors_ = 0;
};

}  // namespace cy::effects_test
