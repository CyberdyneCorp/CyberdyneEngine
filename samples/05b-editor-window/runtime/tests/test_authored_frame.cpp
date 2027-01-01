// SPDX-License-Identifier: MIT
// The editor's authored frame on the native device this host publishes from: Metal on Apple,
// Vulkan on Linux. One file so both backends answer to the same pixel assertions.
#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#if defined(__APPLE__)
#    include <cy/backends/rhi-metal/backend.h>
#else
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif
#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
#    include <cy/editor/material_service.h>
#endif
#include <cy/editor/terrain_service.h>
#include <cy/import/gltf.h>
#include <cy/import/model.h>
#if defined(CY_EDITOR_HAS_ANIMATION)
#    include <cy/editor/animation_preview.h>
#endif
#if defined(CY_EDITOR_HAS_ANIMATION) && defined(CY_EDITOR_WINDOW_TEST_PROJECT_CHARACTER)
#    include "play_animation_fixture.h"
#endif
#include <cy/gameplay/play/session.h>
#include <cy/scene/node.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/servers/physics/reference/server.h>
#include <cy/terrain/region.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <cy/rendering/gi_gpu/gpu_frame.h>

#include "authored_frame.h"
#include "gi_runtime.h"
#include "material_runtime.h"
#include "war_fog.h"
#if defined(CY_EDITOR_WINDOW_HAS_GOLDEN)
#    include "golden.h"
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace cy;
using namespace cy::sample::editor_window;
namespace ser = cy::scene::serialization;
namespace first_light = cy::sample::first_light;

namespace {

constexpr std::string_view kEmpty = "cyworld 1\n";
constexpr std::string_view kVertexGraph = R"(cygraph 1
graph "offset" version 1
capability
deterministic true
node 1 "material.vertex_output" v1 {
}
)";
constexpr std::string_view kInterpolantGraph = R"(cygraph 1
graph "interpolant" version 1
capability
deterministic true
node 1 "material.vertex_interpolant" v1 {
}
)";
constexpr std::string_view kSurfaceVertexGraph = R"(cygraph 1
graph "scene_sway" version 1
capability
deterministic true
node 1 "material.constant" v1 {
    prop "type" : "name" = "float3"
    prop "value" : "vec4" = (0.7, 0.5, 0.2, 0, 0)
}
node 2 "material.constant" v1 {
    prop "type" : "name" = "float"
    prop "value" : "vec4" = (1, 0, 0, 0, 0)
}
node 3 "material.diffuse" v1 {
}
node 4 "material.output" v1 {
}
node 5 "material.constant" v1 {
    prop "type" : "name" = "float3"
    prop "value" : "vec4" = (0, 0.25, 0, 0, 0)
}
node 6 "material.vertex_output" v1 {
}
link 1 "out" -> 3 "colour"
link 2 "out" -> 3 "weight"
link 2 "out" -> 4 "opacity"
link 3 "out" -> 4 "surface"
link 5 "out" -> 6 "offset"
)";
constexpr std::string_view kSceneInterpolantGraph = R"(cygraph 1
graph "scene_interpolant" version 1
capability
deterministic true
node 1 "material.object_position" v1 {
}
node 2 "material.vertex_interpolant" v1 {
    prop "symbol" : "name" = "tint"
}
node 3 "material.attribute" v1 {
    prop "symbol" : "name" = "tint"
    prop "type" : "name" = "float3"
}
node 4 "material.diffuse" v1 {
}
node 5 "material.output" v1 {
}
link 1 "out" -> 2 "value"
link 3 "out" -> 4 "colour"
link 4 "out" -> 5 "surface"
)";
constexpr std::string_view kSphere = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
node 0 - "test" "Sphere"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
)";
constexpr std::string_view kTransformed = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
node 0 - "test" "Sphere"
  component 1
    field 1 0 0.7071068 0 0.7071068
    field 2 2 0 0
    field 3 2 1 0.5
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
)";
constexpr std::string_view kParented = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
node 0 - "test" "Parent"
  component 1
    field 1 0 0 0 1
    field 2 2 0 0
    field 3 1 1 1
node 1 0 "test" "Child"
  component 1
    field 1 0 0 0 1
    field 2 1 0 0
    field 3 1 1 1
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
)";
constexpr std::string_view kLit = R"(cyworld 1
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
  field 8 bool "enabled" ""
node 0 - "test" "Sphere"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
node 1 - "test" "Point Light"
  component 1
    field 1 0 0 0 1
    field 2 0 2 2
    field 3 1 1 1
  component 3
    field 5 1
    field 6 5000
    field 7 10
    field 8 true
)";
constexpr std::string_view kCamera = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "Camera"
  field 4 float "projection.fov_y" ""
  field 5 bool "enabled" ""
node 0 - "test" "Parent"
  component 1
    field 1 0 0 0 1
    field 2 2 0 0
    field 3 1 1 1
node 1 0 "test" "Camera"
  component 1
    field 1 0 0 0 1
    field 2 1 0 0
    field 3 1 1 1
  component 2
    field 4 1.1
    field 5 true
)";
constexpr std::string_view kGraphMaterial = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
  field 5 text "material" ""
type 3 runtime "Material: copper_clay"
  field 6 vec3 "albedo" ""
node 0 - "test" "Graph Block"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
    field 5 "samples/05b-editor-window/project/materials/copper_clay.cygraph"
  component 3
    field 6 0.72 0.20 0.10
)";
constexpr std::string_view kShadowScene = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
  field 9 bool "casts_shadow" ""
  field 10 bool "receives_shadow" ""
type 3 runtime "LightSource"
  field 5 int "kind" ""
  field 6 float "intensity" ""
  field 7 bool "enabled" ""
  field 8 bool "casts_shadow" ""
node 0 - "test" "Block"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
    field 9 true
node 1 - "test" "Plane"
  component 1
    field 1 0 0 0 1
    field 2 0 -0.04 0
    field 3 8 1 8
  component 2
    field 4 "samples/05b-editor-window/runtime/tests/assets/plane.cyprim"
    field 10 true
node 2 - "test" "Sun"
  component 1
    field 1 0 0.9238795 0.3826834 0
    field 2 0 0 0
    field 3 1 1 1
  component 3
    field 5 0
    field 6 100000
    field 7 true
    field 8 true
)";

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Gpu);
}

#if defined(__APPLE__)
constexpr const char* kBackend = "metal";
constexpr rhi::BackendKind kNativeBackend = rhi::BackendKind::Metal;
constexpr const char* kSuite = "smoke.editor_authored_frame_metal";
void register_backend() noexcept {
    (void)rhi::metal::register_metal_backend();
}
#else
constexpr const char* kBackend = "vulkan";
constexpr rhi::BackendKind kNativeBackend = rhi::BackendKind::Vulkan;
constexpr const char* kSuite = "smoke.editor_authored_frame_vulkan";
void register_backend() noexcept {
    (void)rhi::vulkan::register_vulkan_backend();
}
#endif

first_light::Camera camera() {
    first_light::Camera view;
    view.position[0] = 0.0;
    view.position[1] = 1.0;
    view.position[2] = 5.0;
    view.forward = normalize(Vec3{0.0F, -0.12F, -1.0F});
    view.up = Vec3{0.0F, 1.0F, 0.0F};
    view.fov_y_radians = 0.9F;
    view.near_plane = 0.1F;
    return view;
}

u64 red_sum(Span<const u32> pixels) noexcept {
    u64 sum = 0;
    for (u32 pixel : pixels) {
        sum += pixel & 0xFFU;
    }
    return sum;
}

usize darkened_pixels(Span<const u32> shadowed, Span<const u32> lit) noexcept {
    usize count = 0;
    for (usize pixel = 0; pixel < shadowed.size(); ++pixel) {
        const u32 shadow_red = shadowed[pixel] & 0xFFU;
        const u32 lit_red = lit[pixel] & 0xFFU;
        count += static_cast<usize>(shadow_red + 30U < lit_red);
    }
    return count;
}

usize differing_pixels(Span<const u32> before, Span<const u32> after) noexcept {
    usize count = 0;
    for (usize pixel = 0; pixel < before.size(); ++pixel) {
        count += static_cast<usize>(before[pixel] != after[pixel]);
    }
    return count;
}

enum class Occurrence : u8 { First, Last };

// The authored text with one line changed, as the editor would write it after one edit. The line
// must be there: a scene the replacement never touched would pass every comparison below vacuously.
std::string edited(std::string_view text, std::string_view line, std::string_view replacement,
                   Occurrence occurrence) {
    std::string out(text);
    const usize at = occurrence == Occurrence::First ? out.find(line) : out.rfind(line);
    CY_REQUIRE(at != std::string::npos);
    out.replace(at, line.size(), replacement);
    return out;
}

void read_resolved(std::string_view text, const ser::AuthoringSchema& schema, ser::World& out) {
    CY_REQUIRE(ser::read_world(text, "worlds/test.cyworld", out).has_value());
    CY_REQUIRE(ser::resolve_against(out, schema).has_value());
}

// The six scenes every stage below shares, read in the order the editor would open them.
struct BaseWorlds {
    ser::World empty{allocator()};
    ser::World sphere{allocator()};
    ser::World transformed{allocator()};
    ser::World parented{allocator()};
    ser::World lit{allocator()};
    ser::World authored_camera{allocator()};
};

void read_base_worlds(BaseWorlds& worlds) {
    CY_REQUIRE(ser::read_world(kEmpty, "worlds/test.cyworld", worlds.empty).has_value());
    CY_REQUIRE(ser::read_world(kSphere, "worlds/test.cyworld", worlds.sphere).has_value());
    CY_REQUIRE(
        ser::read_world(kTransformed, "worlds/test.cyworld", worlds.transformed).has_value());
    CY_REQUIRE(ser::read_world(kParented, "worlds/test.cyworld", worlds.parented).has_value());
    CY_REQUIRE(ser::read_world(kLit, "worlds/test.cyworld", worlds.lit).has_value());
    CY_REQUIRE(ser::read_world(kCamera, "worlds/test.cyworld", worlds.authored_camera).has_value());
}

void resolve_base_worlds(BaseWorlds& worlds, const ser::AuthoringSchema& schema) {
    CY_REQUIRE(ser::resolve_against(worlds.sphere, schema).has_value());
    CY_REQUIRE(ser::resolve_against(worlds.transformed, schema).has_value());
    CY_REQUIRE(ser::resolve_against(worlds.parented, schema).has_value());
    CY_REQUIRE(ser::resolve_against(worlds.lit, schema).has_value());
    CY_REQUIRE(ser::resolve_against(worlds.authored_camera, schema).has_value());
}

// The editor's terrain root: no mesh of its own, drawn from what the engine evaluated.
constexpr std::string_view kTerrainRoot = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "TerrainAuthoring"
  field 4 text "source" ""
node 0 - "test" "Terrain"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 ""
)";

void put_u32(std::vector<u8>& out, u32 value) {
    for (u32 byte = 0; byte < 4; ++byte) {
        out.push_back(static_cast<u8>(value >> (byte * 8)));
    }
}

void put_f32(std::vector<u8>& out, f32 value) {
    u32 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    put_u32(out, bits);
}

// A `terrain.evaluate` request: one 32 m region of one tile, a raise, and a hole when asked.
std::vector<u8> terrain_request(bool hole) {
    std::vector<u8> out;
    put_u32(out, 1);
    for (u32 word = 0; word < 4; ++word) {
        put_u32(out, word == 0 ? 29U : 0U);
    }
    put_u32(out, 1);
    put_f32(out, 32.0F);
    put_f32(out, 0.0F);
    put_u32(out, hole ? 2U : 1U);
    for (u32 index = 0; index < (hole ? 2U : 1U); ++index) {
        for (u32 word = 0; word < 4; ++word) {
            put_u32(out, word == 0 ? index + 1 : 0U);
        }
        out.push_back(index == 0 ? 0 : 5);  // raise, then hole
        out.push_back(1);
        out.push_back(0);
        put_f32(out, index == 0 ? 10.0F : 5.0F);
        put_f32(out, 1.0F);
        put_f32(out, 0.5F);
        put_u32(out, 1);
        put_f32(out, 0.5F);
        put_f32(out, 0.5F);
        put_f32(out, 1.0F);
    }
    return out;
}

constexpr u32 kTerrainShotWidth = 640;
constexpr u32 kTerrainShotHeight = 360;

// With CY_TERRAIN_VIEWPORT_SHOT naming a PNG path, photograph the sculpted and holed terrain as the
// viewport draws it: how `docs/design/images/editor-terrain-viewport.png` is made.
void write_terrain_shot(const AuthoredFrame& frame) {
    const char* path = std::getenv("CY_TERRAIN_VIEWPORT_SHOT");
    if (path == nullptr || path[0] == '\0') {
        return;
    }
#if defined(CY_EDITOR_WINDOW_HAS_GOLDEN)
    render_test::Image shot(allocator());
    CY_REQUIRE(render_test::adopt(shot, frame.pixels(), kTerrainShotWidth, kTerrainShotHeight)
                   .has_value());
    CY_REQUIRE(render_test::write_png(path, shot).has_value());
    std::fprintf(stderr, "wrote %s\n", path);
#else
    (void)frame;
    std::fprintf(stderr, "CY_TERRAIN_VIEWPORT_SHOT: this build has no PNG encoder\n");
#endif
}

first_light::Camera terrain_view() {
    first_light::Camera view;
    view.position[0] = 16.0;
    view.position[1] = 24.0;
    view.position[2] = 40.0;
    view.forward = normalize(Vec3{0.0F, -0.8F, -1.0F});
    view.up = Vec3{0.0F, 1.0F, 0.0F};
    view.fov_y_radians = 0.9F;
    view.near_plane = 0.1F;
    return view;
}

/// `terrain_request` with its second dab somewhere else, so that a tile it covered is restored.
std::vector<u8> moved_dab(float x, float z) {
    std::vector<u8> request = terrain_request(true);
    const std::size_t dab = request.size() - 12;
    std::memcpy(request.data() + dab, &x, sizeof(x));
    std::memcpy(request.data() + dab + 4, &z, sizeof(z));
    return request;
}

/// `terrain_request` with its raise at a quarter of the strength, so that the highest ground falls.
std::vector<u8> gentler_raise() {
    std::vector<u8> request = terrain_request(false);
    const float strength = 0.25F;
    const std::size_t at = request.size() - 24;
    float was = 0.0F;
    std::memcpy(&was, request.data() + at, sizeof(was));
    CY_REQUIRE_EQ(was, 1.0F);
    std::memcpy(request.data() + at, &strength, sizeof(strength));
    return request;
}

// A terrain drawn by copying the changed tiles over the last one is the terrain drawn from
// scratch: its pixels and its bounds, with a hole cut, moved and filled in, the ground lowered
// and the region resized.
void check_terrain_changes(AuthoredFrame& frame) {
    ser::World world(allocator());
    CY_REQUIRE(ser::read_world(kTerrainRoot, "worlds/terrain.cyworld", world).has_value());
    const first_light::Camera view = terrain_view();
    std::vector<u8> stretched = terrain_request(true);
    const float extent = 48.0F;
    std::memcpy(stretched.data() + 24, &extent, sizeof(extent));
    std::vector<std::vector<u8>> requests{terrain_request(false), terrain_request(true),
                                          moved_dab(0.3F, 0.6F),  terrain_request(false),
                                          gentler_raise(),        stretched};
    // Two tiles along each edge, of which an edit changes some.
    for (std::vector<u8>& request : requests) {
        request[20] = 2;
    }
    editor::TerrainPreview preview(allocator());
    Array<u8> reply(allocator());
    const auto draw = [&](Array<u32>& pixels) {
        CY_REQUIRE(
            frame.set_terrain(preview.snapshot(), preview.region().extent, preview.generation()));
        // One turn of the temporal jitter, so that every draw starts and ends on the same one.
        for (u32 turn = 0; turn < rendering::JitterConfig{}.length; ++turn) {
            CY_REQUIRE(frame.render(world, view));
            CY_CHECK_EQ(frame.history_dropped(), turn == 0);
        }
        CY_REQUIRE(pixels.append(frame.pixels()));
        Array<render::GpuInstance> instances(allocator());
        Array<render::DrawItem> draws(allocator());
        CY_REQUIRE(frame.publish(view, instances, draws));
        CY_REQUIRE_EQ(instances.size(), 1U);
        return instances[0];
    };
    for (std::size_t step = 0; step < requests.size(); ++step) {
        CY_TEST_INFO("change " << step);
        const std::vector<u8>& request = requests[step];
        CY_REQUIRE(preview.evaluate({request.data(), request.size()}, reply));
        Array<u32> changed(allocator());
        Array<u32> whole(allocator());
        const render::GpuInstance after = draw(changed);
        CY_REQUIRE(frame.set_terrain(nullptr, 0.0F, 0));
        const render::GpuInstance fresh = draw(whole);
        CY_CHECK_EQ(differing_pixels(changed.span(), whole.span()), 0U);
        CY_CHECK_EQ(after.bounds_radius, fresh.bounds_radius);
        for (int axis = 0; axis < 3; ++axis) {
            CY_CHECK_EQ(after.bounds_center[axis], fresh.bounds_center[axis]);
        }
    }
}

// The terrain the engine evaluated for the editor draws at the terrain root, a hole it cut shows
// the background through the surface, and withdrawing it draws nothing again.
void check_editor_terrain(AuthoredFrame& frame) {
    ser::World world(allocator());
    CY_REQUIRE(ser::read_world(kTerrainRoot, "worlds/terrain.cyworld", world).has_value());
    const first_light::Camera view = terrain_view();

    CY_REQUIRE(frame.set_terrain(nullptr, 0.0F, 0));
    CY_REQUIRE(frame.render(world, view));
    Array<u32> blank(allocator());
    CY_REQUIRE(blank.append(frame.pixels()));

    editor::TerrainPreview preview(allocator());
    Array<u8> reply(allocator());
    const std::vector<u8> raised = terrain_request(false);
    CY_REQUIRE(preview.evaluate({raised.data(), raised.size()}, reply));
    CY_REQUIRE(
        frame.set_terrain(preview.snapshot(), preview.region().extent, preview.generation()));
    CY_REQUIRE(frame.render(world, view));
    CY_CHECK(differing_pixels(blank.span(), frame.pixels()) > 1000);
    Array<render::GpuInstance> instances(allocator());
    Array<render::DrawItem> draws(allocator());
    CY_REQUIRE(frame.publish(view, instances, draws));
    CY_REQUIRE_EQ(instances.size(), 1U);
    CY_CHECK_EQ(instances[0].stable_id(), world.nodes()[0].identity);
    CY_CHECK(instances[0].bounds_radius > 16.0F);
    Array<u32> solid(allocator());
    CY_REQUIRE(solid.append(frame.pixels()));

    const std::vector<u8> holed = terrain_request(true);
    CY_REQUIRE(preview.evaluate({holed.data(), holed.size()}, reply));
    CY_REQUIRE(preview.snapshot()->rendered_hole_quads > 0U);
    CY_REQUIRE(
        frame.set_terrain(preview.snapshot(), preview.region().extent, preview.generation()));
    CY_REQUIRE(frame.render(world, view));
    CY_CHECK(differing_pixels(solid.span(), frame.pixels()) > 100);
    write_terrain_shot(frame);

    CY_REQUIRE(frame.set_terrain(nullptr, 0.0F, 0));
    CY_REQUIRE(frame.render(world, view));
    CY_CHECK(differing_pixels(blank.span(), frame.pixels()) < 16);
}

