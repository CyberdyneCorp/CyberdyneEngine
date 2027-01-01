// SPDX-License-Identifier: MIT
// A project's material graphs in the authored scene, on the device the viewport publishes from.
//
// MOST CASES COMPARE A GRAPH WITH AN IMPORTED MATERIAL THAT SAYS THE SAME. Imported materials are
// drawn by the engine's own shader, so the pair must be one picture: colour, shine, glow, image,
// tint, and the shadow each throws on the ground under it. Without temporal accumulation, so a
// pixel is what one evaluation drew.
#include "authored_frame.h"
#include "golden.h"
#include "scene_materials.h"

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/backends/rhi/vulkan/vulkan_backend.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/core/reflect/registry.h>
#include <cy/import/gltf.h>
#include <cy/import/model.h>
#include <cy/import/primitive.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/test/test.h>
#include <cy_reflect_generated_scene.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace cy;
using namespace cy::sample::editor_window;
namespace ser = cy::scene::serialization;
namespace first_light = cy::sample::first_light;
namespace fs = std::filesystem;

namespace {

constexpr u32 kWidth = 192;
constexpr u32 kHeight = 128;
constexpr const char* kMesh = "content/beauty/meshes/block.cyprim";
constexpr const char* kSphere = "content/beauty/meshes/sphere.cyprim";

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Gpu);
}

/// A graph's text, a node at a time. Keys are the order nodes are added in.
class GraphText {
public:
    u32 node(std::string_view type, std::string_view properties = {}) {
        const std::string key = std::to_string(++last_);
        nodes_.append("node ").append(key).append(R"( "material.)").append(type);
        nodes_.append("\" v1 {\n").append(properties).append("}\n");
        return last_;
    }
    u32 constant(std::string_view type, std::string_view value) {
        return node("constant", property("type", "name", quoted(type)) +
                                    property("value", "vec4", bracketed(value)));
    }
    u32 parameter(std::string_view symbol, std::string_view type, std::string_view value) {
        return node("parameter", property("default", "vec4", bracketed(value)) +
                                     property("symbol", "name", quoted(symbol)) +
                                     property("type", "name", quoted(type)));
    }
    u32 image(std::string_view symbol, std::string_view asset) {
        const u32 uv = node("uv0");
        const u32 sample = node("texture_sample", property("symbol", "name", quoted(symbol)) +
                                                      property("texture", "name", quoted(asset)));
        wire(uv, sample, "uv");
        // `Builder::swizzle_mask` of x, y and z.
        const u32 colour = node("swizzle", property("value", "vec4", "(0, 0, 0, 0, 805306896)"));
        wire(sample, colour, "value");
        return colour;
    }
    void wire(u32 from, u32 to, std::string_view pin) {
        links_.append("link ").append(std::to_string(from)).append(R"( "out" -> )");
        links_.append(std::to_string(to)).append(" ").append(quoted(pin)).append("\n");
    }
    /// The output node, with a constant opacity of `opacity`.
    void finish(u32 surface, std::string_view opacity = "1, 0, 0, 0, 0") {
        const u32 solid = constant("float", opacity);
        const u32 output = node("output");
        wire(surface, output, "surface");
        wire(solid, output, "opacity");
    }
    [[nodiscard]] std::string text() const {
        std::string out = "cygraph 1\ngraph \"test\" version 1\ncapability\ndeterministic true\n";
        return out.append(nodes_).append(links_);
    }

private:
    static std::string quoted(std::string_view text) {
        return std::string("\"").append(text).append("\"");
    }
    static std::string bracketed(std::string_view text) {
        return std::string("(").append(text).append(")");
    }
    static std::string property(std::string_view name, std::string_view type,
                                std::string_view value) {
        return std::string("    prop ")
            .append(quoted(name))
            .append(" : ")
            .append(quoted(type))
            .append(" = ")
            .append(value)
            .append("\n");
    }

    u32 last_ = 0;
    std::string nodes_;
    std::string links_;
};

/// A diffuse graph no constant-colour path can take: its colour is a product.
std::string product_graph(std::string_view colour) {
    GraphText graph;
    const u32 albedo = graph.parameter("albedo", "float3", colour);
    const u32 one = graph.constant("float3", "1, 1, 1, 0, 0");
    const u32 product = graph.node("multiply");
    const u32 diffuse = graph.node("diffuse");
    graph.wire(albedo, product, "a");
    graph.wire(one, product, "b");
    graph.wire(product, diffuse, "colour");
    graph.finish(diffuse);
    return graph.text();
}

struct Object {
    std::string name = "Block";
    std::string material;
    f32 x = 0.0F;
    f32 y = 0.0F;
    /// A vec3 override of `albedo`.
    std::optional<std::string> albedo = std::nullopt;
    std::string tint = "1 1 1";
    const char* mesh = kMesh;
};

/// `SpotThrough` is the spot without a shadow of its own; the last two have a size.
enum class Light : u8 { Sun, Spot, SpotThrough, SoftSun, SoftSpot };

/// The node of the light, which shines from the same side whichever it is.
std::string light_node(Light light) {
    const bool sun = light == Light::Sun || light == Light::SoftSun;
    const bool soft = light == Light::SoftSun || light == Light::SoftSpot;
    return std::string(R"(node 1 - "test" "Light"
  component 1
    field 1 -0.2705981 0.2705981 0.0761205 0.9207
    field 2 )") +
           (sun ? "0 0 0" : "2.6 3.6 3") + R"(
    field 3 1 1 1
  component 3
    field 7 )" +
           (sun ? "0\n    field 8 60000" : "2\n    field 8 6000000") + R"(
    field 9 true
    field 10 )" +
           (light == Light::SpotThrough ? "false" : "true") + R"(
    field 11 30
    field 12 0.4
    field 13 0.5
)" + (soft ? std::string("    field 14 ") + (sun ? "3" : "0.4") + "\n" : std::string());
}

