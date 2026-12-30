// SPDX-License-Identifier: MIT
// smoke.editor_terrain_layers — the editor's 3D viewport draws the terrain's painted layers.
//
// The whole path an editor's stroke takes in the runtime: a `terrain.evaluate` request, the
// engine's evaluation, `AuthoredFrame::set_terrain`, and a frame of a document whose terrain root
// has `TerrainMaterialLayer` children. Seen straight down, so a pixel is a place on the ground, and
// without temporal accumulation, so it is one evaluation's.
//
// CY_TERRAIN_LAYERS_SHOT=<directory> also writes the pictures the guide shows and prints what the
// opaque pass costs at 1920 x 1080.

#include "authored_frame.h"
#include "ground_materials.h"

#include <cy/backends/rhi/null/null_device.h>
#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/editor/terrain_service.h>
#include <cy/import/model.h>
#include <cy/scene/serialization/authoring_schema.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "golden.h"

namespace {

using namespace cy;
using namespace cy::sample::editor_window;
namespace ser = cy::scene::serialization;
namespace layered = cy::rendering::layered;
namespace first_light = cy::sample::first_light;
using layered::GroundTier;

constexpr u32 kWidth = 640;
constexpr u32 kHeight = 360;
/// Two tiles of 32 m along an edge: the four tiles meet at (32, 32).
constexpr u32 kTiles = 2;
constexpr f32 kExtent = 64.0F;
constexpr f32 kMiddle = kExtent * 0.5F;
constexpr const char* kStone = "content/beauty/textures/stone_albedo.png";

Allocator& allocator() {
    return system_allocator(MemoryDomain::Gpu);
}

// --- The document and the request ---

struct LayerNode {
    int order = 0;
    std::string material;
};

struct TerrainNode {
    f32 x = 0.0F;
    f32 y = 0.0F;
    f32 scale = 1.0F;
};

std::string document(const std::vector<LayerNode>& layers, const TerrainNode& at,
                     const std::string& unpainted) {
    std::string text = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "TerrainAuthoring"
  field 4 text "source" ""
  field 7 text "ground" ""
type 3 runtime "TerrainMaterialLayer"
  field 5 text "material" ""
  field 6 int "order" ""
node 0 - "test" "Terrain"
  component 1
    field 1 0 0 0 1
)";
    const std::string scale = std::to_string(at.scale);
    text += "    field 2 " + std::to_string(at.x) + " " + std::to_string(at.y) + " 0\n";
    text += "    field 3 " + scale + " " + scale + " " + scale + "\n";
    text += R"(  component 2
    field 4 ""
)";
    // A document made before terrains had one does not have the field.
    if (!unpainted.empty()) {
        text += "    field 7 \"" + unpainted + "\"\n";
    }
    for (usize index = 0; index < layers.size(); ++index) {
        const std::string number = std::to_string(index);
        text += "node " + std::to_string(index + 1) + R"( 0 "test" "Layer)" + number + "\"\n";
        text += "  component 3\n";
        text += R"(    field 5 ")" + layers[index].material + "\"\n";
        text += "    field 6 " + std::to_string(layers[index].order) + "\n";
    }
    return text;
}

enum class Tool : u8 { Raise = 0, Paint = 4, Hole = 5 };

struct Stroke {
    Tool tool = Tool::Paint;
    u8 layer = 0;
    f32 x = kMiddle;
    f32 z = kMiddle;
    f32 radius = 6.0F;
    f32 strength = 1.0F;
};

template <class T>
void put(std::vector<u8>& out, T value) {
    u8 bytes[sizeof(T)];
    std::memcpy(bytes, &value, sizeof(T));
    out.insert(out.end(), bytes, bytes + sizeof(T));
}

std::vector<u8> request(const std::vector<Stroke>& strokes) {
    std::vector<u8> out;
    put(out, u32{1});
    put(out, u64{29});
    put(out, u64{0});
    put(out, kTiles);
    put(out, kExtent);
    put(out, 0.0F);
    put(out, static_cast<u32>(strokes.size()));
    for (usize index = 0; index < strokes.size(); ++index) {
        const Stroke& stroke = strokes[index];
        put(out, static_cast<u64>(index + 1));
        put(out, u64{0});
        out.push_back(static_cast<u8>(stroke.tool));
        out.push_back(1);
        out.push_back(stroke.layer);
        put(out, stroke.radius);
        put(out, stroke.strength);
        put(out, 0.0F);
        put(out, u32{1});
        put(out, stroke.x / kExtent);
        put(out, stroke.z / kExtent);
        put(out, 1.0F);
    }
    return out;
}