// A mesh draws, publishes its instance with its bounds, and follows its transform and its parent.
void check_mesh_and_bounds(AuthoredFrame& frame, const BaseWorlds& worlds,
                           const first_light::Camera& view) {
    CY_REQUIRE(frame.render(worlds.empty, view));
    Array<u32> blank(allocator());
    CY_REQUIRE(blank.append(frame.pixels()));
    CY_REQUIRE(frame.render(worlds.sphere, view));
    CY_CHECK(differing_pixels(blank.span(), frame.pixels()) > 100);

    Array<render::GpuInstance> instances(allocator());
    Array<render::DrawItem> draws(allocator());
    CY_REQUIRE(frame.publish(view, instances, draws));
    CY_REQUIRE_EQ(instances.size(), 1U);
    CY_REQUIRE_EQ(draws.size(), 1U);
    CY_CHECK_EQ(instances[0].stable_id(), worlds.sphere.nodes()[0].identity);
    CY_CHECK((instances[0].flags & render::kInstanceCastsShadow) != 0U);
    CY_CHECK((instances[0].flags & render::kInstanceReceivesShadow) != 0U);
    CY_CHECK(instances[0].bounds_radius > 0.6F);
    const first_light::Camera framed = frame.framing(view);
    CY_CHECK(framed.position[2] < 3.0);
    Array<u32> before_transform(allocator());
    CY_REQUIRE(before_transform.append(frame.pixels()));
    CY_REQUIRE(frame.render(worlds.transformed, view));
    CY_CHECK(differing_pixels(before_transform.span(), frame.pixels()) > 100);
    CY_REQUIRE(frame.publish(view, instances, draws));
    CY_REQUIRE_EQ(instances.size(), 1U);
    CY_CHECK(instances[0].bounds_center[0] > 1.0F);
    CY_CHECK(instances[0].bounds_radius > 1.0F);
    CY_REQUIRE(frame.render(worlds.parented, view));
    CY_REQUIRE(frame.publish(view, instances, draws));
    CY_REQUIRE_EQ(instances.size(), 1U);
    CY_CHECK_EQ(instances[0].stable_id(), worlds.parented.nodes()[1].identity);
    CY_CHECK(instances[0].bounds_center[0] > 2.0F);
    Vec3 parent_pivot;
    CY_CHECK(frame.pivot_for(worlds.parented.nodes()[0].identity, parent_pivot));
    CY_CHECK(parent_pivot.x > 1.9F);
}

// An authored camera is found, framed from its parent, and drawn as a marker.
void check_scene_camera(AuthoredFrame& frame, const BaseWorlds& worlds,
                        const first_light::Camera& view) {
    first_light::Camera game_camera;
    CY_CHECK(AuthoredFrame::scene_camera(worlds.authored_camera, 0, game_camera));
    CY_CHECK(game_camera.position[0] > 2.9);
    CY_CHECK(game_camera.fov_y_radians > 1.0F);
    CY_CHECK(!AuthoredFrame::scene_camera(worlds.empty, 0, game_camera));
    CY_REQUIRE(frame.render(worlds.authored_camera, view));
    CY_REQUIRE_EQ(frame.camera_markers().size(), 1U);
    CY_CHECK_EQ(frame.camera_markers()[0].identity, worlds.authored_camera.nodes()[1].identity);
    CY_CHECK(frame.camera_markers()[0].forward.z < -0.5F);
}

// The editor's preview lighting differs from the scene's own, and an authored point light adds red.
void check_point_light(AuthoredFrame& frame, const BaseWorlds& worlds,
                       const first_light::Camera& view) {
    CY_REQUIRE(frame.render(worlds.sphere, view, true));
    Array<u32> preview(allocator());
    CY_REQUIRE(preview.append(frame.pixels()));
    CY_REQUIRE(frame.render(worlds.sphere, view, false));
    Array<u32> unlit(allocator());
    CY_REQUIRE(unlit.append(frame.pixels()));
    CY_CHECK(differing_pixels(preview.span(), unlit.span()) > 50);
    CY_REQUIRE(frame.render(worlds.lit, view, false));
    CY_CHECK(differing_pixels(unlit.span(), frame.pixels()) > 50);
    CY_CHECK(red_sum(frame.pixels()) > red_sum(unlit.span()) + 1000U);
}

// A directional light lights the scene, switches off with `enabled`, and follows its rotation.
void check_directional_light(AuthoredFrame& frame, const ser::AuthoringSchema& schema,
                             const first_light::Camera& view) {
    const std::string pointed = edited(kLit, "field 5 1\n", "field 5 0\n", Occurrence::First);
    const std::string directional_text =
        edited(pointed, "field 6 5000\n", "field 6 100000\n", Occurrence::First);
    const std::string disabled_text =
        edited(directional_text, "field 8 true\n", "field 8 false\n", Occurrence::First);
    const std::string rotated_text =
        edited(directional_text, "field 1 0 0 0 1\n", "field 1 0 1 0 0\n", Occurrence::Last);
    ser::World directional(allocator());
    ser::World disabled(allocator());
    ser::World rotated(allocator());
    read_resolved(directional_text, schema, directional);
    read_resolved(disabled_text, schema, disabled);
    read_resolved(rotated_text, schema, rotated);
    CY_REQUIRE(frame.render(directional, view, true));
    Array<u32> lit_directional(allocator());
    CY_REQUIRE(lit_directional.append(frame.pixels()));
    CY_REQUIRE(frame.render(disabled, view, true));
    CY_REQUIRE_EQ(frame.light_markers().size(), 1U);
    CY_CHECK(red_sum(lit_directional.span()) > red_sum(frame.pixels()) + 1000U);
    CY_CHECK(differing_pixels(lit_directional.span(), frame.pixels()) > 50);
    CY_REQUIRE(frame.render(rotated, view, true));
    CY_CHECK(differing_pixels(lit_directional.span(), frame.pixels()) > 50);
}

// A rect light the editor authored (`scene.create-light kind=rect`) reaches the frame as an area
// light: it lights the sphere, its two-sided flag and its size are the frame's, and a panel of
// zero size is the frame without it.
constexpr std::string_view kAreaLit = R"(cyworld 1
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
  field 8 bool "enabled" ""
  field 9 float "source_width" ""
  field 10 float "source_height" ""
  field 11 bool "two_sided" ""
node 0 - "test" "Sphere"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
node 1 - "test" "Rect Light"
  component 1
    field 1 0 0 0 1
    field 2 0 1 2.5
    field 3 1 1 1
  component 3
    field 5 3
    field 6 4000
    field 7 0
    field 8 true
    field 9 1.5
    field 10 1
    field 11 false
)";

void check_area_light(AuthoredFrame& frame, const ser::AuthoringSchema& schema,
                      const first_light::Camera& view) {
    // The panel hangs between the camera and the block, facing -Z: onto the block's front face.
    ser::World lit(allocator());
    read_resolved(kAreaLit, schema, lit);
    const std::string dark_text =
        edited(kAreaLit, "field 8 true\n", "field 8 false\n", Occurrence::First);
    ser::World dark(allocator());
    read_resolved(dark_text, schema, dark);
    CY_REQUIRE(frame.render(dark, view, false));
    Array<u32> unlit(allocator());
    CY_REQUIRE(unlit.append(frame.pixels()));
    CY_REQUIRE(frame.render(lit, view, false));
    Array<u32> panel(allocator());
    CY_REQUIRE(panel.append(frame.pixels()));
    CY_CHECK(differing_pixels(unlit.span(), panel.span()) > 50);
    CY_CHECK(red_sum(panel.span()) > red_sum(unlit.span()) + 1000U);
    // Turned to face the camera, the block sees only its back face, which emits nothing...
    const std::string away_text =
        edited(kAreaLit, "field 1 0 0 0 1\n", "field 1 0 1 0 0\n", Occurrence::Last);
    ser::World away(allocator());
    read_resolved(away_text, schema, away);
    CY_REQUIRE(frame.render(away, view, false));
    Array<u32> one_sided(allocator());
    CY_REQUIRE(one_sided.append(frame.pixels()));
    CY_CHECK(red_sum(one_sided.span()) < red_sum(panel.span()));
    // ...until it is two-sided.
    const std::string both_text =
        edited(away_text, "field 11 false\n", "field 11 true\n", Occurrence::First);
    ser::World both(allocator());
    read_resolved(both_text, schema, both);
    CY_REQUIRE(frame.render(both, view, false));
    CY_CHECK(red_sum(frame.pixels()) > red_sum(one_sided.span()) + 1000U);
}

// The sun casts a shadow only while the light, the caster and the receiver all say so, and the
// shadow moves with the sun.
void check_shadows(AuthoredFrame& frame, const ser::AuthoringSchema& schema,
                   const first_light::Camera& view) {
    ser::World shadow_on(allocator());
    ser::World shadow_off(allocator());
    read_resolved(kShadowScene, schema, shadow_on);
    read_resolved(edited(kShadowScene, "field 8 true\n", "field 8 false\n", Occurrence::Last),
                  schema, shadow_off);
    CY_REQUIRE(frame.render(shadow_on, view, true));
    Array<u32> shadowed(allocator());
    CY_REQUIRE(shadowed.append(frame.pixels()));
    CY_REQUIRE(frame.render(shadow_off, view, true));
    Array<u32> shadow_disabled(allocator());
    CY_REQUIRE(shadow_disabled.append(frame.pixels()));
    CY_CHECK(darkened_pixels(shadowed.span(), shadow_disabled.span()) > 100);

    ser::World caster_off(allocator());
    read_resolved(edited(kShadowScene, "field 9 true\n", "field 9 false\n", Occurrence::First),
                  schema, caster_off);
    CY_REQUIRE(frame.render(caster_off, view, true));
    CY_CHECK(darkened_pixels(frame.pixels(), shadow_disabled.span()) < 20);

    ser::World receiver_off(allocator());
    read_resolved(edited(kShadowScene, "field 10 true\n", "field 10 false\n", Occurrence::First),
                  schema, receiver_off);
    CY_REQUIRE(frame.render(receiver_off, view, true));
    CY_CHECK(darkened_pixels(frame.pixels(), shadow_disabled.span()) < 20);

    ser::World shadow_rotated(allocator());
    read_resolved(edited(kShadowScene, "field 1 0 0.9238795 0.3826834 0\n",
                         "field 1 -0.2705981 0.6532815 0.2705981 0.6532815\n", Occurrence::Last),
                  schema, shadow_rotated);
    CY_REQUIRE(frame.render(shadow_rotated, view, true));
    CY_CHECK(differing_pixels(shadowed.span(), frame.pixels()) > 100);
}

// A graph material draws its authored colour, a scene override replaces it, and an unsaved preview
// of the graph replaces the graph's default until the saved graph is previewed again.
void check_graph_material(AuthoredFrame& frame, const first_light::Camera& view) {
    const std::string changed_albedo = edited(kGraphMaterial, "field 6 0.72 0.20 0.10",
                                              "field 6 0.05 0.20 0.10", Occurrence::First);
    ser::World graph_default(allocator());
    ser::World graph_override(allocator());
    CY_REQUIRE(ser::read_world(kGraphMaterial, "worlds/graph.cyworld", graph_default).has_value());
    CY_REQUIRE(ser::read_world(changed_albedo, "worlds/graph.cyworld", graph_override).has_value());
    CY_REQUIRE(frame.render(graph_default, view));
    const u64 default_red = red_sum(frame.pixels());
    CY_REQUIRE(frame.render(graph_override, view));
    CY_CHECK(default_red > red_sum(frame.pixels()) + 1000U);

    const std::string reference = "samples/05b-editor-window/project/materials/copper_clay.cygraph";
    Array<u8> graph_bytes(allocator());
    CY_REQUIRE(assets::fs::read_whole((std::string(CY_TEST_PROJECT) + "/" + reference).c_str(),
                                      graph_bytes));
    const std::string graph_source(reinterpret_cast<const char*>(graph_bytes.data()),
                                   graph_bytes.size());
    const std::string preview_source =
        edited(graph_source, "0.720000029", "0.100000001", Occurrence::First);
    CY_REQUIRE(frame.preview(reference, preview_source));
    CY_REQUIRE(frame.render(graph_default, view));
    const u64 preview_red = red_sum(frame.pixels());
    CY_CHECK(default_red > preview_red + 1000U);
    CY_REQUIRE(frame.render(graph_override, view));
    CY_CHECK(preview_red > red_sum(frame.pixels()) + 1000U);
    CY_REQUIRE(frame.preview(reference, graph_source));
    CY_REQUIRE(frame.render(graph_default, view));
    const u64 restored_red = red_sum(frame.pixels());
    CY_CHECK((restored_red > default_red ? restored_red - default_red
                                         : default_red - restored_red) < 1000U);
}

/// A native device the authored frame can run on, or null after saying why there is none. These are
/// skips, not failures: a runner with no driver for this backend, a selection that fell back to
/// another backend, and a device on the compatibility path (a paravirtual Metal GPU has no global
/// texture table), which `AuthoredFrame::initialize` refuses by design. A test that went on after
/// such a device would index an empty frame, because CY_REQUIRE does not stop a test built without
/// exceptions.
rhi::Device* native_frame_device(const char* application) {
    rhi::DeviceDescription description;
    description.application_name = application;
    description.enable_validation = true;
    rhi::BackendSelection selection;
    auto created = rhi::create_device(allocator(), kBackend, description, selection);
    if (!created) {
        std::fprintf(stderr, "no %s device: %s\n", kBackend, created.error().message);
        CY_CHECK_EQ(created.error().code, ErrorCode::Unavailable);
        return nullptr;
    }
    rhi::Device* device = *created;
    const char* reason = nullptr;
    if (device->capabilities().backend() != kNativeBackend) {
        CY_CHECK(selection.fell_back);
        reason = selection.reason;
    } else if (device->global_texture_table().is_null()) {
        reason = "the device is on the compatibility path, with no global texture table";
    }
    if (reason != nullptr) {
        std::fprintf(stderr, "no usable %s device: selected '%s' because %s\n", kBackend,
                     selection.selected, reason);
        rhi::destroy_device(allocator(), device);
        return nullptr;
    }
    return device;
}

// Pixels whose largest channel difference exceeds `tolerance`. For TAA frames past the first: the
// jitter moves the sample positions off the pixel centres, where a graph's shader offset and the
// same offset baked into the model matrix round differently along a shadow edge (measured at up to
// 3 levels with nothing moving), and the history clamp widens that on an edge that moved.
usize differing_beyond(Span<const u32> before, Span<const u32> after, u32 tolerance) noexcept {
    usize count = 0;
    for (usize pixel = 0; pixel < before.size(); ++pixel) {
        for (u32 shift = 0; shift < 32; shift += 8) {
            const u32 lhs = (before[pixel] >> shift) & 0xFFU;
            const u32 rhs = (after[pixel] >> shift) & 0xFFU;
            if ((lhs > rhs ? lhs - rhs : rhs - lhs) > tolerance) {
                ++count;
                break;
            }
        }
    }
    return count;
}

#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG
std::string assigned_vertex_shadow_scene() {
    const std::string typed = edited(kShadowScene, "  field 4 text \"mesh\" \"\"\n",
                                     "  field 4 text \"mesh\" \"\"\n"
                                     "  field 11 text \"material\" \"\"\n",
                                     Occurrence::First);
    return edited(
        typed, "    field 4 \"content/beauty/meshes/block.cyprim\"\n    field 9 true\n",
        "    field 4 \"content/beauty/meshes/block.cyprim\"\n"
        "    field 11 \"samples/05b-editor-window/project/materials/copper_clay.cygraph\"\n"
        "    field 9 true\n",
        Occurrence::First);
}

// A vertical offset of 4 * time. Linear on purpose: a GPU's sin is approximate (Vulkan leaves its
// precision to the implementation), so a sine could not be matched texel for texel by the CPU's
// correctly rounded reference, while 4 * 0.2 is exact in single precision on every device.
std::string time_vertex_graph() {
    const std::string with_nodes = edited(kSurfaceVertexGraph, "link 1 \"out\" -> 3 \"colour\"\n",
                                          "node 7 \"material.time\" v1 {\n}\n"
                                          "node 9 \"material.constant\" v1 {\n"
                                          "    prop \"type\" : \"name\" = \"float3\"\n"
                                          "    prop \"value\" : \"vec4\" = (0, 4, 0, 0, 0)\n}\n"
                                          "node 10 \"material.multiply\" v1 {\n}\n"
                                          "link 1 \"out\" -> 3 \"colour\"\n",
                                          Occurrence::First);
    return edited(with_nodes, "link 5 \"out\" -> 6 \"offset\"\n",
                  "link 9 \"out\" -> 10 \"a\"\n"
                  "link 7 \"out\" -> 10 \"b\"\n"
                  "link 10 \"out\" -> 6 \"offset\"\n",
                  Occurrence::First);
}

// Two frames compared pixel for pixel, each on its own device: a device's global texture table has
// one sampler and each frame's material table creates its own. The frames render in lockstep, so
// they share TAA's free-running jitter index and their history.
// One validated device, destroyed after everything declared after it in the owning struct.
struct OwnedDevice {
    rhi::Device* device = nullptr;

    OwnedDevice() {
        rhi::DeviceDescription description;
        description.application_name = kSuite;
        description.enable_validation = true;
        rhi::BackendSelection selection;
        auto created = rhi::create_device(allocator(), kBackend, description, selection);
        CY_REQUIRE(created.has_value());
        device = *created;
    }
    OwnedDevice(const OwnedDevice&) = delete;
    OwnedDevice& operator=(const OwnedDevice&) = delete;
    ~OwnedDevice() {
        if (device != nullptr) {
            rhi::destroy_device(allocator(), device);
        }
    }
};

struct FramePair {
    // Members are destroyed in reverse: both frames before either device.
    OwnedDevice graph_device;
    OwnedDevice cpu_device;
    AuthoredFrame graph{allocator(), *graph_device.device};
    AuthoredFrame cpu{allocator(), *cpu_device.device};

    FramePair() {
        CY_REQUIRE(graph.initialize(192, 128, CY_TEST_PROJECT, true, true));
        CY_REQUIRE(cpu.initialize(192, 128, CY_TEST_PROJECT, true, true));
    }
};

// The graph's vertical offset must make the same visible mesh and shadow as moving the source
// mesh on the CPU. Previewing a zero offset keeps the surface graph and material settings equal.
void check_graph_displacement_matches_cpu(const ser::AuthoringSchema& schema,
                                          const first_light::Camera& view) {
    const std::string reference = "samples/05b-editor-window/project/materials/copper_clay.cygraph";
    const std::string assigned = assigned_vertex_shadow_scene();
    const std::string raised =
        edited(assigned, "    field 2 0 0 0\n", "    field 2 0 0.25 0\n", Occurrence::First);
    ser::World source(allocator());
    ser::World cpu_displaced(allocator());
    read_resolved(assigned, schema, source);
    read_resolved(raised, schema, cpu_displaced);

    FramePair frames;
    const std::string zero_offset =
        edited(kSurfaceVertexGraph, "(0, 0.25, 0, 0, 0)", "(0, 0, 0, 0, 0)", Occurrence::First);
    // Each frame's first render has no history, so the comparison is of the shading alone.
    CY_REQUIRE(frames.graph.preview(reference, kSurfaceVertexGraph));
    CY_REQUIRE(frames.cpu.preview(reference, zero_offset));
    CY_REQUIRE(frames.graph.render(source, view));
    CY_REQUIRE(frames.cpu.render(cpu_displaced, view));
    CY_CHECK_LE(differing_pixels(frames.graph.pixels(), frames.cpu.pixels()), 32U);
    // A preview change starts a new history, so the zero offset is again a first frame.
    Array<u32> displaced(allocator());
    CY_REQUIRE(displaced.append(frames.graph.pixels()));
    CY_REQUIRE(frames.graph.preview(reference, zero_offset));
    CY_REQUIRE(frames.graph.render(source, view));
    CY_CHECK_GT(differing_pixels(displaced.span(), frames.graph.pixels()), 100U);
}