/// The objects over a ground, under a light that throws their shadows on it.
std::string world_text(const std::vector<Object>& objects, Light light = Light::Sun) {
    std::string types = R"(cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
  field 5 text "material" ""
  field 6 vec3 "tint" ""
type 3 runtime "LightSource"
  field 7 int "kind" ""
  field 8 float "intensity" ""
  field 9 bool "enabled" ""
  field 10 bool "casts_shadow" ""
  field 11 float "range" ""
  field 12 float "inner_cone" ""
  field 13 float "outer_cone" ""
  field 14 float "source_width" ""
)";
    std::string nodes = R"(node 0 - "test" "Ground"
  component 1
    field 1 0 0 0 1
    field 2 0 -0.9 0
    field 3 8 0.2 8
  component 2
    field 4 ")" + std::string(kMesh) +
                        "\"\n" + light_node(light);
    u32 row = 2;
    for (const Object& object : objects) {
        nodes.append("node ").append(std::to_string(row)).append(R"( - "test" ")");
        nodes.append(object.name)
            .append("\"\n  component 1\n    field 1 0 0.2588190 0 0.9659258\n");
        nodes.append("    field 2 ").append(std::to_string(object.x)).append(" ");
        nodes.append(std::to_string(object.y)).append(" 0\n    field 3 1 1 1\n  component 2\n");
        nodes.append(R"(    field 4 ")").append(object.mesh).append("\"\n");
        nodes.append(R"(    field 5 ")").append(object.material).append("\"\n");
        nodes.append("    field 6 ").append(object.tint).append("\n");
        if (object.albedo) {
            const std::string type = std::to_string(row + 10);
            const std::string field = std::to_string(row + 100);
            types.append("type ").append(type).append(R"( runtime "Material: )");
            types.append(fs::path(object.material).stem().string()).append("\"\n  field ");
            types.append(field).append(R"( vec3 "albedo" "")").append("\n");
            nodes.append("  component ").append(type).append("\n    field ").append(field);
            nodes.append(" ").append(*object.albedo).append("\n");
        }
        ++row;
    }
    return types + nodes;
}

/// Half red and half blue, and green in every level but the first.
std::vector<u8> half_and_half() {
    constexpr u32 kExtent = 256;
    std::vector<u8> out;
    const auto put = [&out](u32 value) {
        for (u32 shift = 0; shift < 32; shift += 8) {
            out.push_back(static_cast<u8>(value >> shift));
        }
    };
    put(1);
    out.insert(out.end(), {3U, 0U, 0U, 1U});  // RGBA8, not encoded, sRGB
    put(kExtent);
    put(kExtent);
    put(9);
    for (u32 y = 0; y < kExtent; ++y) {
        for (u32 x = 0; x < kExtent; ++x) {
            put(x < kExtent / 2 ? 0xFF2020C0U : 0xFFC02020U);
        }
    }
    for (u32 extent = kExtent / 2; extent != 0; extent /= 2) {
        for (u32 texel = 0; texel < extent * extent; ++texel) {
            put(0xFF20C020U);
        }
    }
    return out;
}