// --- The frame ---

/// Where the ground is on the screen: `kEyeHeight` above the middle, looking straight down.
constexpr f32 kEyeHeight = 45.0F;
constexpr f32 kFov = 0.9F;

struct Colour {
    f32 r = 0.0F;
    f32 g = 0.0F;
    f32 b = 0.0F;
};

class Viewport {
public:
    explicit Viewport(u32 width = kWidth, u32 height = kHeight,
                      const char* project = CY_TEST_PROJECT)
        : schema_(allocator()), preview_(allocator()) {
        reflect::TypeRegistry types;
        CY_REQUIRE(reflect::register_scene_types(types));
        CY_REQUIRE(ser::build_authoring_schema(types, schema_));
        (void)rhi::vulkan::register_vulkan_backend();
        (void)rhi::null::register_null_backend();
        rhi::DeviceDescription description;
        description.application_name = "editor terrain layers";
        description.enable_validation = true;
        rhi::BackendSelection selection;
        auto made = rhi::create_device(allocator(), "vulkan", description, selection);
        if (!made) {
            return;
        }
        device_ = *made;
        if (device_->capabilities().backend() != rhi::BackendKind::Vulkan ||
            device_->global_texture_table().is_null()) {
            return;
        }
        frame_ = std::make_unique<AuthoredFrame>(allocator(), *device_);
        CY_REQUIRE(frame_->initialize(width, height, project, false));
        camera_.position[0] = static_cast<f64>(kMiddle);
        camera_.position[1] = static_cast<f64>(kEyeHeight);
        camera_.position[2] = static_cast<f64>(kMiddle);
        camera_.forward = Vec3{0.0F, -1.0F, 0.0F};
        camera_.up = Vec3{0.0F, 0.0F, -1.0F};
        camera_.fov_y_radians = kFov;
        camera_.near_plane = 0.1F;
    }
    ~Viewport() {
        if (frame_ != nullptr) {
            CY_CHECK_EQ(device_->statistics().validation_errors, 0U);
        }
        frame_.reset();
        if (device_ != nullptr) {
            rhi::destroy_device(allocator(), device_);
        }
    }
    Viewport(const Viewport&) = delete;
    Viewport& operator=(const Viewport&) = delete;

    [[nodiscard]] bool usable() const {
        if (frame_ == nullptr) {
            std::fprintf(stderr, "no Vulkan device on this machine\n");
        }
        return frame_ != nullptr;
    }

    [[nodiscard]] AuthoredFrame& frame() { return *frame_; }
    [[nodiscard]] first_light::Camera& camera() { return camera_; }

    /// Evaluate the strokes as `terrain.evaluate` does and hand the runtime the result.
    void evaluate(const std::vector<Stroke>& strokes) {
        const std::vector<u8> bytes = request(strokes);
        Array<u8> reply(allocator());
        CY_REQUIRE(preview_.evaluate({bytes.data(), bytes.size()}, reply));
        CY_REQUIRE(frame_->set_terrain(preview_.snapshot(), preview_.region().extent,
                                       preview_.generation()));
    }