// The second frame's time-driven displacement equals the CPU's scene translation. TAA consumes the
// depth pass's motion target, so matching the temporal image also checks the shader's previous-time
// evaluation against the CPU reference.
void check_graph_motion_matches_cpu(const ser::AuthoringSchema& schema,
                                    const first_light::Camera& view) {
    constexpr std::string_view reference =
        "samples/05b-editor-window/project/materials/copper_clay.cygraph";
    const std::string assigned = assigned_vertex_shadow_scene();
    const std::string& raised = assigned;
    constexpr f32 second_time = 0.2F;  // Above the old 0.1 s motion clamp.
    constexpr f32 cpu_offset = 0.8F;   // 4 * 0.2, exact in f32
    const std::string& graph_moved = assigned;
    const std::string cpu_moved =
        edited(raised, "    field 2 0 0 0\n", "    field 2 0 0.8 0\n", Occurrence::First);
    ser::World graph_before(allocator());
    ser::World cpu_before(allocator());
    ser::World graph_after(allocator());
    ser::World cpu_after(allocator());
    read_resolved(assigned, schema, graph_before);
    read_resolved(raised, schema, cpu_before);
    read_resolved(graph_moved, schema, graph_after);
    read_resolved(cpu_moved, schema, cpu_after);

    FramePair frames;
    AuthoredFrame& graph_frame = frames.graph;
    AuthoredFrame& cpu_frame = frames.cpu;
    const std::string time_graph = time_vertex_graph();
    CY_REQUIRE(graph_frame.preview(reference, time_graph));
    const std::string zero_offset =
        edited(kSurfaceVertexGraph, "(0, 0.25, 0, 0, 0)", "(0, 0, 0, 0, 0)", Occurrence::First);
    CY_REQUIRE(cpu_frame.preview(reference, zero_offset));

    CY_REQUIRE(graph_frame.render(graph_before, view, true, nullptr, 0.0F));
    CY_REQUIRE(cpu_frame.render(cpu_before, view, true, nullptr, 0.0F));
    CY_CHECK_LE(differing_pixels(graph_frame.pixels(), cpu_frame.pixels()), 32U);
    Array<u32> graph_first(allocator());
    CY_REQUIRE(graph_first.append(graph_frame.pixels()));

    CY_CHECK_EQ(cpu_offset, 4.0F * second_time);
    CY_REQUIRE(graph_frame.render(graph_after, view, true, nullptr, second_time));
    CY_REQUIRE(cpu_frame.render(cpu_after, view, true, nullptr, second_time));
    CY_CHECK_GT(differing_pixels(graph_first.span(), graph_frame.pixels()), 100U);
    CY_CHECK_LE(differing_beyond(graph_frame.pixels(), cpu_frame.pixels(), 24U), 32U);
    CY_REQUIRE_EQ(graph_frame.motion_texels().size(), graph_frame.pixels().size());
    CY_REQUIRE_EQ(cpu_frame.motion_texels().size(), cpu_frame.pixels().size());
    usize moving = 0;
    for (u32 texel : graph_frame.motion_texels()) {
        moving += static_cast<usize>(texel != 0);
    }
    CY_CHECK_GT(moving, 20U);
    // The motion target is not jittered, so the shader's previous-time evaluation must reproduce
    // the CPU's previous transform exactly.
    CY_CHECK_EQ(differing_pixels(graph_frame.motion_texels(), cpu_frame.motion_texels()), 0U);
}
#endif

}  // namespace

CY_TEST_CASE("authored scene material path names unsupported vertex-stage outputs") {
    std::ifstream source(CY_TEST_PROJECT
                         "/samples/05b-editor-window/project/materials/copper_clay.cygraph");
    CY_REQUIRE(source.good());
    std::ostringstream contents;
    contents << source.rdbuf();
    const std::string surface = contents.str();
    auto accepted = graph_diffuse_colour(surface, allocator());
    CY_REQUIRE(accepted.has_value());

    for (std::string_view graph : {kVertexGraph, kInterpolantGraph}) {
        auto rejected = graph_diffuse_colour(graph, allocator());
        CY_REQUIRE_FALSE(rejected.has_value());
        CY_CHECK_EQ(rejected.error().code, ErrorCode::Unsupported);
        CY_CHECK(std::string_view(rejected.error().message).find("vertex-stage material pass") !=
                 std::string_view::npos);
    }
}

#if !(defined(CY_SHADER_SLANG) && CY_SHADER_SLANG)
// Profile and Shipping carry no Slang compiler, which shader-system requires. Without it the
// scene's vertex stages cannot be compiled, so the runtime must refuse them and name the front end
// it lacks rather than return empty stages.
namespace {
void check_vertex_stages_refused_without_slang(
    const rendering::material::CompiledProgram& program) {
    for (const shader::Target target : {shader::Target::Msl, shader::Target::SpirV}) {
        auto stages = compile_scene_material_stages(program, allocator(), target);
        CY_REQUIRE_FALSE(stages.has_value());
        CY_CHECK(std::string_view(stages.error().message).find("Slang") != std::string_view::npos);
    }
}
}  // namespace
#endif

CY_TEST_CASE("authored scene compiles a surface beside its vertex graph") {
    auto refused = graph_diffuse_colour(kSurfaceVertexGraph, allocator());
    CY_REQUIRE_FALSE(refused.has_value());
    auto colour = graph_diffuse_colour(kSurfaceVertexGraph, allocator(), true);
    CY_REQUIRE(colour.has_value());
    CY_CHECK(colour->vertex);
    CY_CHECK_EQ(colour->value.x, doctest::Approx(1.0));
    CY_CHECK_EQ(colour->value.y, doctest::Approx(1.0));
    CY_CHECK_EQ(colour->value.z, doctest::Approx(1.0));
    auto compiled = compile_scene_graph_material(kSurfaceVertexGraph, allocator());
    CY_REQUIRE(compiled.has_value());
    const auto* program = compiled->find(rendering::material::ProgramKind::Primary,
                                         rendering::material::QualityTier::High);
    CY_REQUIRE(program != nullptr);
#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG
    auto stages = compile_scene_material_stages(*program, allocator());
    CY_REQUIRE(stages.has_value());
    CY_CHECK_GT(stages->visible.bytes().size(), 0U);
    CY_CHECK_GT(stages->depth.bytes().size(), 0U);
    CY_CHECK_GT(stages->shadow.bytes().size(), 0U);
    auto spirv = compile_scene_material_stages(*program, allocator(), shader::Target::SpirV);
    CY_REQUIRE(spirv.has_value());
    CY_CHECK_GT(spirv->visible.bytes().size(), 0U);
    CY_CHECK_GT(spirv->depth.bytes().size(), 0U);
    CY_CHECK_GT(spirv->shadow.bytes().size(), 0U);
    CY_CHECK_GT(spirv->fragment.bytes().size(), 0U);
    auto animated = compile_scene_graph_material(time_vertex_graph(), allocator());
    CY_REQUIRE(animated.has_value());
    const auto* animated_program = animated->find(rendering::material::ProgramKind::Primary,
                                                  rendering::material::QualityTier::High);
    CY_REQUIRE(animated_program != nullptr);
    auto animated_stages = compile_scene_material_stages(*animated_program, allocator());
    CY_REQUIRE(animated_stages.has_value());
    CY_CHECK_GT(animated_stages->depth.bytes().size(), 0U);
    Array<char> animated_unit(allocator());
    CY_REQUIRE(assemble_scene_material_unit(*animated_program, animated_unit));
    const std::string_view source(animated_unit.data(), animated_unit.size());
    CY_CHECK(source.find("ctx.attributes.time_seconds = timeSeconds;") != std::string_view::npos);
    const usize current = source.find("let current = sceneMaterialRelative(");
    const usize previous = source.find("let previous = sceneMaterialRelative(");
    const usize previous_point = source.find("let previousPoint =", previous);
    CY_REQUIRE(current != std::string_view::npos);
    CY_REQUIRE(previous != std::string_view::npos);
    CY_REQUIRE(previous_point != std::string_view::npos);
    CY_CHECK(source.substr(current, previous - current).find("sceneMaterialTime());") !=
             std::string_view::npos);
    CY_CHECK(source.substr(previous, previous_point - previous)
                 .find("sceneMaterialTime() - sceneMaterialDelta());") != std::string_view::npos);
#else
    check_vertex_stages_refused_without_slang(*program);
#endif
}

#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG
CY_TEST_CASE("committed sine sway material cooks and renders in its authored scene") {
    const std::string project = std::string(CY_TEST_PROJECT) + "/samples/05b-editor-window/project";
    Array<u8> graph_bytes(allocator());
    CY_REQUIRE(
        assets::fs::read_whole((project + "/materials/issue15_sway.cygraph").c_str(), graph_bytes));
    const std::string_view graph(reinterpret_cast<const char*>(graph_bytes.data()),
                                 graph_bytes.size());
    auto compiled = compile_scene_graph_material(graph, allocator());
    CY_REQUIRE(compiled.has_value());
    const auto* program = compiled->find(rendering::material::ProgramKind::Primary,
                                         rendering::material::QualityTier::High);
    CY_REQUIRE(program != nullptr);
    Array<char> unit(allocator());
    CY_REQUIRE(assemble_scene_material_unit(*program, unit));
    CY_CHECK(std::string_view(unit.data(), unit.size()).find("sin(") != std::string_view::npos);

    Array<u8> world_bytes(allocator());
    CY_REQUIRE(
        assets::fs::read_whole((project + "/worlds/issue15-sway.cyworld").c_str(), world_bytes));
    const std::string_view world_source(reinterpret_cast<const char*>(world_bytes.data()),
                                        world_bytes.size());
    ser::World world(allocator());
    CY_REQUIRE(ser::read_world(world_source, "worlds/issue15-sway.cyworld", world));
    std::string unassigned(world_source);
    constexpr std::string_view assignment = "field 5 \"materials/issue15_sway.cygraph\"";
    const usize at = unassigned.find(assignment);
    CY_REQUIRE_NE(at, std::string::npos);
    if (at == std::string::npos) {
        return;
    }
    unassigned.replace(at, assignment.size(), "field 5 \"\"");
    ser::World baseline(allocator());
    CY_REQUIRE(ser::read_world(unassigned, "worlds/issue15-sway.cyworld", baseline));
    reflect::TypeRegistry types;
    CY_REQUIRE(reflect::register_scene_types(types));
    ser::AuthoringSchema schema(allocator());
    CY_REQUIRE(ser::build_authoring_schema(types, schema));
    CY_REQUIRE(ser::resolve_against(world, schema));
    CY_REQUIRE(ser::resolve_against(baseline, schema));

    (void)rhi::null::register_null_backend();
    rhi::DeviceDescription description;
    description.application_name = "issue 15 committed sway scene";
    rhi::BackendSelection selection;
    auto device = rhi::create_device(allocator(), rhi::kNullBackendName, description, selection);
    CY_REQUIRE(device.has_value());
    {
        AuthoredFrame frame(allocator(), **device);
        CY_REQUIRE(frame.initialize(160, 90, project.c_str()));
        CY_REQUIRE(frame.render(baseline, camera(), true, nullptr, 0.2F));
        std::vector<u64> standard;
        for (const auto& command : rhi::null::command_log(**device)) {
            if (command.kind == rhi::null::CommandKind::BindGraphicsPipeline) {
                standard.push_back(command.handle_bits);
            }
        }
        rhi::null::clear_command_log(**device);
        CY_REQUIRE(frame.render(world, camera(), true, nullptr, 0.2F));
        usize graph_pipelines = 0;
        for (const auto& command : rhi::null::command_log(**device)) {
            if (command.kind == rhi::null::CommandKind::BindGraphicsPipeline &&
                std::ranges::find(standard, command.handle_bits) == standard.end()) {
                ++graph_pipelines;
            }
        }
        CY_CHECK_GE(graph_pipelines, 2U);
    }
    rhi::destroy_device(allocator(), *device);
}
#endif

CY_TEST_CASE("authored scene graph lowers an interpolant into its forward fragment") {
    auto colour = graph_diffuse_colour(kSceneInterpolantGraph, allocator(), true);
    CY_REQUIRE(colour.has_value());
    CY_CHECK(colour->vertex);
    auto compiled = compile_scene_graph_material(kSceneInterpolantGraph, allocator());
    CY_REQUIRE(compiled.has_value());
    const auto* program = compiled->find(rendering::material::ProgramKind::Primary,
                                         rendering::material::QualityTier::High);
    CY_REQUIRE(program != nullptr);
    CY_REQUIRE_EQ(program->module.vertex_interpolants().size(), 1U);
#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG
    auto stages = compile_scene_material_stages(*program, allocator());
    CY_REQUIRE(stages.has_value());
    CY_CHECK_GT(stages->visible.bytes().size(), 0U);
    CY_CHECK_GT(stages->fragment.bytes().size(), 0U);
#else
    check_vertex_stages_refused_without_slang(*program);
#endif
}

CY_TEST_CASE("authored frame refuses nonfinite material animation time") {
    (void)rhi::null::register_null_backend();
    rhi::DeviceDescription description;
    description.application_name = "editor animation time validation";
    rhi::BackendSelection selection;
    auto device = rhi::create_device(allocator(), rhi::kNullBackendName, description, selection);
    CY_REQUIRE(device.has_value());
    {
        AuthoredFrame frame(allocator(), **device);
        CY_REQUIRE(frame.initialize(64, 64, CY_TEST_PROJECT, true, true));
        ser::World empty(allocator());
        CY_REQUIRE(ser::read_world(kEmpty, "worlds/empty.cyworld", empty).has_value());
        const Status rendered =
            frame.render(empty, camera(), true, nullptr, std::numeric_limits<f32>::infinity());
        CY_REQUIRE_FALSE(rendered.has_value());
        CY_CHECK_EQ(rendered.error().code, ErrorCode::InvalidArgument);
        CY_REQUIRE(frame.render(empty, camera(), true, nullptr, 0.0F));
        CY_CHECK_EQ(frame.motion_texels().size(), 64U * 64U);
        usize copies = 0;
        for (const auto& command : rhi::null::command_log(**device)) {
            copies +=
                static_cast<usize>(command.kind == rhi::null::CommandKind::CopyTextureToBuffer);
        }
        CY_CHECK_EQ(copies, 2U);
    }
    rhi::destroy_device(allocator(), *device);
}

namespace {

/// Whether each of `turns` frames of one world dropped its history: 'x' for one that did.
std::string dropped_over(AuthoredFrame& frame, const ser::World& world,
                         const first_light::Camera& view, u32 turns, bool editor_lighting = true) {
    std::string out;
    for (u32 turn = 0; turn < turns; ++turn) {
        CY_REQUIRE(frame.render(world, view, editor_lighting, nullptr, 0.0F));
        out += frame.history_dropped() ? 'x' : '.';
    }
    return out;
}

/// `kShadowScene` with a tint on the block.
std::string tinted_scene(std::string_view tint) {
    const std::string declared =
        edited(kShadowScene, "  field 10 bool \"receives_shadow\" \"\"\n",
               "  field 10 bool \"receives_shadow\" \"\"\n  field 11 vec3 \"tint\" \"\"\n",
               Occurrence::First);
    return edited(declared, "    field 9 true\n",
                  "    field 9 true\n    field 11 " + std::string(tint) + "\n", Occurrence::First);
}

/// What an author or the game changes, against `tinted_scene("1 1 1")`.
struct WorldEdit {
    const char* what;
    std::string text;
    const char* dropped;
};

std::vector<WorldEdit> world_edits() {
    const std::string base = tinted_scene("1 1 1");
    return {
        {"nothing", base, "..."},
        {"a block moved",
         edited(base, "    field 2 0 0 0\n", "    field 2 0.1 0 0\n", Occurrence::First), "..."},
        {"a tint", tinted_scene("1 0.2 0.2"), "x.."},
        {"a light's strength", edited(base, "field 6 100000", "field 6 50000", Occurrence::First),
         "x.."},
        {"a light turned",
         edited(base, "0 0.9238795 0.3826834 0", "0 0.7071068 0.7071068 0", Occurrence::First),
         "x.."},
        {"a shadow off", edited(base, "    field 8 true", "    field 8 false", Occurrence::First),
         "x.."},
        // With no mesh it is not drawn.
        {"an object gone",
         edited(base, "\"samples/05b-editor-window/runtime/tests/assets/plane.cyprim\"", "\"\"",
                Occurrence::First),
         "x.."},
    };
}

void check_world_edits(AuthoredFrame& frame, const ser::AuthoringSchema& schema) {
    ser::World base(allocator());
    read_resolved(tinted_scene("1 1 1"), schema, base);
    CY_CHECK_EQ(dropped_over(frame, base, camera(), 12), std::string("x..........."));
    for (const WorldEdit& edit : world_edits()) {
        CY_TEST_INFO(edit.what);
        ser::World changed(allocator());
        read_resolved(edit.text, schema, changed);
        CY_CHECK_EQ(dropped_over(frame, changed, camera(), 3), std::string(edit.dropped));
        CY_CHECK_EQ(dropped_over(frame, base, camera(), 3), std::string(edit.dropped));
    }
}

/// A game trains a soldier, shows a load, colours a marker: none of it may shake the picture, and
/// what it hid or destroyed is not drawn.
void check_played_edits(AuthoredFrame& frame, const ser::AuthoringSchema& schema) {
    ser::World base(allocator());
    read_resolved(tinted_scene("1 1 1"), schema, base);
    frame.set_playing(true);
    CY_CHECK_EQ(dropped_over(frame, base, camera(), 3).substr(1), std::string(".."));
    for (const WorldEdit& edit : world_edits()) {
        CY_TEST_INFO(edit.what);
        const std::string_view what = edit.what;
        ser::World changed(allocator());
        read_resolved(edit.text, schema, changed);
        const std::string dropped =
            what == "a tint" || what == "an object gone" ? "..." : edit.dropped;
        CY_CHECK_EQ(dropped_over(frame, changed, camera(), 3), dropped);
        CY_CHECK_EQ(dropped_over(frame, base, camera(), 3), dropped);
    }
    const auto drawn = [&] {
        static_cast<void>(dropped_over(frame, base, camera(), 1));
        Array<render::GpuInstance> instances(allocator());
        Array<render::DrawItem> draws(allocator());
        CY_REQUIRE(frame.publish(camera(), instances, draws));
        return instances.size();
    };
    const usize all = drawn();
    for (ser::WorldNode& node : base.nodes()) {
        node.absent = true;
        CY_CHECK_LE(drawn(), all);
    }
    CY_CHECK_EQ(drawn(), 0U);
    for (ser::WorldNode& node : base.nodes()) {
        node.absent = false;
    }
    CY_CHECK_EQ(drawn(), all);
    frame.set_playing(false);
}

void check_camera_changes(AuthoredFrame& frame, const ser::AuthoringSchema& schema) {
    ser::World world(allocator());
    read_resolved(tinted_scene("1 1 1"), schema, world);
    const first_light::Camera view = camera();
    CY_CHECK_EQ(dropped_over(frame, world, view, 3).substr(1), std::string(".."));

    first_light::Camera walked = view;
    walked.position[0] += 0.2;
    CY_CHECK_EQ(dropped_over(frame, world, walked, 2), std::string(".."));
    // A slow pan, and the mouse flicked by three degrees in a frame.
    const auto panned = [](first_light::Camera from, f32 across) {
        from.forward = normalize(normalize(from.forward) + Vec3{across, 0.0F, 0.0F});
        return from;
    };
    CY_CHECK_EQ(dropped_over(frame, world, panned(walked, 0.005F), 2), std::string(".."));
    CY_CHECK_EQ(dropped_over(frame, world, panned(walked, 0.055F), 2), std::string("x."));
    first_light::Camera turned = view;
    turned.forward = Vec3{1.0F, 0.0F, 0.0F};
    CY_CHECK_EQ(dropped_over(frame, world, turned, 2), std::string("x."));
    first_light::Camera far = turned;
    far.position[0] += 6.0;
    CY_CHECK_EQ(dropped_over(frame, world, far, 2), std::string("x."));
    // The same place through another camera, as a cut in the game is.
    frame.look_through(5);
    CY_CHECK_EQ(dropped_over(frame, world, far, 2), std::string("x."));
    // From the editor's view into the game's, which is lit without the studio's fill, and back.
    CY_CHECK_EQ(dropped_over(frame, world, far, 2, false), std::string("x."));
    CY_CHECK_EQ(dropped_over(frame, world, far, 2), std::string("x."));
}

}  // namespace