/// A project of its own on disk: the mesh, two images, and whatever a case writes.
class Project {
public:
    Project()
        : root_(fs::temp_directory_path() /
                ("cy-surface-materials-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
        fs::create_directories(root_ / ".cy" / "cooked");
        fs::create_directories(root_ / "materials");
        fs::create_directories((root_ / kMesh).parent_path());
        fs::copy_file(fs::path(CY_TEST_PROJECT) / kMesh, root_ / kMesh);
        fs::copy_file(fs::path(CY_TEST_PROJECT) / kSphere, root_ / kSphere);
        white_texture(white_);
        cook(text_of(halves_), assets::AssetKind::Texture, half_and_half());
    }
    Project(const Project&) = delete;
    Project& operator=(const Project&) = delete;
    ~Project() {
        std::error_code ignored;
        fs::remove_all(root_, ignored);
    }

    [[nodiscard]] std::string path() const { return root_.string(); }
    [[nodiscard]] std::string white() const { return text_of(white_); }
    [[nodiscard]] std::string halves() const { return text_of(halves_); }
    [[nodiscard]] AssetId halves_id() const { return halves_; }

    /// One white texel, cooked as `id`.
    void white_texture(AssetId id) const {
        std::vector<u8> white(20 + 4, 0xFFU);
        const u8 header[20] = {1, 0, 0, 0, 3, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        std::ranges::copy(header, white.begin());
        cook(text_of(id), assets::AssetKind::Texture, white);
    }
    std::string graph(const std::string& name, const std::string& text) const {
        const std::string reference = "materials/" + name + ".cygraph";
        CY_REQUIRE(assets::fs::write_atomic((root_ / reference).string().c_str(),
                                            reinterpret_cast<const u8*>(text.data()), text.size())
                       .has_value());
        return reference;
    }
    std::string imported(const std::string& name, const import::StandardMaterial& material) const {
        Array<u8> payload(allocator());
        CY_REQUIRE(import::write_cooked_material(material, payload).has_value());
        cook(name, assets::AssetKind::Material,
             std::vector<u8>(payload.data(), payload.data() + payload.size()));
        return name;
    }

    /// `halves_id()` again, in one colour.
    void repaint_halves(u32 colour) const { cook_halves(halves_, colour); }
    /// Another texture of `halves_id()`'s bytes, or in one colour.
    [[nodiscard]] AssetId halves_again(u32 colour = 0) const {
        const AssetId again{halves_.high(), halves_.low() + 1};
        cook_halves(again, colour);
        return again;
    }
    /// The first of `count` images of one texel, no two alike, which follow each other.
    [[nodiscard]] AssetId specks(u64 count) const {
        for (u64 at = 0; at < count; ++at) {
            (void)speck(at);
        }
        return AssetId{kSpecks, 0};
    }
    AssetId speck(u64 at) const {
        return speck(at, 0xFF00FFFFU | (static_cast<u32>(255U - at) << 16U));
    }
    AssetId speck(u64 at, u32 colour) const {
        std::vector<u8> texel = {1, 0, 0, 0, 3, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        for (u32 shift = 0; shift < 32U; shift += 8U) {
            texel.push_back(static_cast<u8>(colour >> shift));
        }
        cook(text_of(AssetId{kSpecks, at}), assets::AssetKind::Texture, texel);
        return AssetId{kSpecks, at};
    }
    /// A cooked box this tall. The same reference each time.
    [[nodiscard]] std::string mesh(f32 height) const {
        import::PrimitiveSpec spec;
        spec.parameters.extent = Vec3{1.0F, height, 1.0F};
        import::MeshData data;
        CY_REQUIRE(import::build_primitive_mesh(spec, data).has_value());
        Array<u8> payload(allocator());
        CY_REQUIRE(import::write_cooked_mesh(data, payload).has_value());
        cook("shape", assets::AssetKind::Mesh,
             std::vector<u8>(payload.data(), payload.data() + payload.size()));
        return "shape";
    }
    /// Puts something in a cooked file's place that is not one.
    void damage(const std::string& name) const {
        const std::string path = (root_ / ".cy" / "cooked" / (name + ".cyasset")).string();
        CY_REQUIRE(assets::fs::write_atomic(path.c_str(), reinterpret_cast<const u8*>("no"), 2));
    }

private:
    void cook_halves(AssetId id, u32 colour) const {
        std::vector<u8> image = half_and_half();
        for (usize texel = 20; colour != 0 && texel < image.size(); ++texel) {
            image[texel] = static_cast<u8>(colour >> (8U * (texel % 4U)));
        }
        cook(text_of(id), assets::AssetKind::Texture, image);
    }
    static constexpr u64 kSpecks = 0x737065636b000001ULL;

    static std::string text_of(AssetId id) {
        char text[AssetId::kTextLength + 1] = {};
        (void)id.format(text);
        return text;
    }
    void cook(const std::string& name, assets::AssetKind kind,
              const std::vector<u8>& payload) const {
        Array<u8> cooked(allocator());
        CY_REQUIRE(assets::write_cooked_asset(kind, assets::VariantKey{},
                                              Span<const u8>(payload.data(), payload.size()),
                                              cooked)
                       .has_value());
        CY_REQUIRE(assets::fs::write_atomic(
                       (root_ / ".cy" / "cooked" / (name + ".cyasset")).string().c_str(),
                       cooked.data(), cooked.size())
                       .has_value());
    }

    fs::path root_;
    AssetId white_{0x7768697465000001ULL, 0x1ULL};
    AssetId halves_{0x68616c7665730001ULL, 0x2ULL};
};

/// A device and a frame over a project, or neither where this machine has no Vulkan device.
class Stage {
public:
    explicit Stage(const Project& project, u32 width = kWidth, u32 height = kHeight,
                   rhi::BackendKind backend = rhi::BackendKind::Vulkan)
        : width_(width), height_(height) {
        (void)rhi::vulkan::register_vulkan_backend();
        (void)rhi::null::register_null_backend();
        const bool null = backend == rhi::BackendKind::Null;
        rhi::DeviceDescription description;
        description.application_name = "smoke.editor_surface_materials";
        description.enable_validation = true;
        rhi::BackendSelection selection;
        auto created = rhi::create_device(allocator(), null ? rhi::kNullBackendName : "vulkan",
                                          description, selection);
        if (!created || (*created)->capabilities().backend() != backend ||
            (!null && (*created)->global_texture_table().is_null())) {
            std::fprintf(stderr, "no Vulkan device on this machine\n");
            if (created) {
                rhi::destroy_device(allocator(), *created);
            }
            return;
        }
        device_ = *created;
        CY_REQUIRE(reflect::register_scene_types(types_));
        CY_REQUIRE(ser::build_authoring_schema(types_, schema_));
        frame_ = std::make_unique<AuthoredFrame>(allocator(), *device_);
        CY_REQUIRE(frame_->initialize(width_, height_, project.path().c_str(), false));
    }
    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;
    ~Stage() {
        frame_.reset();
        if (device_ != nullptr) {
            rhi::destroy_device(allocator(), device_);
        }
    }

    [[nodiscard]] bool ready() const noexcept { return frame_ != nullptr; }
    [[nodiscard]] AuthoredFrame& frame() noexcept { return *frame_; }

    std::vector<u32> draw(const std::vector<Object>& objects, const char* shot = nullptr,
                          Light light = Light::Sun) {
        CY_REQUIRE(render(objects, light).has_value());
        for (const MaterialProblem& problem : frame_->material_problems()) {
            std::printf("%s: %s: %s\n", problem.object.c_str(), problem.material.c_str(),
                        std::string(problem.reason).c_str());
        }
        const Span<const u32> pixels = frame_->pixels();
        save(shot, pixels);
        return {pixels.begin(), pixels.end()};
    }
    [[nodiscard]] Status render(const std::vector<Object>& objects, Light light) {
        ser::World world(allocator());
        CY_REQUIRE(
            ser::read_world(world_text(objects, light), "worlds/test.cyworld", world).has_value());
        CY_REQUIRE(ser::resolve_against(world, schema_).has_value());
        first_light::Camera view;
        view.position[1] = 1.4;
        view.position[2] = 4.0;
        view.forward = normalize(Vec3{0.0F, -0.32F, -1.0F});
        view.up = Vec3{0.0F, 1.0F, 0.0F};
        view.fov_y_radians = 0.9F;
        view.near_plane = 0.1F;
        return frame_->render(world, view, false, nullptr, 0.0F);
    }

private:
    /// `CY_SURFACE_SHOTS` names a directory to leave the pictures in.
    void save(const char* name, Span<const u32> pixels) const {
        const char* directory = std::getenv("CY_SURFACE_SHOTS");
        if (directory == nullptr || name == nullptr) {
            return;
        }
        render_test::Image image(allocator());
        image.width = width_;
        image.height = height_;
        CY_REQUIRE(image.texels.append(pixels));
        (void)render_test::write_png((std::string(directory) + "/" + name + ".png").c_str(), image);
    }

    u32 width_;
    u32 height_;
    rhi::Device* device_ = nullptr;
    reflect::TypeRegistry types_;
    ser::AuthoringSchema schema_{allocator()};
    std::unique_ptr<AuthoredFrame> frame_;
};

/// Wall time in milliseconds, for the record: nothing here is a budget.
template <typename Work>
f64 milliseconds(Work&& work) {
    const auto started = std::chrono::steady_clock::now();
    work();
    return std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - started)
        .count();
}

/// Pixels with a channel further apart than rounding puts it.
bool apart(u32 lhs, u32 rhs, u32 tolerance) {
    for (u32 shift = 0; shift < 24; shift += 8) {
        const u32 a = (lhs >> shift) & 0xFFU;
        const u32 b = (rhs >> shift) & 0xFFU;
        if (std::max(a, b) - std::min(a, b) > tolerance) {
            return true;
        }
    }
    return false;
}

usize differing(const std::vector<u32>& lhs, const std::vector<u32>& rhs, u32 tolerance = 2) {
    usize count = 0;
    for (usize pixel = 0; pixel < lhs.size(); ++pixel) {
        count += apart(lhs[pixel], rhs[pixel], tolerance) ? 1U : 0U;
    }
    return count;
}

/// The mean of one channel over a box around the middle of an object at `column`.
u32 mean(const std::vector<u32>& pixels, u32 column, u32 channel) {
    u32 sum = 0;
    for (u32 y = 56; y < 72; ++y) {
        for (u32 x = column - 4; x < column + 4; ++x) {
            sum += (pixels[(y * kWidth) + x] >> (channel * 8U)) & 0xFFU;
        }
    }
    return sum / 128U;
}

bool magenta(const std::vector<u32>& pixels, u32 column) {
    return mean(pixels, column, 0) > 100 && mean(pixels, column, 2) > 100 &&
           mean(pixels, column, 1) < 40;
}

import::StandardMaterial plain(f32 red, f32 green, f32 blue) {
    import::StandardMaterial material;
    material.base_colour[0] = red;
    material.base_colour[1] = green;
    material.base_colour[2] = blue;
    material.metallic = 0.0F;
    material.roughness = 0.5F;
    return material;
}

}  // namespace

/// The null device draws nothing, so this is the hand-over between the frame and the worker alone:
/// it runs without a device, and under the thread sanitizer.
CY_TEST_CASE("edits are compiled on the worker, and a stage may go while one is") {
    const Project project;
    const auto text = [](u32 edit) {
        return product_graph("0.1, 0.6, 0." + std::to_string(edit) + ", 0, 0");
    };
    const std::string graph = project.graph("edited", text(1));
    Stage stage(project, kWidth, kHeight, rhi::BackendKind::Null);
    CY_REQUIRE(stage.ready());
    stage.frame().compile_materials_in_background(true);
    for (u32 edit = 1; edit < 4; ++edit) {
        (void)project.graph("edited", text(edit));
        (void)stage.draw({{.material = graph}});
    }
    while (stage.frame().compiling_materials()) {
        (void)stage.draw({{.material = graph}});
    }
    CY_CHECK_EQ(stage.frame().materials_compiled(), 3U);
    (void)project.graph("edited", text(5));
    (void)stage.draw({{.material = graph}});
    CY_CHECK(stage.frame().compiling_materials());
}

#if defined(CY_SHADER_SLANG) && CY_SHADER_SLANG

CY_TEST_CASE("a compiled diffuse graph is lit, tinted and shadowed as the standard material") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    const std::string graph = project.graph("product", product_graph("0.7, 0.3, 0.1, 0, 0"));
    const std::string standard = project.imported("plain", plain(0.7F, 0.3F, 0.1F));
    const auto drawn = stage.draw({{.material = graph, .tint = "0.5 1 0.8"}}, "diffuse");
    const auto expected = stage.draw({{.material = standard, .tint = "0.5 1 0.8"}});
    CY_CHECK_LE(differing(drawn, expected), 8U);
    CY_CHECK(stage.frame().material_problems().empty());
    // And the pair is worth comparing: without the block the picture is another one.
    CY_CHECK_GT(differing(drawn, stage.draw({})), 1500U);
}