    std::vector<u32> draw(const std::vector<LayerNode>& layers, const TerrainNode& at = {},
                          const std::string& unpainted = {}) {
        ser::World world(allocator());
        const std::string text = document(layers, at, unpainted);
        CY_REQUIRE(ser::read_world(text, "worlds/terrain.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema_));
        CY_REQUIRE(frame_->render(world, camera_, true, nullptr, 0.0F));
        const Span<const u32> pixels = frame_->pixels();
        return {pixels.begin(), pixels.end()};
    }

private:
    rhi::Device* device_ = nullptr;
    ser::AuthoringSchema schema_;
    std::unique_ptr<AuthoredFrame> frame_;
    editor::TerrainPreview preview_;
    first_light::Camera camera_;
};

/// The mean colour of the ground within `half` metres of a place, on the flat plane at height zero.
Colour ground(const std::vector<u32>& pixels, f32 x, f32 z, f32 half = 0.7F) {
    const f32 per_metre = static_cast<f32>(kHeight) / (2.0F * kEyeHeight * std::tan(kFov * 0.5F));
    const f32 column = (static_cast<f32>(kWidth) * 0.5F) + ((x - kMiddle) * per_metre);
    const f32 row = (static_cast<f32>(kHeight) * 0.5F) + ((z - kMiddle) * per_metre);
    const i32 reach = std::max(static_cast<i32>(half * per_metre), 1);
    Colour sum;
    f32 count = 0.0F;
    for (i32 dy = -reach; dy <= reach; ++dy) {
        for (i32 dx = -reach; dx <= reach; ++dx) {
            const i32 px = static_cast<i32>(column) + dx;
            const i32 py = static_cast<i32>(row) + dy;
            CY_REQUIRE(px >= 0);
            CY_REQUIRE(px < static_cast<i32>(kWidth));
            CY_REQUIRE(py >= 0);
            CY_REQUIRE(py < static_cast<i32>(kHeight));
            const u32 pixel = pixels[(static_cast<usize>(py) * kWidth) + static_cast<usize>(px)];
            sum.r += static_cast<f32>(pixel & 0xFFU);
            sum.g += static_cast<f32>((pixel >> 8U) & 0xFFU);
            sum.b += static_cast<f32>((pixel >> 16U) & 0xFFU);
            count += 1.0F;
        }
    }
    return Colour{sum.r / count, sum.g / count, sum.b / count};
}

f32 apart(Colour a, Colour b) {
    return std::max({std::fabs(a.r - b.r), std::fabs(a.g - b.g), std::fabs(a.b - b.b)});
}

/// The first two layers' unassigned tints: teal, whose green passes its red, and violet, whose red
/// passes its green.
bool is_teal(Colour c) {
    return c.g > c.r + 20.0F;
}
bool is_violet(Colour c) {
    return c.b > c.g + 10.0F && c.r > c.g;
}

usize differing(const std::vector<u32>& a, const std::vector<u32>& b) {
    usize count = 0;
    for (usize index = 0; index < a.size(); ++index) {
        count += a[index] != b[index] ? 1U : 0U;
    }
    return count;
}

const std::vector<LayerNode> kTwoLayers = {{0, ""}, {1, ""}};

// Paint shows where the stroke went, and undoing it takes it away.
void check_paint_and_undo(Viewport& view) {
    view.evaluate({});
    const std::vector<u32> bare = view.draw(kTwoLayers);
    CY_CHECK(view.frame().terrain_layers().tier == GroundTier::High);

    view.evaluate({{.tool = Tool::Paint, .layer = 1, .x = 24.0F, .z = 40.0F}});
    const std::vector<u32> painted = view.draw(kTwoLayers);
    CY_CHECK(is_teal(ground(painted, 24.0F, 40.0F)));
    CY_CHECK(!is_teal(ground(bare, 24.0F, 40.0F)));
    // The mirror of the stroke across either axis is untouched: x and z are not exchanged, and
    // neither runs backwards.
    for (const Vec2 elsewhere : {Vec2{40.0F, 24.0F}, Vec2{40.0F, 40.0F}, Vec2{24.0F, 24.0F}}) {
        CY_CHECK(apart(ground(painted, elsewhere.x, elsewhere.y),
                       ground(bare, elsewhere.x, elsewhere.y)) < 1.0F);
    }

    // Half the strength is a mix of the two layers.
    view.evaluate({{.tool = Tool::Paint, .layer = 1, .x = 24.0F, .z = 40.0F, .strength = 0.5F}});
    const Colour mixed = ground(view.draw(kTwoLayers), 24.0F, 40.0F, 3.0F);
    CY_CHECK(apart(mixed, ground(painted, 24.0F, 40.0F, 3.0F)) > 5.0F);
    CY_CHECK(apart(mixed, ground(bare, 24.0F, 40.0F, 3.0F)) > 5.0F);

    // Undo sends the stack without the stroke.
    view.evaluate({});
    CY_CHECK_EQ(differing(view.draw(kTwoLayers), bare), 0U);
}

// The document's order numbers them, and later paint covers earlier.
void check_order(Viewport& view) {
    const Stroke first{.tool = Tool::Paint, .layer = 1};
    const Stroke second{.tool = Tool::Paint, .layer = 2};
    view.evaluate({first, second});
    CY_CHECK(is_violet(ground(view.draw(kTwoLayers), kMiddle, kMiddle)));
    view.evaluate({second, first});
    CY_CHECK(is_teal(ground(view.draw(kTwoLayers), kMiddle, kMiddle)));

    // The same texels, and the layers' places exchanged: stone is layer one wherever its node is in
    // the file.
    const Colour stone_first = ground(view.draw({{0, kStone}, {1, ""}}), kMiddle, kMiddle);
    const Colour stone_first_in_order = ground(view.draw({{1, ""}, {0, kStone}}), kMiddle, kMiddle);
    CY_CHECK(!is_teal(stone_first));
    CY_CHECK(apart(stone_first, stone_first_in_order) < 0.01F);
    CY_CHECK(apart(stone_first, ground(view.draw({{1, kStone}, {0, ""}}), kMiddle, kMiddle)) >
             10.0F);
}

// A stroke across four tiles has no seam where they meet.
void check_tile_seams(Viewport& view) {
    view.evaluate({{.tool = Tool::Paint, .layer = 1, .radius = 10.0F}});
    const std::vector<u32> painted = view.draw(kTwoLayers);
    const Colour inside = ground(painted, kMiddle + 4.0F, kMiddle + 4.0F, 1.5F);
    CY_REQUIRE(is_teal(inside));
    // Along both joins, narrow enough that a join drawn in the base layer would be most of it.
    for (i32 step = -4; step <= 4; ++step) {
        const f32 along = 1.5F * static_cast<f32>(step);
        CY_CHECK(is_teal(ground(painted, kMiddle, kMiddle + along, 0.15F)));
        CY_CHECK(is_teal(ground(painted, kMiddle + along, kMiddle, 0.15F)));
    }
    // And the tiles are the right way round: a stroke within one tile stays in it.
    view.evaluate({{.tool = Tool::Paint, .layer = 1, .x = 40.0F, .z = 26.0F, .radius = 4.0F}});
    const std::vector<u32> one = view.draw(kTwoLayers);
    CY_CHECK(is_teal(ground(one, 40.0F, 26.0F)));
    CY_CHECK(!is_teal(ground(one, 40.0F, 38.0F)));
    CY_CHECK(!is_teal(ground(one, 24.0F, 26.0F)));
}

// A hole through painted ground stays a hole.
void check_hole(Viewport& view) {
    CY_REQUIRE(view.frame().set_terrain(nullptr, 0.0F, 0));
    const std::vector<u32> nothing = view.draw(kTwoLayers);
    const Stroke paint{.tool = Tool::Paint, .layer = 1, .radius = 10.0F};
    const Stroke hole{.tool = Tool::Hole, .radius = 3.0F};
    view.evaluate({paint, hole});
    const std::vector<u32> holed = view.draw(kTwoLayers);
    CY_CHECK(apart(ground(holed, kMiddle, kMiddle), ground(nothing, kMiddle, kMiddle)) < 1.0F);
    CY_CHECK(is_teal(ground(holed, kMiddle + 6.0F, kMiddle)));
}

// The paint moves with the terrain.
void check_moved_terrain(Viewport& view) {
    view.evaluate({{.tool = Tool::Paint, .layer = 1, .x = 24.0F, .z = 32.0F, .radius = 4.0F}});
    const std::vector<u32> moved = view.draw(kTwoLayers, {.x = 12.0F});
    CY_CHECK(is_teal(ground(moved, 36.0F, 32.0F)));
    CY_CHECK(!is_teal(ground(moved, 24.0F, 32.0F)));
}

// A layer's material is its image, its colour or the panel's tint.
void check_materials(Viewport& view) {
    view.evaluate({{.tool = Tool::Paint, .layer = 1, .radius = 10.0F}});
    const std::vector<u32> tinted = view.draw({{0, ""}});
    const Colour tint = ground(tinted, kMiddle, kMiddle, 3.0F);
    CY_CHECK(is_teal(tint));
    CY_CHECK(!is_teal(ground(view.draw({{0, kStone}}), kMiddle, kMiddle, 3.0F)));
    const Colour copper =
        ground(view.draw({{0, "samples/05b-editor-window/project/materials/copper_clay.cygraph"}}),
               kMiddle, kMiddle, 3.0F);
    CY_CHECK(copper.r > copper.g + 20.0F);
    // A material that cannot be read leaves the layer its tint, and the ground its layers.
    for (const char* missing : {"materials/none.cymat", "none.cygraph", "none_albedo.png"}) {
        CY_CHECK_EQ(differing(view.draw({{0, missing}}), tinted), 0U);
        CY_CHECK(view.frame().terrain_layers().tier == GroundTier::High);
    }
}

// The shipped grounds draw from the engine's own content, each in its own colour, for a layer and
// for the unpainted ground alike.
void check_shipped_grounds(Viewport& view) {
    view.evaluate({{.tool = Tool::Paint, .layer = 1, .radius = 10.0F}});
    const std::vector<u32> tinted = view.draw({{0, ""}});
    const auto painted = [&](const char* name) {
        return ground(view.draw({{0, name}}), kMiddle, kMiddle, 4.0F);
    };
    const Colour grass = painted("engine:ground/grass");
    CY_CHECK(grass.g > grass.r + 5.0F);
    CY_CHECK(grass.r > grass.b + 5.0F);
    const Colour sand = painted("engine:ground/sand");
    CY_CHECK(sand.r - sand.g > grass.r - grass.g + 10.0F);
    CY_CHECK(sand.r > grass.r + 20.0F);
    CY_CHECK(painted("engine:ground/field").r < sand.r - 20.0F);

    const Colour bare = ground(view.draw({{0, ""}}, {}, "engine:ground/grass"), 24.0F, 40.0F, 1.5F);
    CY_CHECK(bare.g > bare.r + 5.0F);
    CY_CHECK(apart(bare, ground(tinted, 24.0F, 40.0F, 1.5F)) > 10.0F);
    // One this installation does not ship is a tint and never black.
    CY_CHECK_EQ(differing(view.draw({{0, "engine:ground/lava"}}), tinted), 0U);
    CY_CHECK_EQ(differing(view.draw({{0, ""}}, {}, "engine:ground/lava"), tinted), 0U);
}

/// The mean step between a pixel and the one beside it, over the middle third of the picture.
f32 detail(const std::vector<u32>& pixels) {
    f32 total = 0.0F;
    f32 count = 0.0F;
    for (u32 y = kHeight / 3U; y < kHeight * 2U / 3U; ++y) {
        for (u32 x = kWidth / 3U; x < kWidth * 2U / 3U; ++x) {
            const usize at = (static_cast<usize>(y) * kWidth) + x;
            const auto green = [&](usize index) {
                return static_cast<f32>((pixels[index] >> 8U) & 0xFFU);
            };
            total += std::fabs(green(at) - green(at + 1U));
            count += 1.0F;
        }
    }
    return total / count;
}

// Ground is seen at a slant, where one sample a pixel reads a level that has averaged it away.
void check_slanted_detail(Viewport& view) {
    view.evaluate({});
    const first_light::Camera before = view.camera();
    first_light::Camera& camera = view.camera();
    camera.position[1] = 1.5;
    camera.forward = normalize(Vec3{0.0F, -0.45F, -1.0F});
    camera.up = Vec3{0.0F, 1.0F, 0.0F};
    const f32 found = detail(view.draw({{0, ""}}, {}, "engine:ground/gravel"));
    std::fprintf(stderr, "terrain layers slanted detail %.3f\n", static_cast<f64>(found));
    CY_CHECK(found > 1.5F);
    camera = before;
}

/// A display byte as the light that made it: out of sRGB, then out of the resolve's curve, which is
/// Reinhard's with a white of four.
f32 light(f32 byte) {
    const f32 value = byte / 255.0F;
    const f32 shown =
        value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
    const f32 half = (1.0F - shown) * 0.5F;
    return 16.0F * (std::sqrt((half * half) + (shown / 16.0F)) - half);
}

// The viewport is darker than the panel, which shows the colour itself, and that is its light: each
// channel is scaled alike on every ground, bright or dark. A colour encoded or decoded once too
// often is scaled by how bright it is.
void check_ground_is_only_lit(Viewport& view) {
    view.evaluate({});
    f32 least[3] = {1.0e9F, 1.0e9F, 1.0e9F};
    f32 most[3] = {};
    for (const char* name : {"engine:ground/grass", "engine:ground/rock", "engine:ground/sand",
                             "engine:ground/field"}) {
        const Colour seen = ground(view.draw({{0, ""}}, {}, name), kMiddle, kMiddle, 12.0F);
        const Vec3 made = GroundMaterials::installed().named(name)->colour;
        const f32 factors[3] = {light(seen.r) / made.x, light(seen.g) / made.y,
                                light(seen.b) / made.z};
        for (u32 channel = 0; channel < 3; ++channel) {
            least[channel] = std::min(least[channel], factors[channel]);
            most[channel] = std::max(most[channel], factors[channel]);
        }
    }
    for (u32 channel = 0; channel < 3; ++channel) {
        std::fprintf(stderr, "terrain layers light of channel %u: %.3f to %.3f\n", channel,
                     static_cast<f64>(least[channel]), static_cast<f64>(most[channel]));
        CY_CHECK(most[channel] < least[channel] * 1.25F);
    }
}

// A stroke sends the layer map. The layers' textures are on the device from the first one.
void check_painting_uploads_no_layer(Viewport& view) {
    const std::vector<LayerNode> layers = {{0, "engine:ground/grass"}, {1, "engine:ground/rock"}};
    view.evaluate({});
    (void)view.draw(layers, {}, "engine:ground/dirt");
    const u32 before = view.frame().terrain_texture_uploads();
    std::vector<Stroke> strokes;
    for (const f32 x : {20.0F, 28.0F, 36.0F, 44.0F}) {
        strokes.push_back({.tool = Tool::Paint, .layer = 1, .x = x});
        view.evaluate(strokes);
        (void)view.draw(layers, {}, "engine:ground/dirt");
    }
    CY_CHECK_EQ(view.frame().terrain_texture_uploads(), before);
    CY_CHECK_GE(before, 3U);
}

// A packaged runtime finds the content above itself, and the repeat and pattern are the list's.
void check_shipped_list() {
    const GroundMaterials found =
        GroundMaterials::above(std::string(CY_TEST_PROJECT) + "/samples/05b-editor-window/runtime");
    CY_CHECK_EQ(found.root(), std::string(CY_TEST_PROJECT));
    const GroundMaterial* field = found.named("engine:ground/field");
    CY_REQUIRE(field != nullptr);
    CY_CHECK(field->keeps_pattern);
    CY_CHECK_EQ(field->metres, 2.4F);
    CY_REQUIRE(found.named("engine:ground/grass") != nullptr);
    CY_CHECK(!found.named("engine:ground/grass")->keeps_pattern);
    CY_CHECK(found.named("grass") == nullptr);
    CY_CHECK(GroundMaterials::above("/nowhere/at/all").root().empty());
}

// What cannot be drawn in layers draws plain and says why.
void check_fallback(Viewport& view) {
    view.evaluate({{.tool = Tool::Paint, .layer = 1, .radius = 10.0F}});
    const std::vector<u32> drawn = view.draw(kTwoLayers);

    const std::vector<u32> scaled = view.draw(kTwoLayers, {.scale = 1.5F});
    CY_CHECK(view.frame().terrain_layers().tier == GroundTier::Baked);
    CY_CHECK(view.frame().terrain_layers().reason != nullptr);
    CY_CHECK(!is_teal(ground(scaled, kMiddle, kMiddle)));

    view.frame().set_terrain_tier(GroundTier::Baked);
    CY_CHECK(!is_teal(ground(view.draw(kTwoLayers), kMiddle, kMiddle)));
    CY_CHECK(view.frame().terrain_layers().reason == nullptr);
    for (const GroundTier tier : {GroundTier::Low, GroundTier::Medium, GroundTier::High}) {
        view.frame().set_terrain_tier(tier);
        const std::vector<u32> at_tier = view.draw(kTwoLayers);
        CY_CHECK(view.frame().terrain_layers().tier == tier);
        CY_CHECK(is_teal(ground(at_tier, kMiddle, kMiddle)));
    }
    CY_CHECK_EQ(differing(view.draw(kTwoLayers), drawn), 0U);
}

// More layers than a region has are not drawn, and nothing is refused.
void check_too_many_layers(Viewport& view) {
    std::vector<LayerNode> many;
    many.reserve(20);
    for (int order = 0; order < 20; ++order) {
        many.push_back({order, ""});
    }
    view.evaluate({{.tool = Tool::Paint, .layer = 15, .x = 24.0F},
                   {.tool = Tool::Paint, .layer = 16, .x = 44.0F}});
    const std::vector<u32> pixels = view.draw(many);
    CY_CHECK(view.frame().terrain_layers().tier == GroundTier::High);
    const Colour base = ground(pixels, kMiddle + 2.0F, 20.0F);
    CY_CHECK(apart(ground(pixels, 24.0F, kMiddle), base) > 10.0F);
    CY_CHECK(apart(ground(pixels, 44.0F, kMiddle), base) < 6.0F);
}

}  // namespace

// Two cases, each with one device: starting one is most of what a check would cost.
CY_TEST_CASE("terrain layers: the shipped grounds are found from inside the installation") {
    check_shipped_list();
}

CY_TEST_CASE("terrain layers: the viewport draws the paint where the terrain has it") {
    Viewport view;
    if (!view.usable()) {
        return;
    }
    check_paint_and_undo(view);
    check_tile_seams(view);
    check_hole(view);
    check_moved_terrain(view);
}

CY_TEST_CASE("terrain layers: a layer looks as the document says, or says why it does not") {
    Viewport view;
    if (!view.usable()) {
        return;
    }
    check_order(view);
    check_materials(view);
    check_shipped_grounds(view);
    check_slanted_detail(view);
    check_ground_is_only_lit(view);
    check_painting_uploads_no_layer(view);
    check_fallback(view);
    check_too_many_layers(view);
}

CY_TEST_CASE("terrain layers: a material imported again changes the layer that no model shares") {
    const std::filesystem::path project =
        std::filesystem::temp_directory_path() /
        ("cy-terrain-layers-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directories(project / ".cy" / "cooked");
    const auto import_ground = [&project](f32 red, f32 green) {
        import::StandardMaterial material;
        material.base_colour[0] = red;
        material.base_colour[1] = green;
        material.base_colour[2] = 0.05F;
        Array<u8> record(allocator());
        Array<u8> cooked(allocator());
        CY_REQUIRE(import::write_cooked_material(material, record));
        CY_REQUIRE(assets::write_cooked_asset(assets::AssetKind::Material, assets::VariantKey{},
                                              record.span(), cooked));
        const std::string path = (project / ".cy" / "cooked" / "clay.cyasset").string();
        CY_REQUIRE(assets::fs::write_atomic(path.c_str(), cooked.data(), cooked.size()));
    };
    import_ground(0.6F, 0.1F);
    {
        Viewport view(kWidth, kHeight, project.string().c_str());
        if (view.usable()) {
            view.evaluate({{.tool = Tool::Paint, .layer = 1, .radius = 10.0F}});
            const auto painted = [&view] {
                return ground(view.draw({{0, "clay"}}), kMiddle, kMiddle, 3.0F);
            };
            const Colour before = painted();
            CY_CHECK(before.r > before.g + 20.0F);
            import_ground(0.1F, 0.6F);
            std::this_thread::sleep_for(std::chrono::milliseconds(600));
            CY_REQUIRE(view.frame().take_up_imports());
            const Colour after = painted();
            CY_CHECK(after.g > after.r + 20.0F);
        }
    }
    std::error_code ignored;
    std::filesystem::remove_all(project, ignored);
}

CY_TEST_CASE("terrain layers: a device without block compression draws the same ground") {
    std::vector<u32> drawn[2];
    u64 bytes[2] = {};
    for (const bool uncompressed : {false, true}) {
        Viewport view;
        if (!view.usable()) {
            return;
        }
        view.frame().set_terrain_uncompressed(uncompressed);
        view.evaluate({});
        drawn[uncompressed ? 1 : 0] = view.draw({{0, ""}}, {}, "engine:ground/rock");
        CY_CHECK(view.frame().terrain_layers().tier == GroundTier::High);
        bytes[uncompressed ? 1 : 0] = view.frame().terrain_texture_bytes();
    }
    f64 total = 0.0;
    for (usize index = 0; index < drawn[0].size(); ++index) {
        for (u32 shift = 0; shift < 24U; shift += 8U) {
            total += std::abs(static_cast<int>((drawn[0][index] >> shift) & 0xFFU) -
                              static_cast<int>((drawn[1][index] >> shift) & 0xFFU));
        }
    }
    const f64 mean = total / (3.0 * static_cast<f64>(drawn[0].size()));
    std::fprintf(stderr, "terrain layers fallback differs %.3f of 255, bytes %llu and %llu\n", mean,
                 static_cast<unsigned long long>(bytes[0]),
                 static_cast<unsigned long long>(bytes[1]));
    CY_CHECK(mean > 0.0);
    CY_CHECK(mean < 1.5);
    // Whole, it would be four times the blocks: the largest level of a large image is left out.
    CY_CHECK_LT(bytes[1], bytes[0] * 2U);
}

// The guide's pictures and the cost: not a check, so only when asked.
CY_TEST_CASE("terrain layers: photograph and time the viewport") {
    const char* directory = std::getenv("CY_TERRAIN_LAYERS_SHOT");
    if (directory == nullptr || directory[0] == '\0') {
        return;
    }
    constexpr u32 kShotWidth = 1920;
    constexpr u32 kShotHeight = 1080;
    Viewport view(kShotWidth, kShotHeight);
    if (!view.usable()) {
        return;
    }
    first_light::Camera& camera = view.camera();
    camera.position[0] = 32.0;
    camera.position[1] = 17.0;
    camera.position[2] = 68.0;
    camera.forward = normalize(Vec3{0.0F, -0.46F, -1.0F});
    camera.up = Vec3{0.0F, 1.0F, 0.0F};
    std::vector<Stroke> strokes = {
        {.tool = Tool::Raise, .x = 20.0F, .z = 22.0F, .radius = 14.0F},
        {.tool = Tool::Raise, .x = 46.0F, .z = 16.0F, .radius = 10.0F},
        {.tool = Tool::Paint, .layer = 1, .x = 32.0F, .z = 32.0F, .radius = 48.0F},
        {.tool = Tool::Paint, .layer = 2, .x = 20.0F, .z = 22.0F, .radius = 9.0F},
        {.tool = Tool::Paint, .layer = 2, .x = 46.0F, .z = 16.0F, .radius = 7.0F},
    };
    for (u32 step = 0; step <= 20; ++step) {
        const f32 along = 0.05F * static_cast<f32>(step);
        strokes.push_back({.tool = Tool::Paint,
                           .layer = 3,
                           .x = 30.0F + (18.0F * along),
                           .z = 60.0F - (34.0F * along),
                           .radius = 2.5F});
    }
    view.evaluate(strokes);
    const std::vector<LayerNode> layers = {
        {0, "engine:ground/meadow"}, {1, "engine:ground/rock"}, {2, "engine:ground/dirt"}};
    for (const GroundTier tier :
         {GroundTier::Baked, GroundTier::Low, GroundTier::Medium, GroundTier::High}) {
        view.frame().set_terrain_tier(tier);
        std::vector<f64> costs;
        for (u32 index = 0; index < 60; ++index) {
            (void)view.draw(layers, {}, "engine:ground/grass");
            costs.push_back(view.frame().opaque_device_ms());
        }
        std::ranges::sort(costs);
        std::fprintf(stderr, "terrain layers %-6s opaque %.3f ms median, %.3f ms worst of %zu\n",
                     layered::ground_tier_name(tier), costs[costs.size() / 2], costs.back(),
                     costs.size());
        render_test::Image shot(allocator());
        CY_REQUIRE(
            render_test::adopt(shot, view.frame().pixels(), kShotWidth, kShotHeight).has_value());
        const std::string path = std::string(directory) + "/editor-terrain-layers-" +
                                 layered::ground_tier_name(tier) + ".png";
        CY_REQUIRE(render_test::write_png(path.c_str(), shot).has_value());
    }
}