// The history was once dropped on every frame, which showed the anti-aliasing's camera jitter as a
// shake of the whole viewport. The decision needs no graphics device, so neither does this case.
CY_TEST_CASE("authored frame drops its history when the picture changes and only then") {
    (void)rhi::null::register_null_backend();
    rhi::DeviceDescription description;
    description.application_name = "editor temporal history";
    rhi::BackendSelection selection;
    auto device = rhi::create_device(allocator(), rhi::kNullBackendName, description, selection);
    CY_REQUIRE(device.has_value());
    {
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        AuthoredFrame frame(allocator(), **device);
        CY_REQUIRE(frame.initialize(64, 64, CY_TEST_PROJECT));
        check_world_edits(frame, schema);
        check_played_edits(frame, schema);
        check_camera_changes(frame, schema);
    }
    rhi::destroy_device(allocator(), *device);
}

namespace {

/// A post that is moved, turned a quarter about +Y and stretched along its own X, and below it one
/// of each kind of object the frame places.
constexpr std::string_view kBelowAPost = R"(cyworld 1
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
  field 8 bool "enabled" ""
type 4 runtime "Camera"
  field 9 float "projection.fov_y" ""
  field 10 bool "enabled" ""
node 0 - "test" "Post"
  component 1
    field 1 0 0.70710678 0 0.70710678
    field 2 1 0.5 0
    field 3 2 1 1
node 1 0 "test" "Block"
  component 1
    field 1 0 0 0 1
    field 2 0.5 0 0
    field 3 0.5 1 1
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
node 2 0 "test" "Lamp"
  component 1
    field 1 0 0.38268343 0 0.92387953
    field 2 0 1 0
    field 3 1 1 1
  component 3
    field 5 1
    field 6 5000
    field 7 10
    field 8 true
node 3 0 "test" "Eye"
  component 1
    field 1 0 0 0 1
    field 2 0 0 1
    field 3 1 1 1
  component 4
    field 9 1.1
    field 10 true
)";

/// Where the frame puts what is below the post when the post is `along` from where it was authored.
void check_below_the_post(AuthoredFrame& frame, const ser::World& world, f32 along) {
    const auto near = [along](Vec3 seen, Vec3 authored) {
        return length(seen - authored - Vec3{along, 0.0F, 0.0F}) < 1.0e-3F;
    };
    const first_light::Camera view = camera();
    CY_REQUIRE(frame.render(world, view, false, nullptr, 0.0F));
    Array<render::GpuInstance> instances(allocator());
    Array<render::DrawItem> draws(allocator());
    CY_REQUIRE(frame.publish(view, instances, draws));
    CY_REQUIRE_EQ(instances.size(), 1U);
    Vec3 pivot;
    // The parent's X is the world's -Z, and twice as long.
    CY_REQUIRE(frame.pivot_for(world.nodes()[1].identity, pivot));
    CY_CHECK(near(pivot, Vec3{1.0F, 0.5F, -1.0F}));
    const f32* centre = instances[0].bounds_center;
    CY_CHECK_NEAR(centre[0], 1.0F + along, 1.0e-3F);
    CY_CHECK_NEAR(centre[2], -1.0F - static_cast<f32>(view.position[2]), 1.0e-3F);
    CY_REQUIRE_EQ(frame.light_markers().size(), 1U);
    CY_CHECK(near(frame.light_markers()[0].position, Vec3{1.0F, 1.5F, 0.0F}));
    // The turns add up, and the post's stretch bends neither.
    const f32 diagonal = std::sqrt(0.5F);
    CY_CHECK_NEAR(frame.light_markers()[0].forward.x, -diagonal, 1.0e-3F);
    CY_CHECK_NEAR(frame.light_markers()[0].forward.z, diagonal, 1.0e-3F);
    first_light::Camera game;
    CY_REQUIRE(AuthoredFrame::scene_camera(world, 0, game));
    CY_CHECK_NEAR(game.position[0], 2.0 + static_cast<f64>(along), 1.0e-3);
    CY_CHECK_NEAR(game.position[1], 0.5, 1.0e-3);
    CY_CHECK_NEAR(game.position[2], 0.0, 1.0e-3);
    CY_CHECK_NEAR(game.forward.x, -1.0F, 1.0e-3F);
}

/// What the gizmo of a selection stands on: the objects this frame placed, turned as it drew them.
void check_gizmo_objects(AuthoredFrame& frame, const ser::World& world) {
    const auto turned = [](Quat seen, f32 degrees) {
        return same_rotation(seen, Quat::from_axis_angle(kAxisUp, math::radians(degrees)), 1.0e-3F);
    };
    CY_REQUIRE(frame.render(world, camera()));
    const auto nodes = world.nodes().span();
    std::vector<render::GizmoObject> objects;
    // The lamp, then a folder that has no transform, then the post, as they were selected.
    const std::array<u64, 4> selected{nodes[2].identity, nodes[4].identity, nodes[0].identity,
                                      0xDEADU};
    frame.gizmo_objects(selected, objects);
    CY_REQUIRE_EQ(objects.size(), 2U);
    CY_CHECK(nearly_equal(objects[0].origin, Vec3{1.0F, 1.5F, 0.0F}, 1.0e-3F));
    CY_CHECK(turned(objects[0].rotation, 135.0F));
    CY_CHECK(turned(objects[0].above, 90.0F));
    CY_CHECK(nearly_equal(objects[1].origin, Vec3{1.0F, 0.5F, 0.0F}, 1.0e-3F));
    CY_CHECK(turned(objects[1].above, 0.0F));
    // Alone, the folder has a gizmo where it is.
    frame.gizmo_objects(Span<const u64>(&selected[1], 1), objects);
    CY_REQUIRE_EQ(objects.size(), 1U);
    CY_CHECK(turned(objects[0].above, 90.0F));
}

/// What the packaged game does too: a session over the world, and this frame over what it stores.
void check_played_below_the_post(AuthoredFrame& frame, const ser::AuthoringSchema& schema) {
    ser::World world(allocator());
    read_resolved(kBelowAPost, schema, world);
    check_below_the_post(frame, world, 0.0F);

    const auto made = physics::reference::create_server(allocator());
    CY_REQUIRE(made.has_value());
    CY_REQUIRE((*made)->initialize().has_value());
    {
        gameplay::PlaySession session(allocator(), world);
        gameplay::PlayConfiguration configuration;
        configuration.physics = *made;
        configuration.schema = &schema;
        CY_REQUIRE(session.enter(configuration).has_value());
        std::string dropped;
        for (u32 tick = 0; tick < 4; ++tick) {
            CY_REQUIRE(session.tick().has_value());
            check_below_the_post(frame, world, 0.0F);
            dropped += frame.history_dropped() ? 'x' : '.';
        }
        // Nothing moved when Play began, and nothing has since.
        CY_CHECK_EQ(dropped, std::string("...."));

        const scene::Node post =
            session.tree()->node(session.entity_for(world.nodes()[0].identity));
        Transform moved = post.local_transform();
        moved.translation.x += 0.75F;
        CY_REQUIRE(post.set_local_transform(moved).has_value());
        CY_REQUIRE(session.tick().has_value());
        check_below_the_post(frame, world, 0.75F);
        CY_REQUIRE(session.stop().has_value());
        CY_CHECK(session.report().restored_exactly);
        check_below_the_post(frame, world, 0.0F);
    }
    (*made)->shutdown();
    physics::reference::destroy_server(*made, allocator());
}

}  // namespace

// REGRESSION. A packaged game showed the frame from the device and had all of it copied to the host
// as well, every frame.
CY_TEST_CASE("authored frame copies its picture back only for who looks at it") {
    (void)rhi::null::register_null_backend();
    rhi::DeviceDescription description;
    description.application_name = "editor frame shown and not read";
    rhi::BackendSelection selection;
    auto device = rhi::create_device(allocator(), rhi::kNullBackendName, description, selection);
    CY_REQUIRE(device.has_value());
    {
        AuthoredFrame frame(allocator(), **device);
        CY_REQUIRE(frame.initialize(64, 64, CY_TEST_PROJECT));
        ser::World empty(allocator());
        CY_REQUIRE(ser::read_world(kEmpty, "worlds/empty.cyworld", empty).has_value());
        const auto copies = [&device]() {
            usize count = 0;
            for (const auto& command : rhi::null::command_log(**device)) {
                count +=
                    static_cast<usize>(command.kind == rhi::null::CommandKind::CopyTextureToBuffer);
            }
            return count;
        };
        CY_REQUIRE(frame.render(empty, camera()));
        CY_CHECK_EQ(frame.pixels().size(), 64U * 64U);
        CY_CHECK_GT(frame.recorded().passes, 0U);
        const usize kept = copies();
        CY_CHECK_GT(kept, 0U);

        frame.keep_pixels(false);
        CY_REQUIRE(frame.render(empty, camera()));
        CY_CHECK(frame.pixels().empty());
        CY_CHECK_FALSE(frame.output().is_null());
        CY_CHECK_EQ(copies(), kept);

        frame.keep_pixels(true);
        CY_REQUIRE(frame.render(empty, camera()));
        CY_CHECK_EQ(frame.pixels().size(), 64U * 64U);
        CY_CHECK_GT(copies(), kept);
    }
    rhi::destroy_device(allocator(), *device);
}

CY_TEST_CASE("authored frame draws what is below another object in one place, edited or played") {
    (void)rhi::null::register_null_backend();
    rhi::DeviceDescription description;
    description.application_name = "editor objects below another";
    rhi::BackendSelection selection;
    auto device = rhi::create_device(allocator(), rhi::kNullBackendName, description, selection);
    CY_REQUIRE(device.has_value());
    {
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        AuthoredFrame frame(allocator(), **device);
        CY_REQUIRE(frame.initialize(64, 64, CY_TEST_PROJECT));
        check_played_below_the_post(frame, schema);
        ser::World world(allocator());
        read_resolved(std::string(kBelowAPost) + "node 4 0 \"test\" \"Folder\"\n", schema, world);
        check_gizmo_objects(frame, world);
    }
    rhi::destroy_device(allocator(), *device);
}

// A cooked material whose base colour samples a cooked texture, in a project of its own: the block
// primitive, the material, and the texture payload under test, all in `.cy/cooked/` as the importer
// leaves them.
constexpr std::string_view kTexturedBlock = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
  field 5 text "material" ""
node 0 - "test" "Textured Block"
  component 1
    field 1 0 0 0 1
    field 2 0 0 0
    field 3 1 1 1
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
    field 5 "textured"
)";

/// The importer's texture header: version, format, encoded, sRGB, width, height, mip count.
struct CookedTextureHeader {
    u16 format = 3;  // `import::TextureFormat::RGBA8`
    bool encoded = false;
    u32 extent = 4;
};

/// What `AuthoredFrame::render` makes of a block whose material samples `pixels` under `header`.
Status render_textured_block(const CookedTextureHeader& header, usize pixel_bytes) {
    static u32 counter = 0;
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() /
        ("cy-authored-texture-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
         std::to_string(counter++));
    std::filesystem::create_directories(root / ".cy" / "cooked");
    std::filesystem::create_directories(root / "content" / "beauty" / "meshes");
    std::filesystem::copy_file(
        std::filesystem::path(CY_TEST_PROJECT) / "content/beauty/meshes/block.cyprim",
        root / "content/beauty/meshes/block.cyprim");
    const auto write_cooked = [&root](const char* name, assets::AssetKind kind,
                                      const std::vector<u8>& payload) {
        Array<u8> cooked(allocator());
        CY_REQUIRE(assets::write_cooked_asset(kind, assets::VariantKey{},
                                              Span<const u8>(payload.data(), payload.size()),
                                              cooked)
                       .has_value());
        const std::string path = (root / ".cy" / "cooked" / name).string();
        CY_REQUIRE(
            assets::fs::write_atomic(path.c_str(), cooked.data(), cooked.size()).has_value());
    };

    std::vector<u8> texture;
    put_u32(texture, 1);  // `import::CookedTexture::kVersion`
    texture.push_back(static_cast<u8>(header.format & 0xFFU));
    texture.push_back(static_cast<u8>(header.format >> 8U));
    texture.push_back(header.encoded ? 1U : 0U);
    texture.push_back(1U);  // sRGB
    put_u32(texture, header.extent);
    put_u32(texture, header.extent);
    put_u32(texture, 1);
    texture.resize(texture.size() + pixel_bytes, 0x80U);
    const AssetId texture_id(0x7465787475726564ULL, 0x626c6f636b000001ULL);
    char texture_name[AssetId::kTextLength + 1] = {};
    (void)texture_id.format(texture_name);
    write_cooked((std::string(texture_name) + ".cyasset").c_str(), assets::AssetKind::Texture,
                 texture);

    import::StandardMaterial material;
    material.metallic = 0.0F;
    material.map(import::StandardMap::BaseColor).texture = texture_id;
    Array<u8> material_payload(allocator());
    CY_REQUIRE(import::write_cooked_material(material, material_payload).has_value());
    write_cooked("textured.cyasset", assets::AssetKind::Material,
                 std::vector<u8>(material_payload.data(),
                                 material_payload.data() + material_payload.size()));

    reflect::TypeRegistry registry;
    CY_REQUIRE(reflect::register_scene_types(registry));
    ser::AuthoringSchema schema(allocator());
    CY_REQUIRE(ser::build_authoring_schema(registry, schema));
    ser::World world(allocator());
    read_resolved(kTexturedBlock, schema, world);

    (void)rhi::null::register_null_backend();
    rhi::DeviceDescription description;
    description.application_name = "editor authored cooked texture";
    rhi::BackendSelection selection;
    auto device = rhi::create_device(allocator(), rhi::kNullBackendName, description, selection);
    CY_REQUIRE(device.has_value());
    Status rendered = ok();
    {
        AuthoredFrame frame(allocator(), **device);
        CY_REQUIRE(frame.initialize(64, 64, root.string().c_str(), true, true));
        rendered = frame.render(world, camera(), true, nullptr, 0.0F);
        // A material that cannot be drawn is the object's problem, and the picture goes on.
        if (rendered && !frame.material_problems().empty()) {
            rendered = Status(make_unexpected(
                Error{ErrorCode::InvalidArgument, "the material was reported as undrawable", 0}));
        }
    }
    rhi::destroy_device(allocator(), *device);
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    return rendered;
}

// The authored frame reads a cooked texture with the runtime's own decoder, so it takes every
// payload the importer writes. It used to decode the header itself and accepted only RGBA8 and
// encoded BC7, refusing the unencoded payload the importer writes for a format it names but cannot
// yet produce — a mobile cook's ASTC, a desktop HDR's BC6H — although that payload is RGBA8 by the
// importer's own rule and the runtime's hot-reload path samples it.
CY_TEST_CASE("authored frame samples every cooked texture the importer writes") {
    constexpr usize kRgba8Bytes = usize{4} * 4U * 4U;
    constexpr usize kOneBc7Block = 16;

    CY_CHECK(render_textured_block({}, kRgba8Bytes).has_value());
    CY_CHECK(render_textured_block({.format = 5, .encoded = true}, kOneBc7Block).has_value());
    // Named ASTC 4x4 and BC6H, cooked without their encoders: the levels are RGBA8.
    CY_CHECK(render_textured_block({.format = 9, .encoded = false}, kRgba8Bytes).has_value());
    CY_CHECK(render_textured_block({.format = 8, .encoded = false}, kRgba8Bytes).has_value());

    // And what it must still refuse: levels short of their header, and a block format the device
    // has no texture format for here.
    CY_CHECK_FALSE(render_textured_block({}, kRgba8Bytes - 1).has_value());
    CY_CHECK_FALSE(render_textured_block({.format = 6, .encoded = true}, kOneBc7Block).has_value());
}

#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG
CY_TEST_CASE("authored scene binds weather wind for a vertex field graph") {
    (void)rhi::null::register_null_backend();
    rhi::DeviceDescription description;
    description.application_name = "editor field preview validation";
    rhi::BackendSelection selection;
    auto device = rhi::create_device(allocator(), rhi::kNullBackendName, description, selection);
    CY_REQUIRE(device.has_value());
    {
        AuthoredFrame frame(allocator(), **device);
        CY_REQUIRE(frame.initialize(64, 64, CY_TEST_PROJECT));
        const std::string field_graph =
            edited(kSurfaceVertexGraph,
                   "node 5 \"material.constant\" v1 {\n"
                   "    prop \"type\" : \"name\" = \"float3\"\n"
                   "    prop \"value\" : \"vec4\" = (0, 0.25, 0, 0, 0)\n}\n",
                   "node 5 \"material.field\" v1 {\n"
                   "    prop \"symbol\" : \"name\" = \"wind\"\n"
                   "    prop \"type\" : \"name\" = \"float3\"\n}\n",
                   Occurrence::First);
        constexpr std::string_view reference =
            "samples/05b-editor-window/project/materials/copper_clay.cygraph";
        Array<u8> graph_bytes(allocator());
        CY_REQUIRE(assets::fs::read_whole(
            (std::string(CY_TEST_PROJECT) + "/" + std::string(reference)).c_str(), graph_bytes));
        const std::string graph_source(reinterpret_cast<const char*>(graph_bytes.data()),
                                       graph_bytes.size());
        CY_REQUIRE(frame.preview(reference, graph_source));
        std::string unbound = field_graph;
        const usize symbol = unbound.find("= \"wind\"");
        CY_REQUIRE_NE(symbol, std::string::npos);
        unbound.replace(symbol, std::string_view("= \"wind\"").size(), "= \"moisture\"");
        const Status refused = frame.preview(reference, unbound);
        CY_REQUIRE_FALSE(refused.has_value());
        CY_CHECK_EQ(refused.error().code, ErrorCode::Unsupported);
        CY_REQUIRE(frame.preview(reference, field_graph));
        auto compiled = compile_scene_graph_material(field_graph, allocator());
        CY_REQUIRE(compiled.has_value());
        const auto* program = compiled->find(rendering::material::ProgramKind::Primary,
                                             rendering::material::QualityTier::High);
        CY_REQUIRE(program != nullptr);
        auto msl = compile_scene_material_stages(*program, allocator(), shader::Target::Msl);
        CY_REQUIRE(msl.has_value());
        CY_CHECK_FALSE(msl->visible.bytes().empty());
        ser::World world(allocator());
        CY_REQUIRE(ser::read_world(kGraphMaterial, "worlds/graph.cyworld", world).has_value());
        reflect::TypeRegistry types;
        CY_REQUIRE(reflect::register_scene_types(types));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(types, schema));
        CY_REQUIRE(ser::resolve_against(world, schema).has_value());
        CY_REQUIRE(frame.render(world, camera()));
        auto moved = camera();
        moved.position[0] += 1024.0;
        CY_REQUIRE(frame.render(world, moved));
    }
    rhi::destroy_device(allocator(), *device);
}