CY_TEST_CASE("a compiled graph takes a spot's shadow, and throws one, as the standard material") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    // A block that floats between the lamp and another: its shadow falls on that one.
    const auto pair = [](const std::string& material) {
        return std::vector<Object>{{.material = material, .y = -0.7F},
                                   {.name = "Over", .material = material, .x = 0.9F, .y = 0.9F}};
    };
    const std::string graph = project.graph("product", product_graph("0.7, 0.3, 0.1, 0, 0"));
    const std::string standard = project.imported("plain", plain(0.7F, 0.3F, 0.1F));
    const auto drawn = stage.draw(pair(graph), "spot-graph", Light::Spot);
    const auto expected = stage.draw(pair(standard), "spot-standard", Light::Spot);
    CY_CHECK_LE(differing(drawn, expected), 8U);
    CY_CHECK(stage.frame().material_problems().empty());
    CY_CHECK_GT(stage.frame().spot_shadow_device_ms(), 0.0);
    // The top of the lower block, which the other one covers from the lamp.
    const auto through = stage.draw(pair(graph), "spot-graph-through", Light::SpotThrough);
    const auto top = [](const std::vector<u32>& pixels) {
        u32 sum = 0;
        for (u32 y = 54; y < 60; ++y) {
            for (u32 x = 92; x < 102; ++x) {
                sum += pixels[(y * kWidth) + x] & 0xFFU;
            }
        }
        return sum / 60U;
    };
    std::printf("the covered top: %u, and %u with no map\n", top(drawn), top(through));
    CY_CHECK_LT(top(drawn) + 50U, top(through));
}

CY_TEST_CASE(
    "a cut-out and a two-sided model take a spot's shadow, and throw one, as a solid one") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    const auto pair = [](const std::string& below, const std::string& over) {
        return std::vector<Object>{{.material = below, .y = -0.7F},
                                   {.name = "Over", .material = over, .x = 0.9F, .y = 0.9F}};
    };
    const std::string solid = project.imported("solid", plain(0.7F, 0.3F, 0.1F));
    const auto expected = stage.draw(pair(solid, solid), "spot-solid", Light::Spot);
    const auto through = stage.draw(pair(solid, solid), nullptr, Light::SpotThrough);
    // What the maps darken, and a picture in which a model reads none of them is far from it.
    CY_CHECK_GT(differing(expected, through, 20), 300U);

    import::StandardMaterial sheet = plain(0.7F, 0.3F, 0.1F);
    sheet.double_sided = true;
    import::StandardMaterial leaf = plain(0.7F, 0.3F, 0.1F);
    leaf.alpha_mode = 1U;
    leaf.alpha_cutoff = 0.5F;
    for (const auto& [name, material] : {std::pair{"sheet", sheet}, std::pair{"leaf", leaf}}) {
        const std::string own = project.imported(name, material);
        const auto drawn = stage.draw(pair(own, own), name, Light::Spot);
        CY_CHECK(stage.frame().material_problems().empty());
        std::printf("%s: %zu pixels from the solid one\n", name, differing(drawn, expected, 8));
        CY_CHECK_LE(differing(drawn, expected, 8), 60U);
    }
    // One that is cut away whole is not in the lamp's way.
    leaf.base_colour[3] = 0.1F;
    const auto open =
        stage.draw(pair(solid, project.imported("gone", leaf)), "spot-gone", Light::Spot);
    const auto alone = stage.draw({{.material = solid, .y = -0.7F}}, nullptr, Light::Spot);
    CY_CHECK_LE(differing(open, alone), 8U);
}

CY_TEST_CASE("a graph with an image too many for the frame is refused, and the frame drawn") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    u64 made = 0;
    const auto image = [&] {
        // No two alike, or they would be one.
        return project.speck(made++);
    };
    std::vector<Object> objects;
    // A world holds fewer imported materials, of one image each, than the table has slots.
    for (u32 index = 0; index < 100U; ++index) {
        import::StandardMaterial material = plain(1.0F, 1.0F, 1.0F);
        material.map(import::StandardMap::BaseColor).texture = image();
        objects.push_back(
            {.material = project.imported("image" + std::to_string(index), material)});
    }
    // Graphs take the rest.
    const auto add_graph = [&](u32 images) {
        GraphText graph;
        u32 colour = graph.constant("float3", "0.1, 0.1, 0.1, 0, 0");
        for (u32 index = 0; index < images; ++index) {
            char text[AssetId::kTextLength + 1] = {};
            (void)image().format(text);
            const u32 product = graph.node("multiply");
            graph.wire(colour, product, "a");
            graph.wire(graph.image("image" + std::to_string(index), text), product, "b");
            colour = product;
        }
        const u32 diffuse = graph.node("diffuse");
        graph.wire(colour, diffuse, "colour");
        graph.finish(diffuse);
        objects.push_back(
            {.material = project.graph("images" + std::to_string(made), graph.text())});
    };
    add_graph(8);
    add_graph(8);
    add_graph(5);
    CY_REQUIRE(stage.render(objects, Light::Spot).has_value());
    CY_REQUIRE(stage.frame().material_problems().empty());

    // The frame keeps the last six slots, and the spots' is the first of them.
    while (stage.frame().material_problems().empty() &&
           made < rendering::pipeline::kMaterialTextureSlots) {
        add_graph(1);
        CY_REQUIRE(stage.render(objects, Light::Spot).has_value());
    }
    std::printf("%u images are one too many\n", static_cast<u32>(made));
    for (const MaterialProblem& problem : stage.frame().material_problems()) {
        std::printf("%s: %s\n", problem.material.c_str(), std::string(problem.reason).c_str());
    }
    CY_CHECK_EQ(made, rendering::pipeline::kMaterialTextureSlots - 5U);
    CY_REQUIRE_EQ(stage.frame().material_problems().size(), 1U);
    CY_CHECK_NE(std::string_view(stage.frame().material_problems()[0].reason).find("no room"),
                std::string_view::npos);
    CY_CHECK(stage.render(objects, Light::Sun).has_value());
}

CY_TEST_CASE("a graph that moves its vertices moves its shadow too") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    GraphText graph;
    const u32 colour = graph.constant("float3", "0.7, 0.3, 0.1, 0, 0");
    const u32 diffuse = graph.node("diffuse");
    graph.wire(colour, diffuse, "colour");
    const u32 lift = graph.constant("float3", "0, 0.5, 0, 0, 0");
    const u32 vertex = graph.node("vertex_output");
    graph.wire(lift, vertex, "offset");
    graph.finish(diffuse);
    const std::string standard = project.imported("plain", plain(0.7F, 0.3F, 0.1F));
    const auto drawn = stage.draw({{.material = project.graph("lift", graph.text())}}, "vertex");
    const auto expected = stage.draw({{.material = standard, .y = 0.5F}});
    // Adding the lift in the shader rounds the silhouettes' edges by a pixel here and there.
    CY_CHECK_LE(differing(drawn, expected), 40U);
    CY_CHECK_GT(differing(drawn, stage.draw({{.material = standard}})), 500U);
}

CY_TEST_CASE("a specular graph shines and its roughness spreads the shine") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    const auto graph_of = [&](const char* name, const std::string& roughness) {
        GraphText graph;
        const u32 colour = graph.constant("float3", "1, 1, 1, 0, 0");
        const u32 specular = graph.node("specular");
        // Added after the closure that reads it, as somebody editing a graph does.
        const u32 rough = graph.constant("float", roughness + ", 0, 0, 0, 0");
        graph.wire(colour, specular, "colour");
        graph.wire(rough, specular, "roughness");
        graph.finish(specular);
        return project.graph(name, graph.text());
    };
    const auto metal_of = [&](const char* name, f32 roughness) {
        import::StandardMaterial metal = plain(1.0F, 1.0F, 1.0F);
        metal.metallic = 1.0F;
        metal.roughness = roughness;
        return project.imported(name, metal);
    };
    const auto smooth = stage.draw({{.material = graph_of("smooth", "0.2")}}, "specular");
    const auto rough = stage.draw({{.material = graph_of("rough", "0.8")}});
    CY_CHECK_LE(differing(smooth, stage.draw({{.material = metal_of("s", 0.2F)}})), 8U);
    CY_CHECK_LE(differing(rough, stage.draw({{.material = metal_of("r", 0.8F)}})), 8U);
    CY_CHECK_GT(differing(smooth, rough, 8), 500U);
}

CY_TEST_CASE("an emissive graph glows as the standard material does") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    GraphText graph;
    const u32 colour = graph.constant("float3", "0, 9000, 500, 0, 0");
    const u32 emission = graph.node("emission");
    graph.wire(colour, emission, "colour");
    graph.finish(emission);
    import::StandardMaterial glow = plain(0.0F, 0.0F, 0.0F);
    glow.emissive[1] = 9000.0F;
    glow.emissive[2] = 500.0F;
    const auto drawn = stage.draw({{.material = project.graph("glow", graph.text())}}, "emission");
    const auto expected = stage.draw({{.material = project.imported("glow", glow)}});
    CY_CHECK_LE(differing(drawn, expected), 8U);
    CY_CHECK_GT(mean(drawn, kWidth / 2, 1), mean(drawn, kWidth / 2, 0) + 60U);
}

CY_TEST_CASE("a graph samples its images, at the level the distance asks for") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    // Two images after a three-component parameter: where each one's index lands in the block is
    // the shader's layout, and the second is the one that is seen.
    GraphText graph;
    const u32 scale = graph.parameter("scale", "float3", "1, 1, 1, 0, 0");
    const u32 white = graph.image("first", project.white());
    const u32 halves = graph.image("second", project.halves());
    const u32 pair = graph.node("multiply");
    const u32 scaled = graph.node("multiply");
    const u32 diffuse = graph.node("diffuse");
    graph.wire(white, pair, "a");
    graph.wire(halves, pair, "b");
    graph.wire(pair, scaled, "a");
    graph.wire(scale, scaled, "b");
    graph.wire(scaled, diffuse, "colour");
    graph.finish(diffuse);
    import::StandardMaterial imported = plain(1.0F, 1.0F, 1.0F);
    imported.map(import::StandardMap::BaseColor).texture = project.halves_id();
    const auto drawn = stage.draw({{.material = project.graph("image", graph.text())}}, "image");
    const auto expected = stage.draw({{.material = project.imported("image", imported)}});
    CY_CHECK_LE(differing(drawn, expected), 8U);
    CY_CHECK_GT(differing(drawn, stage.draw({{.material = ""}}), 16), 500U);
}