CY_TEST_CASE("authored scene selects compiled vertex pipelines for its graph material") {
    (void)rhi::null::register_null_backend();
    rhi::DeviceDescription description;
    description.application_name = "editor scene vertex graph null regression";
    rhi::BackendSelection selection;
    auto device = rhi::create_device(allocator(), rhi::kNullBackendName, description, selection);
    CY_REQUIRE(device.has_value());
    {
        AuthoredFrame frame(allocator(), **device);
        CY_REQUIRE(frame.initialize(160, 90, CY_TEST_PROJECT));
        ser::World world(allocator());
        CY_REQUIRE(ser::read_world(kGraphMaterial, "worlds/graph.cyworld", world).has_value());
        reflect::TypeRegistry types;
        CY_REQUIRE(reflect::register_scene_types(types));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(types, schema));
        CY_REQUIRE(ser::resolve_against(world, schema).has_value());
        const first_light::Camera view = camera();
        CY_REQUIRE(frame.render(world, view));
        std::vector<u64> standard;
        for (const auto& command : rhi::null::command_log(**device)) {
            if (command.kind == rhi::null::CommandKind::BindGraphicsPipeline) {
                standard.push_back(command.handle_bits);
            }
        }
        const std::string reference =
            "samples/05b-editor-window/project/materials/copper_clay.cygraph";
        CY_REQUIRE(frame.preview(reference, kSurfaceVertexGraph));
        rhi::null::clear_command_log(**device);
        const Status rendered = frame.render(world, view);
        if (!rendered) {
            std::fprintf(stderr, "scene vertex graph: %s\n", rendered.error().message);
        }
        CY_REQUIRE(rendered);
        std::vector<u64> selected;
        for (const auto& command : rhi::null::command_log(**device)) {
            if (command.kind == rhi::null::CommandKind::BindGraphicsPipeline &&
                std::ranges::find(standard, command.handle_bits) == standard.end()) {
                selected.push_back(command.handle_bits);
            }
        }
        CY_CHECK_GE(selected.size(), 2U);

        const u64 identity = world.nodes()[0].identity;
        rendering::pipeline::InstanceTransform previous;
        CY_REQUIRE(frame.previous_material_transform(identity, previous));
        CY_CHECK_EQ(previous.row0[3], doctest::Approx(-view.position[0]));
        CY_CHECK_EQ(previous.tint[0], 1.0F);
        CY_CHECK_EQ(previous.tint[1], 1.0F);
        CY_CHECK_EQ(previous.tint[2], 1.0F);
        CY_CHECK_EQ(previous.tint[3], 1.0F);
        const std::string moved_source =
            edited(kGraphMaterial, "field 2 0 0 0", "field 2 2 0 0", Occurrence::First);
        ser::World moved(allocator());
        CY_REQUIRE(ser::read_world(moved_source, "worlds/graph.cyworld", moved).has_value());
        CY_REQUIRE(ser::resolve_against(moved, schema).has_value());
        CY_REQUIRE(frame.render(moved, view));
        CY_REQUIRE(frame.previous_material_transform(identity, previous));
        CY_CHECK_EQ(previous.row0[3], doctest::Approx(-view.position[0]));
        CY_REQUIRE(frame.render(moved, view));
        CY_REQUIRE(frame.previous_material_transform(identity, previous));
        CY_CHECK_EQ(previous.row0[3], doctest::Approx(2.0 - view.position[0]));
        first_light::Camera moved_view = view;
        moved_view.position[0] += 1.0;
        CY_REQUIRE(frame.render(moved, moved_view));
        CY_REQUIRE(frame.previous_material_transform(identity, previous));
        CY_CHECK_EQ(previous.row0[3], doctest::Approx(2.0 - view.position[0]));
        CY_REQUIRE(frame.render(moved, moved_view));
        CY_REQUIRE(frame.previous_material_transform(identity, previous));
        CY_CHECK_EQ(previous.row0[3], doctest::Approx(2.0 - moved_view.position[0]));

        const std::string two_objects =
            std::string(kGraphMaterial) + R"(node 1 - "test" "Second Block"
  component 1
    field 1 0 0 0 1
    field 2 4 0 0
    field 3 1 1 1
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
    field 5 "samples/05b-editor-window/project/materials/copper_clay.cygraph"
)";
        ser::World pair(allocator());
        CY_REQUIRE(ser::read_world(two_objects, "worlds/graph.cyworld", pair).has_value());
        CY_REQUIRE(ser::resolve_against(pair, schema).has_value());
        CY_REQUIRE(frame.render(pair, view));
        const u64 second_identity = pair.nodes()[1].identity;
        CY_REQUIRE(frame.previous_material_transform(second_identity, previous));
        CY_CHECK_EQ(previous.row0[3], doctest::Approx(4.0 - view.position[0]));
        const std::string moved_pair_source =
            edited(two_objects, "field 2 0 0 0", "field 2 2 0 0", Occurrence::First);
        ser::World moved_pair(allocator());
        CY_REQUIRE(
            ser::read_world(moved_pair_source, "worlds/graph.cyworld", moved_pair).has_value());
        CY_REQUIRE(ser::resolve_against(moved_pair, schema).has_value());
        CY_REQUIRE(frame.render(moved_pair, view));
        CY_REQUIRE(frame.previous_material_transform(identity, previous));
        CY_CHECK_EQ(previous.row0[3], doctest::Approx(-view.position[0]));
        CY_REQUIRE(frame.previous_material_transform(second_identity, previous));
        CY_CHECK_EQ(previous.row0[3], doctest::Approx(4.0 - view.position[0]));

        const std::string changed = edited(kSurfaceVertexGraph, "0.25", "0.75", Occurrence::First);
        CY_REQUIRE(frame.preview(reference, changed));
        rhi::null::clear_command_log(**device);
        CY_REQUIRE(frame.render(world, view));
        CY_REQUIRE(frame.previous_material_transform(identity, previous));
        CY_CHECK_EQ(previous.row0[3], doctest::Approx(-view.position[0]));
        u32 rebuilt = 0;
        for (const auto& command : rhi::null::command_log(**device)) {
            if (command.kind == rhi::null::CommandKind::BindGraphicsPipeline &&
                std::ranges::find(standard, command.handle_bits) == standard.end() &&
                std::ranges::find(selected, command.handle_bits) == selected.end()) {
                ++rebuilt;
            }
        }
        CY_CHECK_GE(rebuilt, 2U);

        CY_REQUIRE(frame.preview(reference, kSceneInterpolantGraph));
        rhi::null::clear_command_log(**device);
        CY_REQUIRE(frame.render(world, view));
        u32 interpolated_draws = 0;
        for (const auto& command : rhi::null::command_log(**device)) {
            if (command.kind == rhi::null::CommandKind::BindGraphicsPipeline &&
                std::ranges::find(standard, command.handle_bits) == standard.end()) {
                ++interpolated_draws;
            }
        }
        CY_CHECK_GE(interpolated_draws, 2U);

        std::ifstream saved_file(std::string(CY_TEST_PROJECT) + "/" + reference);
        CY_REQUIRE(saved_file.good());
        std::string saved;
        for (char character; saved_file.get(character);) {
            saved.push_back(character);
        }
        CY_REQUIRE(frame.preview(reference, saved));
        rhi::null::clear_command_log(**device);
        const Status restored = frame.render(world, view);
        if (!restored) {
            std::fprintf(stderr, "scene restored to its saved graph: %s\n",
                         restored.error().message);
        }
        CY_REQUIRE(restored);
        CY_CHECK_FALSE(frame.previous_material_transform(identity, previous));
        u32 restored_variants = 0;
        for (const auto& command : rhi::null::command_log(**device)) {
            if (command.kind == rhi::null::CommandKind::BindGraphicsPipeline &&
                std::ranges::find(standard, command.handle_bits) == standard.end()) {
                ++restored_variants;
            }
        }
        CY_CHECK_EQ(restored_variants, 0U);
    }
    rhi::destroy_device(allocator(), *device);
}
#endif

// The saved issue 15 world must produce a visible native frame when opened directly.
#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG
CY_TEST_CASE("committed sine sway scene publishes mesh draws and nonblack native pixels") {
    register_backend();
    rhi::Device* native = native_frame_device("committed editor sine sway scene");
    if (native == nullptr) {
        return;
    }

    const std::string project = std::string(CY_TEST_PROJECT) + "/samples/05b-editor-window/project";
    reflect::TypeRegistry types;
    CY_REQUIRE(reflect::register_scene_types(types));
    ser::AuthoringSchema schema(allocator());
    CY_REQUIRE(ser::build_authoring_schema(types, schema));
    {
        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(192, 128, project.c_str()));
        constexpr std::string_view reference = "worlds/issue15-sway.cyworld";
        Array<u8> bytes(allocator());
        CY_REQUIRE(assets::fs::read_whole((project + "/" + std::string(reference)).c_str(), bytes));
        ser::World world(allocator());
        CY_REQUIRE(ser::read_world(
            std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), reference,
            world));
        CY_REQUIRE(ser::resolve_against(world, schema));
        CY_REQUIRE(frame.prepare_world(world));
        const first_light::Camera view = camera();
        CY_REQUIRE(frame.render(world, view, true, nullptr, 0.2F));
        Array<render::GpuInstance> instances(allocator());
        Array<render::DrawItem> draws(allocator());
        CY_REQUIRE(frame.publish(view, instances, draws));
        const usize visible = std::count_if(frame.pixels().begin(), frame.pixels().end(),
                                            [](u32 pixel) { return (pixel & 0x00FF'FFFFU) != 0; });
        const usize coloured =
            std::count_if(frame.pixels().begin(), frame.pixels().end(), [](u32 pixel) {
                const u32 red = pixel & 0xFFU;
                const u32 green = (pixel >> 8U) & 0xFFU;
                const u32 blue = (pixel >> 16U) & 0xFFU;
                return std::max({red, green, blue}) - std::min({red, green, blue}) > 8U;
            });
        std::fprintf(stderr,
                     "issue15-sway: %zu mesh instance(s), %zu draw(s), %zu nonblack, %zu coloured "
                     "pixel(s)\n",
                     instances.size(), draws.size(), visible, coloured);
        CY_CHECK_GE(instances.size(), 2U);
        CY_CHECK_GE(draws.size(), 2U);
        CY_CHECK_GT(visible, 100U);
        CY_CHECK_GT(coloured, 100U);
    }
    rhi::destroy_device(allocator(), native);
}
#endif

// One device and one frame for every stage: the stages run in this order against the same frame,
// so each one also shows the frame carries nothing over from the scene before it.
CY_TEST_CASE("authored native frame renders a mesh and publishes its transformed bounds") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }

    {
        AuthoredFrame frame(allocator(), *native);
        const auto initialized = frame.initialize(192, 128, CY_TEST_PROJECT);
        if (!initialized) {
            std::fprintf(stderr, "AuthoredFrame initialize: %s\n", initialized.error().message);
        }
        CY_REQUIRE(initialized);
        BaseWorlds worlds;
        read_base_worlds(worlds);
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        resolve_base_worlds(worlds, schema);
        const first_light::Camera view = camera();

        check_mesh_and_bounds(frame, worlds, view);
        check_scene_camera(frame, worlds, view);
        check_point_light(frame, worlds, view);
        check_directional_light(frame, schema, view);
        check_shadows(frame, schema, view);
        check_graph_material(frame, view);
        check_area_light(frame, schema, view);
#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG
        check_graph_displacement_matches_cpu(schema, view);
        check_graph_motion_matches_cpu(schema, view);
#endif
    }
    rhi::destroy_device(allocator(), native);
}

// A case and a frame of its own: the terrain's frames would otherwise advance the temporal history
// the lighting and shadow checks above compare against.
CY_TEST_CASE("authored native frame draws the terrain the engine evaluated for the editor") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    {
        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(kTerrainShotWidth, kTerrainShotHeight, CY_TEST_PROJECT));
        check_editor_terrain(frame);
        check_terrain_changes(frame);
    }
    rhi::destroy_device(allocator(), native);
}

namespace {

constexpr u32 kStillWidth = 384;
constexpr u32 kStillHeight = 256;

/// The mean change of a colour channel between two pictures, of 255.
f64 mean_change(Span<const u32> before, Span<const u32> after) {
    CY_REQUIRE_EQ(before.size(), after.size());
    u64 sum = 0;
    for (usize pixel = 0; pixel < before.size(); ++pixel) {
        for (u32 shift = 0; shift < 24; shift += 8) {
            const auto lhs = static_cast<i32>((before[pixel] >> shift) & 0xFFU);
            const auto rhs = static_cast<i32>((after[pixel] >> shift) & 0xFFU);
            sum += static_cast<u64>(std::abs(lhs - rhs));
        }
    }
    return static_cast<f64>(sum) / static_cast<f64>(before.size() * 3U);
}

/// The mean change from each frame to the next over one turn of the camera's jitter, once the
/// history has had time to settle. `before` runs ahead of every frame.
template <class Before>
f64 flicker(AuthoredFrame& frame, const ser::World& world, Before&& before) {
    constexpr u32 kSettle = 24;
    constexpr u32 kTurn = rendering::JitterConfig{}.length;
    Array<u32> last(allocator());
    f64 total = 0.0;
    for (u32 turn = 0; turn < kSettle + kTurn; ++turn) {
        before();
        CY_REQUIRE(frame.render(world, camera(), true, nullptr, 0.0F));
        CY_CHECK_EQ(frame.history_dropped(), turn == 0);
        if (turn >= kSettle) {
            total += mean_change(last.span(), frame.pixels());
        }
        last.clear();
        CY_REQUIRE(last.append(frame.pixels()));
    }
    return total / kTurn;
}

/// The same view with its history dropped on every frame: how much the raw jitter moves it.
f64 raw_flicker(AuthoredFrame& frame, const ser::World& world) {
    u64 camera_name = 1;
    Array<u32> last(allocator());
    f64 total = 0.0;
    constexpr u32 kTurn = rendering::JitterConfig{}.length;
    for (u32 turn = 0; turn <= kTurn; ++turn) {
        frame.look_through(++camera_name);
        CY_REQUIRE(frame.render(world, camera(), true, nullptr, 0.0F));
        CY_REQUIRE(frame.history_dropped());
        if (turn > 0) {
            total += mean_change(last.span(), frame.pixels());
        }
        last.clear();
        CY_REQUIRE(last.append(frame.pixels()));
    }
    return total / kTurn;
}

/// A block that crossed the view stands where one that never moved does, with nothing behind it.
void check_no_trail(AuthoredFrame& frame, const ser::AuthoringSchema& schema) {
    constexpr u32 kSteps = 24;
    ser::World world(allocator());
    for (u32 step = 0; step < kSteps; ++step) {
        const f32 across = -1.2F + (0.05F * static_cast<f32>(step));
        const std::string place = "    field 2 " + std::to_string(across) + " 0 0\n";
        ser::World moved(allocator());
        read_resolved(edited(kShadowScene, "    field 2 0 0 0\n", place, Occurrence::First), schema,
                      moved);
        CY_REQUIRE(frame.render(moved, camera(), true, nullptr, 0.0F));
        if (step + 1 == kSteps) {
            read_resolved(edited(kShadowScene, "    field 2 0 0 0\n", place, Occurrence::First),
                          schema, world);
        }
    }
    CY_CHECK_FALSE(frame.history_dropped());
    Array<u32> arrived(allocator());
    CY_REQUIRE(arrived.append(frame.pixels()));
    for (u32 turn = 0; turn < kSteps; ++turn) {
        CY_REQUIRE(frame.render(world, camera(), true, nullptr, 0.0F));
    }
    const usize left = differing_beyond(arrived.span(), frame.pixels(), 24);
    std::fprintf(stderr, "a block that moved: %zu of %zu pixels off by over 24/255\n", left,
                 arrived.size());
    CY_CHECK_LT(left, arrived.size() / 200U);
}

}  // namespace

CY_TEST_CASE("authored native frame holds a still view still") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    {
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        ser::World world(allocator());
        read_resolved(kShadowScene, schema, world);
        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(kStillWidth, kStillHeight, CY_TEST_PROJECT));
        const f64 still = flicker(frame, world, [] {});
        const f64 raw = raw_flicker(frame, world);
        std::fprintf(stderr, "a still view changes by %.4f/255 a frame, %.4f without history\n",
                     still, raw);
        CY_CHECK_GT(raw, 0.0);
        CY_CHECK_LT(still, raw * 0.5);
        check_no_trail(frame, schema);
    }
    rhi::destroy_device(allocator(), native);
}

#if defined(CY_EDITOR_HAS_ANIMATION)
namespace {

constexpr u32 kAnimationShotWidth = 480;
constexpr u32 kAnimationShotHeight = 360;

std::string animation_graph() {
    std::ifstream input(std::string(CY_TEST_PROJECT) +
                            "/src/editor_backend/tests/data/animation_locomotion_v1.cyanimgraph",
                        std::ios::binary);
    CY_REQUIRE(input.good());
    std::ostringstream text;
    text << input.rdbuf();
    return text.str();
}

/// `animation.preview.set` for the acceptance graph: the walk clip (node 3) alone, or the state
/// machine with `moving` raised, at `time`.
void preview_at(editor::AnimationPreview& preview, const std::string& graph, u64 focus, f32 time) {
    std::vector<u8> request;
    put_u32(request, 1);
    put_u32(request, static_cast<u32>(graph.size()));
    request.insert(request.end(), graph.begin(), graph.end());
    for (u32 byte = 0; byte < 8; ++byte) {
        request.push_back(static_cast<u8>((focus >> (byte * 8U)) & 0xFFU));
    }
    put_f32(request, time);
    request.push_back(0);
    put_u32(request, focus == 0 ? 1U : 0U);
    if (focus == 0) {
        put_u32(request, 6);
        for (const char letter : std::string_view("moving")) {
            request.push_back(static_cast<u8>(letter));
        }
        put_f32(request, 1.0F);
    }
    Array<u8> reply(allocator());
    const editor::AnimationRefusal refusal = editor::answer_animation(
        &preview, "animation.preview.set", {request.data(), request.size()}, reply);
    CY_REQUIRE_MESSAGE(!refusal.refused(), refusal.code, ": ", refusal.detail);
}

/// What the runtime hands the frame: the character's mesh and the matrices the engine evaluated.
SkinnedPreview drawn_preview(const editor::AnimationPreview& preview) {
    SkinnedPreview drawn;
    drawn.mesh_identity = 1;
    drawn.positions = preview.mesh().positions.span();
    drawn.normals = preview.mesh().normals.span();
    drawn.joints = preview.mesh().joints.span();
    drawn.weights = preview.mesh().weights.span();
    drawn.indices = preview.mesh().indices.span();
    drawn.matrices = preview.skinning_matrices();
    return drawn;
}

// With CY_ANIMATION_VIEWPORT_SHOT naming a directory, photograph the previewed walk and the state
// machine as the viewport draws them: how `docs/design/images/editor-animation-viewport-*.png`
// are made.
void write_animation_shot(const AuthoredFrame& frame, const char* name) {
    const char* directory = std::getenv("CY_ANIMATION_VIEWPORT_SHOT");
    if (directory == nullptr || directory[0] == '\0') {
        return;
    }
#    if defined(CY_EDITOR_WINDOW_HAS_GOLDEN)
    const std::string path = std::string(directory) + "/" + name;
    render_test::Image shot(allocator());
    CY_REQUIRE(render_test::adopt(shot, frame.pixels(), kAnimationShotWidth, kAnimationShotHeight)
                   .has_value());
    CY_REQUIRE(render_test::write_png(path.c_str(), shot).has_value());
    std::fprintf(stderr, "wrote %s\n", path.c_str());
#    else
    (void)frame;
    (void)name;
    std::fprintf(stderr, "CY_ANIMATION_VIEWPORT_SHOT: this build has no PNG encoder\n");
#    endif
}

}  // namespace

// Issue #29, the animation panel: the character the engine posed is drawn skinned in the viewport,
// a scrub redraws it in the new pose, and stopping the preview leaves the frame as it was.
CY_TEST_CASE("authored native frame draws the animation preview the engine posed") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    // ONLY VULKAN HAS DRAWN SKINNED PIPELINES (issue #76), and AuthoredFrame says so: on Metal the
    // frame declares no skinned preview and refuses one rather than drawing nothing. This suite
    // reached that branch only once hosted macOS runners exposed a usable Metal device (macos-15);
    // on macos-14 `native_frame_device` found none and the case returned above.
    if (kNativeBackend != rhi::BackendKind::Vulkan) {
        {
            AuthoredFrame frame(allocator(), *native);
            CY_REQUIRE(frame.initialize(kAnimationShotWidth, kAnimationShotHeight, CY_TEST_PROJECT,
                                        /*temporal=*/false));
            CY_CHECK_FALSE(frame.skinned_preview_supported());
            editor::AnimationPreview preview(allocator());
            CY_REQUIRE(preview.initialize());
            preview_at(preview, animation_graph(), 3, 0.0F);
            SkinnedPreview drawn = drawn_preview(preview);
            const Status refused = frame.set_skinned_preview(&drawn);
            CY_CHECK_FALSE(refused);
            CY_CHECK_EQ(refused.error().code, ErrorCode::Unsupported);
            CY_CHECK_EQ(frame.skinned_draws(), 0U);
        }
        rhi::destroy_device(allocator(), native);
        return;
    }
    {
        AuthoredFrame frame(allocator(), *native);
        // No temporal accumulation: a frame is then a function of the pose alone, so drawing one
        // pose twice gives one picture and a different pose gives another.
        CY_REQUIRE(frame.initialize(kAnimationShotWidth, kAnimationShotHeight, CY_TEST_PROJECT,
                                    /*temporal=*/false));
        CY_REQUIRE_MESSAGE(frame.skinned_preview_supported(),
                           "a Vulkan frame has skinned pipelines (issue #76)");
        BaseWorlds worlds;
        read_base_worlds(worlds);
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        resolve_base_worlds(worlds, schema);
        // Three quarters on, so a leg's swing about the body's x axis shows.
        first_light::Camera view = camera();
        view.position[0] = 2.0;
        view.position[1] = 1.5;
        view.position[2] = 2.9;
        view.forward = normalize(Vec3{0.0F, 0.85F, 0.0F} - Vec3{2.0F, 1.5F, 2.9F});

        CY_REQUIRE(frame.render(worlds.empty, view));
        Array<u32> blank(allocator());
        CY_REQUIRE(blank.append(frame.pixels()));

        editor::AnimationPreview preview(allocator());
        CY_REQUIRE(preview.initialize());
        const std::string graph = animation_graph();
        preview_at(preview, graph, 3, 0.0F);
        SkinnedPreview drawn = drawn_preview(preview);
        CY_REQUIRE(frame.set_skinned_preview(&drawn));
        CY_REQUIRE(frame.render(worlds.empty, view));
        CY_CHECK(frame.skinned_draws() > 0U);
        CY_CHECK(differing_pixels(blank.span(), frame.pixels()) > 1500);
        Array<u32> contact(allocator());
        CY_REQUIRE(contact.append(frame.pixels()));
        CY_REQUIRE(frame.set_skinned_preview(&drawn));
        CY_REQUIRE(frame.render(worlds.empty, view));
        CY_CHECK_EQ(differing_pixels(contact.span(), frame.pixels()), 0U);
        Array<render::GpuInstance> instances(allocator());
        Array<render::DrawItem> draws(allocator());
        CY_REQUIRE(frame.publish(view, instances, draws));
        CY_CHECK_EQ(instances.size(), 1U);

        // A scrub to the passing pose: the engine's new matrices, a different picture.
        preview_at(preview, graph, 3, 0.25F);
        drawn = drawn_preview(preview);
        CY_REQUIRE(frame.set_skinned_preview(&drawn));
        CY_REQUIRE(frame.render(worlds.empty, view));
        CY_CHECK(differing_pixels(contact.span(), frame.pixels()) > 200);
        write_animation_shot(frame, "editor-animation-viewport-walk.png");

        // The state machine blending from idle into the walk.
        preview_at(preview, graph, 0, 0.12F);
        drawn = drawn_preview(preview);
        CY_REQUIRE(frame.set_skinned_preview(&drawn));
        CY_REQUIRE(frame.render(worlds.empty, view));
        write_animation_shot(frame, "editor-animation-viewport-blend.png");

        CY_REQUIRE(frame.set_skinned_preview(nullptr));
        CY_REQUIRE(frame.render(worlds.empty, view));
        CY_CHECK_EQ(frame.skinned_draws(), 0U);
        CY_CHECK(differing_pixels(blank.span(), frame.pixels()) < 16);
    }
    rhi::destroy_device(allocator(), native);
}

// The preview's row was compared with a list that did not have it yet, so its history was dropped
// on every frame it was shown.
CY_TEST_CASE("authored native frame holds a still animation preview still") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    {
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        ser::World world(allocator());
        read_resolved(kShadowScene, schema, world);
        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(kStillWidth, kStillHeight, CY_TEST_PROJECT));
        if (frame.skinned_preview_supported()) {
            CY_CHECK_EQ(dropped_over(frame, world, camera(), 3), std::string("x.."));
            editor::AnimationPreview preview(allocator());
            CY_REQUIRE(preview.initialize());
            preview_at(preview, animation_graph(), 3, 0.0F);
            SkinnedPreview drawn = drawn_preview(preview);
            const f64 still =
                flicker(frame, world, [&] { CY_REQUIRE(frame.set_skinned_preview(&drawn)); });
            CY_CHECK_LT(still, raw_flicker(frame, world) * 0.5);
            CY_REQUIRE(frame.set_skinned_preview(nullptr));
            CY_CHECK_EQ(dropped_over(frame, world, camera(), 3), std::string("x.."));
        }
    }
    rhi::destroy_device(allocator(), native);
}
#endif

#if defined(CY_EDITOR_HAS_ANIMATION) && defined(CY_EDITOR_WINDOW_TEST_PROJECT_CHARACTER)
// #112's gaps: a project's own character — an FBX the importer cooked, read back through the
// hosted runtime's `ProjectAnimationAssets` from the project's cooked directory — is posed by the
// engine and drawn skinned with its own mesh; a scrub of its own clip redraws it in the new pose.
CY_TEST_CASE("authored native frame draws an imported character the engine posed") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    {
        const std::filesystem::path project =
            cy::sample::editor_window::testing::baked_project("viewport-imported-character");
        ProjectAnimationAssets assets(allocator(), project.string().c_str());
        editor::AnimationPreview preview(allocator());
        CY_REQUIRE(preview.initialize());
        preview.set_source(&assets);
        const editor::AnimationCharacterClip clips[] = {
            {Name::intern("hero"), cy::sample::editor_window::testing::kClipId}};
        editor::AnimationCharacterRequest character;
        character.model = "characters/hero.fbx";
        character.skeleton = cy::sample::editor_window::testing::kSkeletonId;
        character.mesh = cy::sample::editor_window::testing::kMeshId;
        character.clips = Span<const editor::AnimationCharacterClip>(clips, 1);
        CY_REQUIRE(preview.set_character(character));
        CY_REQUIRE(preview.character_skinned());

        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(kAnimationShotWidth, kAnimationShotHeight, CY_TEST_PROJECT,
                                    /*temporal=*/false));
        CY_REQUIRE(frame.skinned_preview_supported());
        BaseWorlds worlds;
        read_base_worlds(worlds);
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        resolve_base_worlds(worlds, schema);
        first_light::Camera view = camera();
        view.position[0] = 0.0;
        view.position[1] = 1.3;
        view.position[2] = 1.6;
        view.forward = normalize(Vec3{0.0F, 1.3F, 0.0F} - Vec3{0.0F, 1.3F, 1.6F});
        CY_REQUIRE(frame.render(worlds.empty, view));
        Array<u32> blank(allocator());
        CY_REQUIRE(blank.append(frame.pixels()));

        const std::string graph(cy::sample::editor_window::testing::kGraph);
        preview_at(preview, graph, 1, 0.0F);
        SkinnedPreview drawn = drawn_preview(preview);
        drawn.mesh_identity = preview.mesh_generation();
        CY_REQUIRE(frame.set_skinned_preview(&drawn));
        CY_REQUIRE(frame.render(worlds.empty, view));
        CY_CHECK(frame.skinned_draws() > 0U);
        CY_CHECK(differing_pixels(blank.span(), frame.pixels()) > 1500);
        Array<u32> rest(allocator());
        CY_REQUIRE(rest.append(frame.pixels()));
        write_animation_shot(frame, "editor-animation-viewport-imported-rest.png");

        // Its own clip at the end: the spine and the head have turned 45 degrees about z.
        preview_at(preview, graph, 1, 1.0F);
        drawn = drawn_preview(preview);
        drawn.mesh_identity = preview.mesh_generation();
        CY_REQUIRE(frame.set_skinned_preview(&drawn));
        CY_REQUIRE(frame.render(worlds.empty, view));
        CY_CHECK(differing_pixels(rest.span(), frame.pixels()) > 500);
        write_animation_shot(frame, "editor-animation-viewport-imported-turned.png");
    }
    rhi::destroy_device(allocator(), native);
}
#endif

#if defined(CY_EDITOR_HAS_ANIMATION) && defined(CY_EDITOR_WINDOW_TEST_PROJECT_CHARACTER)
namespace {

/// Two nodes with one imported character's mesh, side by side.
std::string two_characters(const std::string& mesh, const std::string& material) {
    std::string text = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
  field 5 text "material" ""
)";
    const auto add = [&](const char* node, const char* translation) {
        text.append("node ").append(node).append(
            "\n  component 1\n    field 1 0 0 0 1\n    field 2 ");
        text.append(translation).append("\n    field 3 1 1 1\n  component 2\n    field 4 \"");
        text.append(mesh).append("\"\n    field 5 \"").append(material).append("\"\n");
    };
    add(R"(0 - "test" "Left")", "-0.8 0 0");
    add(R"(1 - "test" "Right")", "0.8 0 0");
    return text;
}

/// The two, and a red decal painted to the north over both.
std::string two_painted_characters(const std::string& mesh, bool on_characters) {
    std::string text = two_characters(mesh, "");
    const auto put = [&text](const std::string& before, const std::string& lines) {
        text.insert(text.find(before), lines);
    };
    put("node 0", R"(type 3 runtime "Decal"
  field 6 float "colour.g" ""
  field 7 float "colour.b" ""
  field 8 bool "on_characters" ""
)");
    return text + R"(node 2 - "test" "Decal"
  component 1
    field 1 0.70710678 0 0 0.70710678
    field 2 0 1 0
    field 3 6 6 6
  component 3
    field 6 0
    field 7 0
    field 8 )" +
           (on_characters ? "true\n" : "false\n");
}

[[nodiscard]] Span<const u32> seen(const std::vector<u32>& pixels) {
    return {pixels.data(), pixels.size()};
}

/// The skinning matrices of the hero's own clip at `time`.
std::vector<Mat4> hero_pose(const std::filesystem::path& project, f32 time) {
    ProjectAnimationAssets assets(allocator(), project.string().c_str());
    editor::AnimationPreview preview(allocator());
    CY_REQUIRE(preview.initialize());
    preview.set_source(&assets);
    const editor::AnimationCharacterClip clips[] = {
        {Name::intern("hero"), cy::sample::editor_window::testing::kClipId}};
    editor::AnimationCharacterRequest character;
    character.model = "characters/hero.fbx";
    character.skeleton = cy::sample::editor_window::testing::kSkeletonId;
    character.mesh = cy::sample::editor_window::testing::kMeshId;
    character.clips = Span<const editor::AnimationCharacterClip>(clips, 1);
    CY_REQUIRE(preview.set_character(character));
    preview_at(preview, std::string(cy::sample::editor_window::testing::kGraph), 1, time);
    return {preview.skinning_matrices().begin(), preview.skinning_matrices().end()};
}

void write_cooked_file(const std::filesystem::path& project, const std::string& reference,
                       assets::AssetKind kind, Span<const u8> payload) {
    Array<u8> cooked(allocator());
    CY_REQUIRE(assets::write_cooked_asset(kind, assets::VariantKey{}, payload, cooked));
    const std::string path = (project / ".cy" / "cooked" / (reference + ".cyasset")).string();
    CY_REQUIRE(assets::fs::write_atomic(path.c_str(), cooked.data(), cooked.size()));
}

/// `mesh` with coordinates, which the hero has none of: u goes once up it. The reference of it.
std::string write_wrapped(const std::filesystem::path& project, const std::string& mesh) {
    Array<u8> cooked(allocator());
    const std::string path = (project / ".cy" / "cooked" / (mesh + ".cyasset")).string();
    CY_REQUIRE(assets::fs::read_whole(path.c_str(), cooked));
    const auto payload = assets::read_cooked_payload(cooked.data(), cooked.size(), true);
    CY_REQUIRE(payload);
    import::MeshData data;
    CY_REQUIRE(import::read_cooked_mesh(*payload, data));
    CY_REQUIRE_FALSE(data.skin.empty());
    const Aabb bounds = data.bounds();
    data.uvs.clear();
    for (const Vec3& at : data.positions) {
        const f32 up = (at.y - bounds.min.y) / (bounds.max.y - bounds.min.y);
        CY_REQUIRE(data.uvs.push_back(Vec2{up, 0.5F}));
    }
    Array<u8> record(allocator());
    CY_REQUIRE(import::write_cooked_mesh(data, record));
    write_cooked_file(project, "wrapped", assets::AssetKind::Mesh, record.span());
    return "wrapped";
}

/// A cooked material of the project's, grey: a solid one, a sheet with two sides, or one whose
/// alpha cuts all of it away. "painted" and "painted-sheet" hold an image of red and green stripes.
void write_standard(const std::filesystem::path& project, const std::string& name) {
    import::StandardMaterial material;
    material.base_colour[0] = material.base_colour[1] = material.base_colour[2] = 0.5F;
    material.metallic = 0.0F;
    material.double_sided = name.ends_with("sheet");
    material.alpha_mode = name == "gone" ? 1U : 0U;
    material.base_colour[3] = 0.2F;
    if (name.starts_with("painted")) {
        // RGBA8, sRGB, of one level: eight stripes along u.
        std::vector<u8> image = {1, 0, 0, 0, 3, 0, 0, 1, 8, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        for (u32 stripe = 0; stripe < 8U; ++stripe) {
            const u8 red = stripe % 2U == 0U ? 230U : 20U;
            image.insert(image.end(), {red, static_cast<u8>(250U - red), 20U, 255U});
        }
        const AssetId identity{0x7061696e74000001ULL, 1ULL};
        char text[AssetId::kTextLength + 1] = {};
        (void)identity.format(text);
        write_cooked_file(project, text, assets::AssetKind::Texture, {image.data(), image.size()});
        material.map(import::StandardMap::BaseColor).texture = identity;
    }
    Array<u8> record(allocator());
    CY_REQUIRE(import::write_cooked_material(material, record).has_value());
    write_cooked_file(project, name, assets::AssetKind::Material, record.span());
}

/// Pixels that are plainly redder than they are green, or the other way about.
usize tinted(const std::vector<u32>& pixels, bool red) {
    return static_cast<usize>(std::ranges::count_if(pixels, [red](u32 pixel) {
        const u32 first = red ? pixel & 0xFFU : (pixel >> 8U) & 0xFFU;
        const u32 second = red ? (pixel >> 8U) & 0xFFU : pixel & 0xFFU;
        return first > second + 40U;
    }));
}

/// How many pixels of one half of the picture differ.
usize differing_half(const std::vector<u32>& first, const std::vector<u32>& second, bool right) {
    usize count = 0;
    for (usize at = 0; at < first.size(); ++at) {
        if ((at % kAnimationShotWidth >= kAnimationShotWidth / 2) == right) {
            count += first[at] != second[at] ? 1U : 0U;
        }
    }
    return count;
}

}  // namespace