CY_TEST_CASE("objects share one compile of a graph and keep their own parameters") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    const std::string text = product_graph("0.1, 0.6, 0.1, 0, 0");
    const std::string graph = project.graph("shared", text);
    const std::string copy = project.graph("copy", text);
    const auto drawn =
        stage.draw({{.name = "Red", .material = graph, .x = -1.5F, .albedo = "0.8 0.05 0.05"},
                    {.name = "Default", .material = graph},
                    {.name = "Blue", .material = copy, .x = 1.5F, .albedo = "0.05 0.05 0.8"}},
                   "shared");
    // Two files with one text are one graph.
    CY_CHECK_EQ(stage.frame().materials_compiled(), 1U);
    constexpr u32 kColumns[3] = {44, 96, 148};
    CY_CHECK_GT(mean(drawn, kColumns[0], 0), mean(drawn, kColumns[0], 2) + 60U);
    CY_CHECK_GT(mean(drawn, kColumns[1], 1), mean(drawn, kColumns[1], 0) + 40U);
    CY_CHECK_GT(mean(drawn, kColumns[2], 2), mean(drawn, kColumns[2], 0) + 60U);
    // A new value is written, not compiled.
    (void)stage.draw({{.name = "Red", .material = graph, .albedo = "0.2 0.2 0.2"}});
    CY_CHECK_EQ(stage.frame().materials_compiled(), 1U);
}

CY_TEST_CASE("a material that cannot be drawn costs its own object and says why") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    GraphText glass;
    const u32 colour = glass.constant("float3", "0.4, 0.6, 0.8, 0, 0");
    const u32 diffuse = glass.node("diffuse");
    glass.wire(colour, diffuse, "colour");
    glass.finish(diffuse, "0.4, 0, 0, 0, 0");
    GraphText leaf;
    const u32 green = leaf.constant("float3", "0.1, 0.6, 0.1, 0, 0");
    const u32 surface = leaf.node("diffuse");
    leaf.wire(green, surface, "colour");
    const u32 cut = leaf.parameter("coverage", "float", "1, 0, 0, 0, 0");
    const u32 output = leaf.node("output");
    leaf.wire(surface, output, "surface");
    leaf.wire(cut, output, "opacity");
    GraphText nameless;
    const u32 unset = nameless.image("picture", "");
    const u32 painted = nameless.node("diffuse");
    nameless.wire(unset, painted, "colour");
    nameless.finish(painted);
    const std::string good = project.graph("good", product_graph("0.1, 0.6, 0.1, 0, 0"));

    const auto reason_for = [&](const std::string& material) -> std::string {
        const auto drawn = stage.draw({{.name = "Broken", .material = material, .x = -1.5F},
                                       {.name = "Fine", .material = good, .x = 1.5F}},
                                      "refused");
        CY_CHECK(magenta(drawn, 44));
        CY_CHECK_FALSE(magenta(drawn, 148));
        CY_CHECK_GT(mean(drawn, 148, 1), mean(drawn, 148, 0) + 40U);
        const auto problems = stage.frame().material_problems();
        CY_REQUIRE_EQ(problems.size(), 1U);
        CY_CHECK_EQ(problems[0].object, "Broken");
        CY_CHECK_EQ(problems[0].material, material);
        return problems[0].reason;
    };
    CY_CHECK_NE(reason_for(project.graph("glass", glass.text())).find("see-through"),
                std::string::npos);
    CY_CHECK_NE(reason_for(project.graph("leaf", leaf.text())).find("cut-out"), std::string::npos);
    CY_CHECK_NE(reason_for(project.graph("nameless", nameless.text())).find("names no image"),
                std::string::npos);
    (void)reason_for(project.graph("rubbish", "cygraph 1\nnot a graph\n"));
    (void)reason_for("materials/missing.cygraph");
    (void)reason_for("missing-imported-material");

    // Mended, it is drawn, and nothing is left to report.
    const std::string mended = project.graph("glass", product_graph("0.4, 0.6, 0.8, 0, 0"));
    CY_CHECK_FALSE(magenta(stage.draw({{.name = "Broken", .material = mended, .x = -1.5F}}), 44));
    CY_CHECK(stage.frame().material_problems().empty());
}

CY_TEST_CASE("an import made again is taken up, its material and its texture") {
    const Project project;
    import::StandardMaterial material = plain(1.0F, 1.0F, 1.0F);
    material.map(import::StandardMap::BaseColor).texture = project.halves_id();
    const std::string name = project.imported("imported", material);
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    const auto take_up = [&stage] {
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        CY_REQUIRE(stage.frame().take_up_imports().has_value());
    };
    const auto again = [&project, &name] { return Stage(project).draw({{.material = name}}); };
    const auto first = stage.draw({{.material = name}});
    take_up();
    CY_CHECK_EQ(differing(stage.draw({{.material = name}}), first), 0U);

    project.repaint_halves(0xFFC020C0U);
    CY_CHECK_EQ(differing(stage.draw({{.material = name}}), first), 0U);
    take_up();
    const auto repainted = stage.draw({{.material = name}});
    CY_CHECK_GT(differing(repainted, first, 20), 500U);
    CY_CHECK_LE(differing(repainted, again()), 8U);

    material.map(import::StandardMap::BaseColor).texture = AssetId{};
    material.base_colour[2] = 0.0F;
    material.double_sided = true;
    (void)project.imported("imported", material);
    take_up();
    const auto plainly = stage.draw({{.material = name}});
    CY_CHECK_GT(differing(plainly, repainted, 20), 500U);
    CY_CHECK_LE(differing(plainly, again()), 8U);
}

CY_TEST_CASE("textures of the same bytes are one, until one of them changes") {
    const Project project;
    import::StandardMaterial first = plain(1.0F, 1.0F, 1.0F);
    import::StandardMaterial second = first;
    first.map(import::StandardMap::BaseColor).texture = project.halves_id();
    second.map(import::StandardMap::BaseColor).texture = project.halves_again();
    const std::vector<Object> pair = {{.material = project.imported("first", first), .x = -1.2F},
                                      {.material = project.imported("second", second), .x = 1.2F}};
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    const auto before = stage.draw(pair);
    CY_CHECK_EQ(stage.frame().resident_textures(), 1U);
    (void)project.halves_again(0xFFC020C0U);
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    CY_REQUIRE(stage.frame().take_up_imports().has_value());
    const auto after = stage.draw(pair);
    CY_CHECK_EQ(stage.frame().resident_textures(), 2U);
    // The left half is the first object's, but for the bounce between them.
    usize left = 0;
    usize right = 0;
    for (usize pixel = 0; pixel < after.size(); ++pixel) {
        const bool changed = apart(before[pixel], after[pixel], 20);
        (pixel % kWidth < (kWidth / 2) - 8 ? left : right) += changed ? 1U : 0U;
    }
    CY_CHECK_EQ(left, 0U);
    CY_CHECK_GT(right, 200U);
}