// Play mode's characters, and a packaged world's: the node a rig animates is drawn as it is posed,
// and one with the same mesh that none animates as it was cooked.
CY_TEST_CASE("authored native frame draws each animated node in its own pose") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    {
        const std::filesystem::path project =
            cy::sample::editor_window::testing::baked_project("viewport-animated-nodes");
        std::filesystem::create_directories(project / "materials");
        std::filesystem::copy_file(
            std::filesystem::path(CY_TEST_PROJECT) /
                "samples/17-authored-world/playable/materials/beacon.cygraph",
            project / "materials/beacon.cygraph");
        char mesh[AssetId::kTextLength + 1] = {};
        (void)cy::sample::editor_window::testing::kMeshId.format(mesh);

        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(kAnimationShotWidth, kAnimationShotHeight,
                                    project.string().c_str(), /*temporal=*/false));
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        ser::World world(allocator());
        read_resolved(two_characters(mesh, ""), schema, world);
        first_light::Camera view = camera();
        view.position[0] = 0.0;
        view.position[1] = 1.2;
        view.position[2] = 3.0;
        view.forward = Vec3{0.0F, 0.0F, -1.0F};
        const auto draw = [&](Span<const AnimatedNode> nodes, std::vector<u32>& pixels) {
            frame.set_animated_nodes(nodes);
            CY_REQUIRE(frame.render(world, view));
            pixels.assign(frame.pixels().begin(), frame.pixels().end());
        };
        std::vector<u32> cooked;
        draw({}, cooked);
        CY_CHECK_EQ(frame.characters(), 0U);

        const std::vector<Mat4> rest = hero_pose(project, 0.0F);
        const std::vector<Mat4> turned = hero_pose(project, 1.0F);
        const AnimatedNode left{world.nodes()[0].identity, mesh, {turned.data(), turned.size()}};
        const AnimatedNode both[] = {left,
                                     {world.nodes()[1].identity, mesh, {rest.data(), rest.size()}}};
        std::vector<u32> pixels;
        draw({&left, 1}, pixels);
        if (kNativeBackend != rhi::BackendKind::Vulkan) {
            // Without skinned pipelines (issue #76) both stand as they were cooked.
            CY_CHECK_EQ(frame.characters(), 0U);
            CY_CHECK_EQ(differing_pixels(seen(cooked), seen(pixels)), 0U);
        } else {
            CY_CHECK_EQ(frame.characters(), 1U);
            CY_CHECK(differing_half(cooked, pixels, false) > 500);
            CY_CHECK_EQ(differing_half(cooked, pixels, true), 0U);
            write_animation_shot(frame, "editor-play-animated-nodes.png");

            std::vector<u32> again;
            draw(both, again);
            CY_CHECK_EQ(frame.characters(), 2U);
            CY_CHECK_EQ(differing_half(pixels, again, false), 0U);

            // The one that is posed takes no decal, nor does the one at rest, which the next step
            // of a game may pose.
            for (const bool asked : {false, true}) {
                ser::World decalled(allocator());
                read_resolved(two_painted_characters(mesh, asked), schema, decalled);
                frame.set_animated_nodes({&left, 1});
                CY_REQUIRE(frame.render(decalled, view));
                again.assign(frame.pixels().begin(), frame.pixels().end());
                CY_CHECK_EQ(differing_half(pixels, again, false) > 500U, asked);
                CY_CHECK_EQ(differing_half(pixels, again, true) > 500U, asked);
            }

            // A mesh of another rig's is drawn as it was cooked.
            const AnimatedNode other{left.identity, "0123", left.matrices};
            draw({&other, 1}, again);
            CY_CHECK_EQ(frame.characters(), 0U);
            CY_CHECK_EQ(differing_pixels(seen(cooked), seen(again)), 0U);

            // An imported material may have pipelines of its own, and is posed by them too.
            const auto pose_in = [&](const char* material, const std::string& worn) {
                write_standard(project, material);
                ser::World clothed(allocator());
                read_resolved(two_characters(worn, material), schema, clothed);
                const AnimatedNode posed{left.identity, worn, left.matrices};
                frame.set_animated_nodes({&posed, 1});
                CY_REQUIRE(frame.render(clothed, view));
                CY_CHECK(frame.material_problems().empty());
                frame.set_animated_nodes({});
                return std::vector<u32>(frame.pixels().begin(), frame.pixels().end());
            };
            const std::vector<u32> solid = pose_in("solid", mesh);
            const std::vector<u32> sheet = pose_in("sheet", mesh);
            const std::vector<u32> gone = pose_in("gone", mesh);
            CY_CHECK_GT(differing_half(cooked, solid, false), 500U);
            CY_CHECK_LT(differing_pixels(seen(solid), seen(sheet)), 100U);
            CY_CHECK_GT(differing_half(solid, gone, false), 500U);
            CY_CHECK_GT(differing_half(solid, gone, true), 500U);

            // An image lies on the posed skin, by the frame's pipelines and by the others alike.
            const std::string wrapped = write_wrapped(project, mesh);
            const std::vector<u32> painted = pose_in("painted", wrapped);
            write_animation_shot(frame, "editor-posed-painted.png");
            const std::vector<u32> painted_sheet = pose_in("painted-sheet", wrapped);
            CY_TEST_MESSAGE("painted: ", tinted(painted, true), " red and ", tinted(painted, false),
                            " green pixels, ", differing_pixels(seen(painted), seen(painted_sheet)),
                            " apart with two sides");
            CY_CHECK_EQ(tinted(solid, true) + tinted(solid, false), 0U);
            CY_CHECK_GT(tinted(painted, true), 300U);
            CY_CHECK_GT(tinted(painted, false), 300U);
            CY_CHECK_LT(differing_pixels(seen(painted), seen(painted_sheet)), 100U);

#    if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG
            ser::World shaded(allocator());
            read_resolved(two_characters(mesh, "materials/beacon.cygraph"), schema, shaded);
            CY_REQUIRE(frame.render(shaded, view));
            CY_CHECK(frame.material_problems().empty());
            frame.set_animated_nodes({&left, 1});
            CY_REQUIRE(frame.render(shaded, view));
            CY_REQUIRE_EQ(frame.material_problems().size(), 1U);
            CY_CHECK_EQ(frame.material_problems()[0].object, std::string("Left"));
#    endif
        }
    }
    rhi::destroy_device(allocator(), native);
}

#    if !defined(CY_RENDERER_METAL)
// A character in a spot's light, with and without a board between the lamp and it.
CY_TEST_CASE("authored native frame shades a posed character with a spot's shadow map") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    {
        const std::filesystem::path project =
            cy::sample::editor_window::testing::baked_project("viewport-spot-character");
        const std::filesystem::path block = "content/beauty/meshes/block.cyprim";
        std::filesystem::create_directories((project / block).parent_path());
        std::filesystem::copy_file(std::filesystem::path(CY_TEST_PROJECT) / block, project / block);
        char mesh[AssetId::kTextLength + 1] = {};
        (void)cy::sample::editor_window::testing::kMeshId.format(mesh);
        const auto lit = [&mesh](const char* casts) {
            return two_characters(mesh, "") + R"(type 3 runtime "LightSource"
  field 6 int "kind" ""
  field 7 float "intensity" ""
  field 8 float "range" ""
  field 9 float "inner_cone" ""
  field 10 float "outer_cone" ""
  field 11 bool "casts_shadow" ""
node 2 - "test" "Lamp"
  component 1
    field 1 0 0 0 1
    field 2 0 1.2 6
    field 3 1 1 1
  component 3
    field 6 2
    field 7 20000000
    field 8 30
    field 9 0.5
    field 10 0.55
    field 11 )" + casts +
                   R"(
node 3 - "test" "Board"
  component 1
    field 1 0 0 0 1
    field 2 -1 0 4
    field 3 0.95 4 0.05
  component 2
    field 4 "content/beauty/meshes/block.cyprim"
    field 5 ""
)";
        };
        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(kAnimationShotWidth, kAnimationShotHeight,
                                    project.string().c_str(), /*temporal=*/false));
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        const std::vector<Mat4> pose = hero_pose(project, 1.0F);
        first_light::Camera view = camera();
        view.position[0] = 0.0;
        view.position[1] = 1.2;
        view.position[2] = 3.0;
        view.forward = Vec3{0.0F, 0.0F, -1.0F};
        const auto draw = [&](const char* casts, std::vector<u32>& pixels) {
            ser::World world(allocator());
            read_resolved(lit(casts), schema, world);
            const AnimatedNode both[] = {
                {world.nodes()[0].identity, mesh, {pose.data(), pose.size()}},
                {world.nodes()[1].identity, mesh, {pose.data(), pose.size()}}};
            frame.set_animated_nodes(both);
            CY_REQUIRE(frame.render(world, view, false));
            CY_REQUIRE_EQ(frame.characters(), 2U);
            pixels.assign(frame.pixels().begin(), frame.pixels().end());
        };
        std::vector<u32> through;
        draw("false", through);
        write_animation_shot(frame, "editor-spot-character-through.png");
        std::vector<u32> cast;
        draw("true", cast);
        write_animation_shot(frame, "editor-spot-character.png");
        // The one behind the board goes dark, and the one beside it stays as it was.
        const auto green = [](const std::vector<u32>& pixels, bool right) {
            u64 sum = 0;
            for (usize at = 0; at < pixels.size(); ++at) {
                const bool there = (at % kAnimationShotWidth >= kAnimationShotWidth / 2) == right;
                sum += there ? (pixels[at] >> 8U) & 0xFFU : 0U;
            }
            return sum;
        };
        CY_CHECK(green(through, false) > 100000U);
        CY_CHECK(green(cast, false) * 2U < green(through, false));
        CY_CHECK(differing_half(through, cast, true) < 50);
    }
    rhi::destroy_device(allocator(), native);
}
#    endif

// What a side of a played game sees: whom it does not see is left out, what flies is drawn where it
// is, and ground it never saw is dark (`PlayPicture`).
CY_TEST_CASE("authored native frame leaves out the hidden, draws the flown and darkens the fog") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    {
        const std::filesystem::path project =
            cy::sample::editor_window::testing::baked_project("viewport-played-picture");
        char mesh[AssetId::kTextLength + 1] = {};
        (void)cy::sample::editor_window::testing::kMeshId.format(mesh);

        WarFog fog(allocator());
        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(kAnimationShotWidth, kAnimationShotHeight,
                                    project.string().c_str(), /*temporal=*/false));
        CY_REQUIRE(frame.add_overlay(fog));
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        ser::World world(allocator());
        read_resolved(two_characters(mesh, ""), schema, world);
        first_light::Camera view = camera();
        view.position[0] = 0.0;
        view.position[1] = 1.2;
        view.position[2] = 3.0;
        view.forward = Vec3{0.0F, 0.0F, -1.0F};
        const auto draw = [&](std::vector<u32>& pixels) {
            CY_REQUIRE(frame.render(world, view));
            pixels.assign(frame.pixels().begin(), frame.pixels().end());
        };
        std::vector<u32> both;
        draw(both);

        const u64 right = world.nodes()[1].identity;
        frame.set_hidden_nodes({&right, 1});
        std::vector<u32> one;
        draw(one);
        CY_CHECK(differing_half(both, one, true) > 500);
        CY_CHECK_EQ(differing_half(both, one, false), 0U);

        // The left one's model flies where the right one stood, hidden as that is.
        const FlownNode flown{.key = 7,
                              .node = world.nodes()[0].identity,
                              .placed = Mat4::from_translation(Vec3{0.8F, 0.0F, 0.0F})};
        frame.set_flown({&flown, 1});
        std::vector<u32> flying;
        draw(flying);
        CY_CHECK(differing_half(one, flying, true) > 500);
        CY_CHECK_EQ(differing_half(one, flying, false), 0U);
        frame.set_flown({});
        frame.set_hidden_nodes({});

        // Side 1 stands on the left, and has never seen what is right of the middle.
        gameplay::fog::FogOfWar seen_by(allocator());
        const i64 metre = gameplay::fog::kOneMetreRaw;
        CY_REQUIRE(seen_by.create({32, 32, metre / 4, -4 * metre, -4 * metre}));
        const gameplay::fog::FogUnit scout{.id = 1,
                                           .team = 1,
                                           .x_raw = -2 * metre,
                                           .z_raw = 0,
                                           .reveal_radius_raw = 2 * metre,
                                           .leaves_ghost = false};
        CY_REQUIRE(seen_by.update({&scout, 1}, 1));
        fog.show(&seen_by, 1);
        std::vector<u32> fogged;
        draw(fogged);
        CY_CHECK_EQ(fog.drawn(), rendering::fog_of_war::FogOfWarPass::supported(*native));
        if (fog.drawn()) {
            CY_CHECK(differing_half(both, fogged, true) > 4 * differing_half(both, fogged, false));
            CY_CHECK(differing_half(both, fogged, true) > 500);
        }
        fog.show(nullptr, 1);
        draw(fogged);
        CY_CHECK(!fog.drawn());
        CY_CHECK_EQ(differing_pixels(seen(both), seen(fogged)), 0U);
    }
    rhi::destroy_device(allocator(), native);
}

// A character that plays changes its pose in every frame, and no frame may lose its history for it:
// that showed the anti-aliasing's camera jitter as a shake of the whole picture. One that starts or
// stops being posed is another picture.
CY_TEST_CASE("authored native frame keeps its history while a character plays") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    {
        const std::filesystem::path project =
            cy::sample::editor_window::testing::baked_project("viewport-animated-history");
        char mesh[AssetId::kTextLength + 1] = {};
        (void)cy::sample::editor_window::testing::kMeshId.format(mesh);
        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(kStillWidth, kStillHeight, project.string().c_str()));
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        ser::World world(allocator());
        read_resolved(two_characters(mesh, ""), schema, world);

        constexpr u32 kFrames = 6;
        std::vector<std::vector<Mat4>> poses;
        poses.reserve(kFrames);
        for (u32 at = 0; at < kFrames; ++at) {
            poses.push_back(hero_pose(project, 0.1F * static_cast<f32>(at)));
        }
        const auto play = [&](usize characters) {
            std::string dropped;
            for (const std::vector<Mat4>& pose : poses) {
                const Span<const Mat4> matrices{pose.data(), pose.size()};
                const AnimatedNode nodes[] = {{world.nodes()[0].identity, mesh, matrices},
                                              {world.nodes()[1].identity, mesh, matrices}};
                frame.set_animated_nodes({nodes, characters});
                dropped += dropped_over(frame, world, camera(), 1);
                CY_CHECK_EQ(frame.characters(),
                            frame.skinned_preview_supported() ? characters : 0U);
            }
            return dropped;
        };
        CY_CHECK_EQ(play(0), std::string("x....."));
        if (frame.skinned_preview_supported()) {
            CY_CHECK_EQ(play(1), std::string("x....."));
            CY_CHECK_EQ(play(1), std::string("......"));
            CY_CHECK_EQ(play(2), std::string("x....."));
            CY_CHECK_EQ(play(1), std::string("x....."));
            CY_CHECK_EQ(play(0), std::string("x....."));
            // Its own motion vectors are what let the history through: a pose held is held still.
            const AnimatedNode held{
                world.nodes()[0].identity, mesh, {poses[1].data(), poses[1].size()}};
            const f64 still = flicker(frame, world, [&] { frame.set_animated_nodes({&held, 1}); });
            CY_CHECK_LT(still, raw_flicker(frame, world) * 0.5);
        }
    }
    rhi::destroy_device(allocator(), native);
}
#endif

#if defined(CY_EDITOR_WINDOW_HAS_VFX)
CY_TEST_CASE("authored Metal viewport composites the engine VFX preview") {
    (void)rhi::metal::register_metal_backend();
    rhi::DeviceDescription description;
    description.application_name = "smoke.editor_vfx_preview_metal";
    rhi::BackendSelection selection;
    auto device =
        rhi::create_device(allocator(), rhi::metal::kMetalBackendName, description, selection);
    CY_REQUIRE(device.has_value());
    if ((*device)->capabilities().backend() != rhi::BackendKind::Metal) {
        std::fprintf(stderr, "no Metal device: selected '%s' because %s\n", selection.selected,
                     selection.reason);
        CY_CHECK(selection.fell_back);
        rhi::destroy_device(allocator(), *device);
        return;
    }
    if ((*device)->global_texture_table().is_null()) {
        std::fprintf(stderr,
                     "no usable Metal device: it is on the compatibility path, with no "
                     "global texture table\n");
        rhi::destroy_device(allocator(), *device);
        return;
    }
    {
        AuthoredFrame frame(allocator(), **device);
        CY_REQUIRE(frame.initialize(640, 360, CY_TEST_PROJECT, false));
        ser::World empty(allocator());
        CY_REQUIRE(ser::read_world(kEmpty, "worlds/test.cyworld", empty).has_value());
        const first_light::Camera view = camera();
        CY_REQUIRE(frame.render(empty, view, false));
        Array<u32> baseline(allocator());
        CY_REQUIRE(baseline.append(frame.pixels()));

        const std::string path =
            std::string(CY_TEST_PROJECT) +
            "/samples/05b-editor-window/project/effects/issue15_two_emitters.cyvfxdoc";
        std::ifstream file(path);
        CY_REQUIRE(file.good());
        const std::string source(std::istreambuf_iterator<char>{file}, {});
        editor::MaterialService service(allocator());
        CyServiceSession session = nullptr;
        CY_REQUIRE_EQ(service.open(&session), CY_RESULT_OK);
        u64 request_id = 1;
        const auto call = [&](const char* operation, const std::vector<u8>& payload) {
            const CyServiceRequest request{sizeof(CyServiceRequest),
                                           1,
                                           request_id++,
                                           operation,
                                           payload.data(),
                                           payload.size()};
            CY_REQUIRE_EQ(service.submit(session, request), CY_RESULT_OK);
            CyServiceEvent event{};
            bool present = false;
            CY_REQUIRE_EQ(service.poll(session, event, present), CY_RESULT_OK);
            CY_REQUIRE(present);
            CY_REQUIRE_EQ(event.kind, static_cast<u32>(CY_SERVICE_EVENT_COMPLETED));
        };
        call("vfx.preview.load", {source.begin(), source.end()});
        call("vfx.preview.control", {0});
        f32 seconds = 1.0F / 30.0F;
        u32 bits = 0;
        std::memcpy(&bits, &seconds, sizeof(bits));
        std::vector<u8> interval{static_cast<u8>(bits), static_cast<u8>(bits >> 8U),
                                 static_cast<u8>(bits >> 16U), static_cast<u8>(bits >> 24U)};
        for (u32 frame_index = 0; frame_index < 15; ++frame_index) {
            call("vfx.preview.step", interval);
        }
        const vfx::SimulationWorld* preview = service.vfx_preview_world(session);
        CY_REQUIRE(preview != nullptr);
        CY_REQUIRE(frame.render(empty, view, false, preview));
        CY_CHECK_GT(frame.vfx_particle_report().particles, 0U);
        CY_CHECK_EQ(frame.vfx_particle_report().draws, 1U);
        const auto records = frame.vfx_records();
        CY_REQUIRE(!records.empty());
        CY_CHECK_EQ(records[0].size, 0.22F);
        CY_CHECK_GT(records[0].color[3], 0.0F);
        usize changed = 0;
        for (usize pixel = 0; pixel < baseline.size(); ++pixel) {
            changed += static_cast<usize>(baseline[pixel] != frame.pixels()[pixel]);
        }
        CY_CHECK_GT(changed, 20U);
        render_test::Image captured(allocator());
        CY_REQUIRE(render_test::adopt(captured, frame.pixels(), 640, 360).has_value());
        const std::string reference_path =
            std::string(CY_TEST_PROJECT) +
            "/samples/05b-editor-window/runtime/tests/references/issue15_two_emitters_metal.png";
        const char* update = std::getenv("CY_RENDER_UPDATE_GOLDEN");
        if (update != nullptr && update[0] != '\0' && update[0] != '0') {
            CY_REQUIRE(render_test::write_png(reference_path.c_str(), captured).has_value());
            std::fprintf(stderr, "Updated %s; inspect and commit the image.\n",
                         reference_path.c_str());
            CY_CHECK_FALSE(update != nullptr);  // A reference update cannot pass the test.
        } else {
            render_test::Image reference(allocator());
            const Status read = render_test::read_png(reference_path.c_str(), reference);
            if (!read) {
                std::fprintf(stderr, "VFX reference %s: %s\n", reference_path.c_str(),
                             read.error().message);
            }
            CY_REQUIRE(read.has_value());
            const render_test::Comparison comparison = render_test::compare(reference, captured);
            CY_REQUIRE(comparison.comparable);
            if (comparison.differing != 0) {
                (void)render_test::write_difference("issue15-two-emitters-metal-difference.png",
                                                    reference, captured);
                std::fprintf(stderr,
                             "VFX image: %u differing texels, %u away from edges; worst channel "
                             "delta %u at (%u, %u).\n",
                             comparison.differing, comparison.differing_off_edge,
                             comparison.max_channel_delta, comparison.worst_x, comparison.worst_y);
            }
            CY_CHECK_EQ(comparison.differing_off_edge, 0U);
            CY_CHECK_LE(comparison.differing, comparison.edge_texels);
        }
        CY_REQUIRE(frame.render(empty, view, false));
        CY_CHECK_EQ(frame.vfx_particle_report().particles, 0U);
        CY_CHECK_EQ(frame.vfx_particle_report().draws, 0U);
        usize residual = 0;
        for (usize pixel = 0; pixel < baseline.size(); ++pixel) {
            residual += static_cast<usize>(baseline[pixel] != frame.pixels()[pixel]);
        }
        CY_CHECK_EQ(residual, 0U);
        service.close(session);
    }
    rhi::destroy_device(allocator(), *device);
}
#endif