CY_TEST_CASE("more textures than the frame holds cost the objects beyond, and no other") {
    const Project project;
    constexpr u32 kObjects = 66;
    const AssetId specks = project.specks(2ULL * kObjects);
    std::vector<Object> objects;
    std::vector<Object> plainly;
    for (u32 index = 0; index < kObjects; ++index) {
        import::StandardMaterial material = plain(1.0F, 0.2F, 0.2F);
        material.map(import::StandardMap::BaseColor).texture = AssetId{specks.high(), 2ULL * index};
        material.map(import::StandardMap::Emissive).texture =
            AssetId{specks.high(), (2ULL * index) + 1U};
        const std::string name = "Many" + std::to_string(index);
        objects.push_back({.name = name,
                           .material = project.imported(name, material),
                           .x = index == 0 ? 0.0F : 100.0F});
        plainly.push_back(objects.back());
        if (index != 0) {
            plainly.back().material.clear();
        }
    }
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    // A spot that casts takes the last slot the frame may need, and a soft light takes one of those
    // that the frame has no need of.
    for (const Light light : {Light::Spot, Light::SoftSun, Light::SoftSpot}) {
        const auto alone = stage.draw(plainly, nullptr, light);
        const auto crowded = stage.draw(objects, nullptr, light);
        CY_CHECK_EQ(differing(crowded, alone), 0U);
    }
    CY_CHECK_GT(differing(stage.draw(objects, nullptr, Light::SoftSpot),
                          stage.draw(objects, nullptr, Light::Spot)),
                100U);
    const auto& problems = stage.frame().material_problems();
    CY_REQUIRE(!problems.empty());
    CY_CHECK_LT(problems.size(), 10U);
    CY_CHECK(problems.back().object == "Many65");
    CY_CHECK(std::string(problems.back().reason).find("no room for another texture") !=
             std::string::npos);
}

CY_TEST_CASE("an import that no longer fits costs its own object, and the rest is taken up") {
    const Project project;
    // Every slot a material may have is held, two of the materials in one by their bytes.
    constexpr u64 kHeld = rendering::pipeline::kMaterialTextureSlots - 6U;
    const AssetId specks = project.specks(kHeld - 1U);
    std::vector<Object> objects;
    const auto add = [&](const std::string& name, AssetId texture, AssetId glow, f32 x) {
        import::StandardMaterial material = plain(1.0F, 1.0F, 1.0F);
        material.map(import::StandardMap::BaseColor).texture = texture;
        material.map(import::StandardMap::Emissive).texture = glow;
        objects.push_back({.name = name, .material = project.imported(name, material), .x = x});
    };
    add("First", project.halves_id(), AssetId{}, -1.5F);
    add("Repainted", AssetId{specks.high(), 0}, AssetId{}, 0.0F);
    add("Second", project.halves_again(), AssetId{}, 1.5F);
    for (u64 speck = 1; speck + 1U < kHeld; speck += 2) {
        const bool pair = speck + 2U < kHeld;
        add("Far" + std::to_string(speck), AssetId{specks.high(), speck},
            pair ? AssetId{specks.high(), speck + 1U} : AssetId{}, 100.0F);
    }
    const std::string shape = project.mesh(1.0F);
    objects.push_back({.name = "Shape", .material = "", .x = 100.0F, .mesh = shape.c_str()});
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    (void)stage.draw(objects);
    CY_CHECK(stage.frame().material_problems().empty());
    CY_CHECK_EQ(stage.frame().resident_textures(), kHeld);

    const auto take_up = [&stage] {
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        return stage.frame().take_up_imports();
    };
    // The two part, so there is one image more than there is room for. In the same import a mesh
    // changes and another image does.
    (void)project.halves_again(0xFFC020C0U);
    (void)project.speck(0, 0xFF20C020U);
    (void)project.mesh(2.0F);
    CY_REQUIRE(take_up().has_value());
    objects.back().x = 0.0F;
    objects.back().y = 1.2F;
    objects[1].x = 0.0F;
    const auto full = stage.draw(objects, "full");
    CY_REQUIRE_EQ(stage.frame().material_problems().size(), 1U);
    const std::string refused = stage.frame().material_problems()[0].object;
    CY_CHECK_NE(std::string_view(stage.frame().material_problems()[0].reason).find("no room"),
                std::string_view::npos);
    // The far ones were there before it, and what is in sight is its own or magenta.
    CY_CHECK_EQ(magenta(full, 44), refused == "First");
    CY_CHECK_EQ(magenta(full, 148), refused == "Second");
    Stage fresh(project);
    const std::vector<Object> shape_alone = {objects.back()};
    CY_CHECK_LE(differing(stage.draw(shape_alone), fresh.draw(shape_alone)), 8U);

    // One of the bytes there are already needs no slot, and everything is drawn again.
    (void)project.halves_again();
    CY_REQUIRE(take_up().has_value());
    (void)stage.draw(objects);
    CY_CHECK(stage.frame().material_problems().empty());
}

CY_TEST_CASE("a mesh imported again is drawn in its new shape, and a damaged one as it was") {
    const Project project;
    const std::string shape = project.mesh(0.6F);
    const std::vector<Object> objects = {
        {.name = "Shape", .material = "", .x = -1.0F, .mesh = shape.c_str()},
        {.name = "Block", .material = "", .x = 1.0F}};
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    const auto take_up = [&stage] {
        std::this_thread::sleep_for(std::chrono::milliseconds(600));
        return stage.frame().take_up_imports();
    };
    const auto small = stage.draw(objects, "mesh-small");
    (void)project.mesh(1.4F);
    CY_REQUIRE(take_up().has_value());
    const auto large = stage.draw(objects, "mesh-large");
    CY_CHECK_GT(differing(small, large, 20), 300U);
    CY_CHECK_LE(differing(large, Stage(project).draw(objects)), 8U);

    project.damage(shape);
    CY_CHECK_FALSE(take_up().has_value());
    CY_CHECK_EQ(differing(stage.draw(objects), large), 0U);
}

CY_TEST_CASE("an edited graph compiles beside the frame, which keeps the last look until then") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    const std::string green = product_graph("0.1, 0.6, 0.1, 0, 0");
    const std::string graph = project.graph("edited", green);
    const std::vector<Object> scene = {{.material = graph}};
    std::vector<u32> before;
    const f64 inline_ms = milliseconds([&] { before = stage.draw(scene); });
    stage.frame().compile_materials_in_background(true);
    (void)project.graph("edited", product_graph("0.8, 0.05, 0.05, 0, 0"));
    std::vector<u32> meanwhile;
    const f64 beside_ms = milliseconds([&] { meanwhile = stage.draw(scene); });
    CY_CHECK_EQ(differing(before, meanwhile), 0U);
    CY_CHECK(stage.frame().compiling_materials());
    // Frames go on being drawn until the one that takes the new program up.
    std::vector<u32> after = meanwhile;
    f64 switch_ms = 0.0;
    const f64 compile_ms = milliseconds([&] {
        while (stage.frame().compiling_materials()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            switch_ms = milliseconds([&] { after = stage.draw(scene); });
        }
    });
    CY_CHECK_GT(mean(after, kWidth / 2, 0), mean(after, kWidth / 2, 1) + 60U);
    CY_CHECK_EQ(stage.frame().materials_compiled(), 2U);
    std::printf(
        "first frame, compiled inline %.0f ms; a frame beside a compile %.1f ms; the compile "
        "%.0f ms; the frame that switches %.1f ms\n",
        inline_ms, beside_ms, compile_ms, switch_ms);
}