// Issue #35: every GI debug view is a view mode of the editor's own viewport. The runtime draws the
// view the viewport asked for from the engine's GI of the authored world (`AuthoredIllumination`,
// `IlluminationPreview`) and the forward frame composites it where it is opaque; back on Lit, the
// frame is the frame it was, byte for byte.
namespace {

constexpr u32 kGiShotWidth = 384;
constexpr u32 kGiShotHeight = 256;

/// The GI suite's room (`tests/data/gi_test_room.cyworld`), its primitives named from the
/// repository root this suite's project is, and drawn in the frame's default grey.
std::string gi_room_text() {
    std::ifstream input(std::string(CY_TEST_PROJECT) +
                            "/samples/05b-editor-window/runtime/tests/data/gi_test_room.cyworld",
                        std::ios::binary);
    CY_REQUIRE(input.good());
    std::ostringstream read;
    read << input.rdbuf();
    std::string text = read.str();
    const auto replace_all = [&text](std::string_view from, std::string_view to) {
        for (usize at = text.find(from); at != std::string::npos; at = text.find(from, at)) {
            text.replace(at, from.size(), to);
            at += to.size();
        }
    };
    replace_all("\"gi_box.cyprim\"",
                "\"samples/05b-editor-window/runtime/tests/data/gi_box.cyprim\"");
    replace_all("\"gi_floor.cyprim\"",
                "\"samples/05b-editor-window/runtime/tests/data/gi_floor.cyprim\"");
    replace_all("\"lampglass\"", "\"\"");
    return text;
}

/// The view `main.cpp`'s `view_of` builds for a frame: camera-relative, infinite reversed Z.
render::View gi_view_of(const first_light::Camera& camera) {
    render::View view;
    view.desc.purpose = render::ViewPurpose::EditorViewport;
    view.desc.viewport = render::ViewportRect{0, 0, kGiShotWidth, kGiShotHeight};
    view.desc.projection.kind = render::ProjectionKind::Perspective;
    view.desc.projection.fov_y_radians = camera.fov_y_radians;
    view.desc.projection.near_plane = camera.near_plane;
    view.desc.projection.far_plane = 0.0F;
    const Vec3 forward = normalize(camera.forward);
    const Vec3 right = normalize(cross(forward, camera.up));
    const Vec3 up = cross(right, forward);
    view.desc.camera.rotation = Quat::from_basis(right, up, -forward);
    view.refresh();
    return view;
}

}  // namespace

CY_TEST_CASE("authored native frame draws the GI view the viewport asked for, and Lit as before") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    {
        // Without temporal resolve, so two frames of the same world are the same bytes: the
        // jitter of a temporal frame moves every edge from one frame to the next.
        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(kGiShotWidth, kGiShotHeight, CY_TEST_PROJECT, false));
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        ser::World world(allocator());
        CY_REQUIRE(ser::read_world(gi_room_text(), "worlds/gi.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema).has_value());
        CY_REQUIRE(frame.prepare_world(world));
        first_light::Camera view;
        view.position[0] = 0.0;
        view.position[1] = 4.0;
        view.position[2] = 7.0;
        view.forward = normalize(Vec3{0.0F, -0.45F, -1.0F});
        view.up = Vec3{0.0F, 1.0F, 0.0F};
        view.fov_y_radians = 0.9F;
        view.near_plane = 0.1F;

        CY_REQUIRE(frame.render(world, view));
        Array<u32> lit(allocator());
        CY_REQUIRE(lit.append(frame.pixels()));

        AuthoredIllumination gi(allocator(), CY_TEST_PROJECT);
        gi.bind(&world);
        const Vec3 eye{0.0F, 4.0F, 7.0F};
        Array<u32> texels(allocator());
        CY_REQUIRE(gi.render_view(render::DebugViewMode::GiTier, gi_view_of(view), eye,
                                  kGiShotWidth, kGiShotHeight, 4, texels)
                       .has_value());
        CY_REQUIRE(frame
                       .set_gi_overlay(render::DebugViewMode::GiTier, texels.span(), kGiShotWidth,
                                       kGiShotHeight)
                       .has_value());
        CY_CHECK(frame.gi_overlay_mode() == render::DebugViewMode::GiTier);
        CY_REQUIRE(frame.render(world, view));
        Array<u32> viewed(allocator());
        CY_REQUIRE(viewed.append(frame.pixels()));

        // Where the view is opaque the frame shows it; where it draws nothing the lit frame shows.
        u32 opaque = 0;
        u32 opaque_changed = 0;
        u32 clear = 0;
        u32 clear_kept = 0;
        for (usize index = 0; index < texels.size(); ++index) {
            if ((texels[index] >> 24U) != 0U) {
                opaque += 1;
                opaque_changed += viewed[index] != lit[index] ? 1U : 0U;
            } else {
                clear += 1;
                clear_kept += viewed[index] == lit[index] ? 1U : 0U;
            }
        }
        std::fprintf(stderr,
                     "gi view: %u opaque texels (%u changed the frame), %u clear (%u kept it)\n",
                     opaque, opaque_changed, clear, clear_kept);
        CY_CHECK_GT(opaque, 1000U);
        CY_CHECK_GT(opaque_changed * 10U, opaque * 9U);
        CY_CHECK_GT(clear, 0U);
        CY_CHECK_EQ(clear_kept, clear);

        // Lit again: the frame it was, byte for byte.
        CY_REQUIRE(frame.set_gi_overlay(render::DebugViewMode::Off, {}, 0, 0).has_value());
        CY_REQUIRE(frame.render(world, view));
        CY_CHECK_EQ(differing_pixels(lit.span(), frame.pixels()), 0U);

        // A mode that is not a GI view draws none.
        CY_REQUIRE(frame
                       .set_gi_overlay(render::DebugViewMode::Albedo, texels.span(), kGiShotWidth,
                                       kGiShotHeight)
                       .has_value());
        CY_CHECK(frame.gi_overlay_mode() == render::DebugViewMode::Off);
#if defined(CY_EDITOR_WINDOW_HAS_GOLDEN)
        // With CY_GI_VIEWPORT_SHOT naming a directory, photograph the viewport lit and in four GI
        // views: how `docs/design/images/editor-gi-viewport.png` is made.
        if (const char* directory = std::getenv("CY_GI_VIEWPORT_SHOT");
            directory != nullptr && directory[0] != '\0') {
            const auto write = [directory](const char* name, Span<const u32> pixels) {
                render_test::Image shot(allocator());
                CY_REQUIRE(
                    render_test::adopt(shot, pixels, kGiShotWidth, kGiShotHeight).has_value());
                const std::string path = std::string(directory) + "/" + name;
                CY_REQUIRE(render_test::write_png(path.c_str(), shot).has_value());
                std::fprintf(stderr, "wrote %s\n", path.c_str());
            };
            write("editor-gi-viewport-Lit.png", lit.span());
            for (const render::DebugViewMode mode :
                 {render::DebugViewMode::GiTier, render::DebugViewMode::GiIndirectDiffuse,
                  render::DebugViewMode::GiProbes, render::DebugViewMode::GiCards,
                  render::DebugViewMode::GiProbeVisibility}) {
                CY_REQUIRE(gi.render_view(mode, gi_view_of(view), eye, kGiShotWidth, kGiShotHeight,
                                          4, texels)
                               .has_value());
                CY_REQUIRE(frame.set_gi_overlay(mode, texels.span(), kGiShotWidth, kGiShotHeight)
                               .has_value());
                CY_REQUIRE(frame.render(world, view));
                const std::string name = std::string("editor-gi-viewport-") +
                                         render::debug_view_mode_name(mode) + ".png";
                write(name.c_str(), frame.pixels());
            }
        }
#endif
    }
    rhi::destroy_device(allocator(), native);
}

// Issue #35, the live half: the editor viewport's Lit view lit by the engine's device GI
// (`gi_gpu::GpuGiFrame`) over the system the editor's preview keeps, every GI view drawn by the
// device in the same frame, the document's GI settings applied to the running GI in place and seen
// in the next frames, and the frame as it was once the GI is detached.
namespace {

/// The room's document with one GI settings field rewritten, as `gi.settings.set` writes it.
std::string gi_room_with(std::string_view from, std::string_view to) {
    std::string text = gi_room_text();
    const usize at = text.find(from);
    CY_REQUIRE(at != std::string::npos);
    text.replace(at, from.size(), to);
    return text;
}

}  // namespace

CY_TEST_CASE("authored native frame lights Lit with the device GI and draws every GI view on it") {
    register_backend();
    rhi::Device* native = native_frame_device(kSuite);
    if (native == nullptr) {
        return;
    }
    if (native->capabilities().backend() != rhi::BackendKind::Vulkan ||
        !rendering::gi_gpu::GpuGiFrame::supported(*native)) {
        std::fprintf(stderr, "the device GI has not run on this device; skipped\n");
        rhi::destroy_device(allocator(), native);
        return;
    }
    {
        // THE GI OUTLIVES THE FRAME: the frame's device half mirrors into the GI's system and lets
        // it go when the frame goes, so the system is declared first and destroyed last.
        AuthoredIllumination gi(allocator(), CY_TEST_PROJECT);
        AuthoredFrame frame(allocator(), *native);
        CY_REQUIRE(frame.initialize(kGiShotWidth, kGiShotHeight, CY_TEST_PROJECT, false));
        CY_REQUIRE(frame.global_illumination_supported());
        reflect::TypeRegistry registry;
        CY_REQUIRE(reflect::register_scene_types(registry));
        ser::AuthoringSchema schema(allocator());
        CY_REQUIRE(ser::build_authoring_schema(registry, schema));
        const auto read = [&](const std::string& text, ser::World& out) {
            CY_REQUIRE(ser::read_world(text, "worlds/gi.cyworld", out).has_value());
            CY_REQUIRE(ser::resolve_against(out, schema).has_value());
        };
        ser::World world(allocator());
        read(gi_room_text(), world);
        CY_REQUIRE(frame.prepare_world(world));
        first_light::Camera view;
        view.position[0] = 0.0;
        view.position[1] = 4.0;
        view.position[2] = 7.0;
        view.forward = normalize(Vec3{0.0F, -0.45F, -1.0F});
        view.up = Vec3{0.0F, 1.0F, 0.0F};
        view.fov_y_radians = 0.9F;
        view.near_plane = 0.1F;
        const Vec3 eye{0.0F, 4.0F, 7.0F};

        CY_REQUIRE(frame.render(world, view));
        Array<u32> plain(allocator());
        CY_REQUIRE(plain.append(frame.pixels()));
        const f64 plain_ms = frame.last_frame_ms();

        // THE RUNTIME'S ORDER (`prepare_gi`): the world asks for the GI, the system advances a
        // frame from the camera, and the frame is lit by it on the device.
        // The GI's sky is the frame's own flat ambient, the studio fill included, as the runtime
        // sets it every frame.
        gi.set_sky_radiance(frame.ambient_radiance(true));
        gi.bind(&world);
        CY_REQUIRE(gi.lights_frame());
        CY_CHECK_EQ(gi.preview()->system().sky_term().zenith.y, frame.ambient_radiance(true).y);
        CY_CHECK_EQ(gi.preview()->system().sky_term().ground.z, frame.ambient_radiance(true).z);
        const auto advance = [&](u32 frames) {
            for (u32 index = 0; index < frames; ++index) {
                AuthoredGi state;
                CY_REQUIRE(gi.advance(eye, state));
                state.composite = gi.lights_frame();
                CY_REQUIRE(frame.set_global_illumination(&state).has_value());
                CY_REQUIRE(frame.render(world, view));
            }
        };
        advance(1);
        CY_CHECK(frame.history_dropped());
        advance(1);
        CY_CHECK_FALSE(frame.history_dropped());
        advance(6);
        Array<u32> lit(allocator());
        CY_REQUIRE(lit.append(frame.pixels()));
        const usize lit_changed = differing_pixels(plain.span(), lit.span());
        std::fprintf(stderr,
                     "device GI: Lit changes %zu of %u pixels; a frame %.2f ms (%.2f ms without), "
                     "the GI %.3f ms on the device\n",
                     lit_changed, kGiShotWidth * kGiShotHeight, frame.last_frame_ms(), plain_ms,
                     frame.gi_device_ms());
        CY_CHECK_GT(lit_changed, static_cast<usize>(kGiShotWidth * kGiShotHeight / 10U));
        CY_CHECK_GT(frame.gi_device_ms(), 0.0);
        CY_CHECK_LT(frame.gi_device_ms(), 8.0);

        // THE DOCUMENT'S SETTINGS, APPLIED IN PLACE. Quality "low" is `gi.settings.set`'s edit: the
        // preview applies it to the running system (`set_runtime_settings`), nothing is rebuilt,
        // the device half is the same one, and the device frame changes with it.
        const u64 rebuilds = gi.preview()->rebuilds();
        ser::World low(allocator());
        read(gi_room_with("field 21 \"high\"", "field 21 \"low\""), low);
        gi.bind(&low);
        advance(8);
        CY_CHECK_EQ(gi.preview()->rebuilds(), rebuilds);
        CY_CHECK(gi.preview()->system().runtime_settings().quality ==
                 rendering::gi::GiQuality::Low);
        const usize quality_changed = differing_pixels(lit.span(), frame.pixels());
        std::fprintf(stderr, "quality low, applied in place: the frame differs in %zu pixels\n",
                     quality_changed);
        CY_CHECK_GT(quality_changed, 100U);
        // Mode "none": the world no longer asks for the GI, and the Lit view is the plain frame.
        ser::World none(allocator());
        read(gi_room_with("field 20 \"dynamic\"", "field 20 \"none\""), none);
        gi.bind(&none);
        CY_CHECK_FALSE(gi.lights_frame());
        advance(1);
        CY_CHECK(frame.history_dropped());
        CY_CHECK_EQ(differing_pixels(plain.span(), frame.pixels()), 0U);
        gi.bind(&world);
        advance(8);

        // EVERY GI VIEW, ON THE DEVICE, in the viewport's own frame — and what a frame costs with
        // each, beside what the processor took to draw the same view at a quarter of the size.
        // A view is DRAWN where the frame with it is far from the Lit frame of the same GI state —
        // more than an eighth of the byte range in a channel, where two Lit frames of one state
        // differ by a step or two of the resolve's accumulation.
        const auto drawn_over = [](Span<const u32> lit_frame, Span<const u32> viewed) {
            usize count = 0;
            for (usize index = 0; index < lit_frame.size() && index < viewed.size(); ++index) {
                for (u32 shift = 0; shift < 24U; shift += 8U) {
                    const auto a = static_cast<i32>((lit_frame[index] >> shift) & 0xFFU);
                    const auto b = static_cast<i32>((viewed[index] >> shift) & 0xFFU);
                    if (a - b > 32 || b - a > 32) {
                        count += 1;
                        break;
                    }
                }
            }
            return count;
        };
        f64 worst = 0.0;
        for (u32 which = 0; which < rendering::gi::kGiDebugViewCount; ++which) {
            const auto mode = render::debug_view_mode_from_name(
                rendering::gi::gi_debug_view_name(static_cast<rendering::gi::GiDebugView>(which)));
            CY_REQUIRE(frame.set_device_gi_view(render::DebugViewMode::Off).has_value());
            advance(1);
            Array<u32> before(allocator());
            CY_REQUIRE(before.append(frame.pixels()));
            CY_REQUIRE(frame.set_device_gi_view(mode).has_value());
            CY_CHECK(frame.device_gi_view() == mode);
            CY_REQUIRE(frame.render(world, view));  // the same GI state, now with the view
            const usize drawn = drawn_over(before.span(), frame.pixels());
            const f64 device_ms = frame.last_frame_ms();
            worst = std::max(worst, device_ms);
            std::fprintf(stderr, "%-22s device: %6zu pixels drawn, a frame %.2f ms\n",
                         render::debug_view_mode_name(mode), drawn, device_ms);
            CY_CHECK_GT(drawn, 1000U);
        }
        // And the control: the same two frames with no view between them.
        CY_REQUIRE(frame.set_device_gi_view(render::DebugViewMode::Off).has_value());
        advance(1);
        Array<u32> again(allocator());
        CY_REQUIRE(again.append(frame.pixels()));
        CY_REQUIRE(frame.render(world, view));
        std::fprintf(stderr, "no view: %zu pixels far from the frame before\n",
                     drawn_over(again.span(), frame.pixels()));
        CY_CHECK_LT(drawn_over(again.span(), frame.pixels()), 100U);
        CY_CHECK_LT(worst, 50.0);
        for (const render::DebugViewMode mode :
             {render::DebugViewMode::GiProbes, render::DebugViewMode::GiIndirectDiffuse}) {
            Array<u32> texels(allocator());
            const auto started = std::chrono::steady_clock::now();
            CY_REQUIRE(
                gi.render_view(mode, gi_view_of(view), eye, kGiShotWidth, kGiShotHeight, 4, texels)
                    .has_value());
            const f64 host_ms =
                std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - started)
                    .count();
            std::fprintf(stderr, "%-22s host: the view alone %.2f ms at a quarter of the size\n",
                         render::debug_view_mode_name(mode), host_ms);
        }

#if defined(CY_EDITOR_WINDOW_HAS_GOLDEN)
        // With CY_GI_VIEWPORT_SHOT naming a directory, photograph the viewport lit by the device
        // GI and in four device views: how `docs/design/images/editor-gi-live.png` is made
        // (tools/docs/compose_gi_live.py lays them out).
        if (const char* directory = std::getenv("CY_GI_VIEWPORT_SHOT");
            directory != nullptr && directory[0] != '\0') {
            const auto write = [directory](const char* name, Span<const u32> pixels) {
                render_test::Image shot(allocator());
                CY_REQUIRE(
                    render_test::adopt(shot, pixels, kGiShotWidth, kGiShotHeight).has_value());
                const std::string path = std::string(directory) + "/" + name;
                CY_REQUIRE(render_test::write_png(path.c_str(), shot).has_value());
                std::fprintf(stderr, "wrote %s\n", path.c_str());
            };
            write("editor-gi-live-plain.png", plain.span());
            write("editor-gi-live-Lit.png", lit.span());
            for (const render::DebugViewMode mode :
                 {render::DebugViewMode::GiIndirectDiffuse, render::DebugViewMode::GiProbes,
                  render::DebugViewMode::GiCards, render::DebugViewMode::GiTier}) {
                CY_REQUIRE(frame.set_device_gi_view(mode).has_value());
                advance(2);
                const std::string name =
                    std::string("editor-gi-live-") + render::debug_view_mode_name(mode) + ".png";
                write(name.c_str(), frame.pixels());
            }
        }
#endif

        // DETACHED: the frame it was, byte for byte.
        CY_REQUIRE(frame.set_device_gi_view(render::DebugViewMode::Off).has_value());
        CY_REQUIRE(frame.set_global_illumination(nullptr).has_value());
        CY_REQUIRE(frame.render(world, view));
        CY_CHECK_EQ(differing_pixels(plain.span(), frame.pixels()), 0U);
    }
    rhi::destroy_device(allocator(), native);
}