CY_TEST_CASE("compiled graphs at 1080p, beside the standard material") {
    const Project project;
    Stage stage(project, 1920, 1080);
    if (!stage.ready()) {
        return;
    }
    GraphText image;
    const u32 halves = image.image("picture", project.halves());
    const u32 painted = image.node("diffuse");
    image.wire(halves, painted, "colour");
    image.finish(painted);
    GraphText metal;
    const u32 copper = metal.constant("float3", "0.95, 0.64, 0.54, 0, 0");
    const u32 rough = metal.constant("float", "0.25, 0, 0, 0, 0");
    const u32 shine = metal.node("specular");
    metal.wire(copper, shine, "colour");
    metal.wire(rough, shine, "roughness");
    metal.finish(shine);
    GraphText glow;
    const u32 light = glow.constant("float3", "300, 6000, 9000, 0, 0");
    const u32 emission = glow.node("emission");
    glow.wire(light, emission, "colour");
    glow.finish(emission);
    const std::string names[] = {project.graph("clay", product_graph("0.7, 0.3, 0.1, 0, 0")),
                                 project.graph("image", image.text()),
                                 project.graph("metal", metal.text()),
                                 project.graph("glow", glow.text())};
    const std::string standard = project.imported("plain", plain(0.7F, 0.3F, 0.1F));
    std::vector<Object> graphs;
    std::vector<Object> plains;
    graphs.reserve(std::size(names));
    plains.reserve(std::size(names));
    for (u32 index = 0; index < 4; ++index) {
        const f32 x = -2.4F + (1.6F * static_cast<f32>(index));
        graphs.push_back({.material = names[index], .x = x, .mesh = kSphere});
        plains.push_back({.material = standard, .x = x, .mesh = kSphere});
    }
    (void)stage.draw(plains, "standard-1080p");
    (void)stage.draw(graphs, "graphs-1080p");
    // In turns, so that the device's clock is the same for both.
    std::vector<f64> plain_times;
    std::vector<f64> graph_times;
    const auto measure = [&](const std::vector<Object>& scene, std::vector<f64>& times) {
        (void)stage.draw(scene);
        for (u32 frame = 0; frame < 20; ++frame) {
            times.push_back(milliseconds([&] { (void)stage.draw(scene); }));
        }
    };
    for (u32 turn = 0; turn < 6; ++turn) {
        measure(plains, plain_times);
        measure(graphs, graph_times);
    }
    const auto median = [](std::vector<f64>& times) {
        std::ranges::sort(times);
        return times[times.size() / 2];
    };
    const f64 plain_ms = median(plain_times);
    const f64 graph_ms = median(graph_times);
    CY_CHECK(stage.frame().material_problems().empty());
    CY_CHECK_EQ(stage.frame().materials_compiled(), 4U);
    std::printf(
        "1920x1080, read back: four standard materials %.2f ms, four compiled graphs %.2f ms\n",
        plain_ms, graph_ms);
}

CY_TEST_CASE("Slang's Metal text for a scene graph still takes the Metal bindings") {
    // The text only: whether Metal compiles and draws it is the Metal suite's to say.
    const auto bind = [](const std::string& graph, bool standard_vertex) {
        auto program = compile_scene_program({graph, {}, shader::Target::Msl}, allocator());
        CY_REQUIRE(program.has_value());
        CY_CHECK_EQ(program->stages.standard_vertex, standard_vertex);
        const auto text = [](const shader::TargetArtefact& artefact) {
            return std::string(reinterpret_cast<const char*>(artefact.bytes().data()),
                               artefact.bytes().size());
        };
        std::string fragment = text(program->stages.fragment);
        CY_CHECK(bind_scene_metal(fragment, rhi::ShaderStage::Fragment).has_value());
        if (!standard_vertex) {
            std::string visible = text(program->stages.visible);
            CY_CHECK(bind_scene_metal(visible, rhi::ShaderStage::Vertex).has_value());
        }
    };
    bind(product_graph("0.1, 0.6, 0.1, 0, 0"), true);
    GraphText local;
    const u32 position = local.node("object_position");
    const u32 diffuse = local.node("diffuse");
    local.wire(position, diffuse, "colour");
    local.finish(diffuse);
    bind(local.text(), false);
}

#else

CY_TEST_CASE("without a shader compiler a flat graph is drawn and any other refused by name") {
    const Project project;
    Stage stage(project);
    if (!stage.ready()) {
        return;
    }
    GraphText flat;
    const u32 colour = flat.constant("float3", "0.7, 0.3, 0.1, 0, 0");
    const u32 diffuse = flat.node("diffuse");
    flat.wire(colour, diffuse, "colour");
    // The editor's own starting graph: one constant is the closure's weight and the opacity.
    const u32 one = flat.constant("float", "1, 0, 0, 0, 0");
    const u32 output = flat.node("output");
    flat.wire(one, diffuse, "weight");
    flat.wire(one, output, "opacity");
    flat.wire(diffuse, output, "surface");
    const std::string standard = project.imported("plain", plain(0.7F, 0.3F, 0.1F));
    const auto drawn = stage.draw({{.material = project.graph("flat", flat.text())}});
    CY_CHECK_LE(differing(drawn, stage.draw({{.material = standard}})), 8U);
    CY_CHECK(stage.frame().material_problems().empty());

    const std::string product = project.graph("product", product_graph("0.7, 0.3, 0.1, 0, 0"));
    CY_CHECK(magenta(stage.draw({{.material = product}}), kWidth / 2));
    const auto problems = stage.frame().material_problems();
    CY_REQUIRE_EQ(problems.size(), 1U);
    CY_CHECK_NE(std::string_view(problems[0].reason).find("Slang"), std::string_view::npos);

    // The refusal comes from the worker too, some frames after the edit.
    stage.frame().compile_materials_in_background(true);
    (void)project.graph("product", product_graph("0.1, 0.6, 0.1, 0, 0"));
    (void)stage.draw({{.material = product}});
    while (stage.frame().compiling_materials()) {
        (void)stage.draw({{.material = product}});
    }
    CY_CHECK_EQ(stage.frame().material_problems().size(), 1U);
    CY_CHECK_EQ(stage.frame().materials_compiled(), 2U);
}

#endif
