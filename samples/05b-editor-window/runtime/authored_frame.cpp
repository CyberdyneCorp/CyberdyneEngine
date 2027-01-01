// SPDX-License-Identifier: MIT
#include "authored_frame.h"

#include "ground_materials.h"
#include "shaders/cloud_fragment_msl.h"
#include "shaders/cloud_fragment_spirv.h"
#include "shaders/cloud_vertex_msl.h"
#include "shaders/cloud_vertex_spirv.h"

#include "painted_plants.h"
#include "scene_materials.h"
#include "skinned_characters.h"
#include "wind_field_preview.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/math/projection.h>
#include <cy/core/memory/hash.h>
#include <cy/graph/material/lower_material.h>
#include <cy/graph/text.h>
#include <cy/import/mesh.h>
#include <cy/import/model.h>
#include <cy/import/primitive.h>
#include <cy/rendering/gi/debug_views.h>
#include <cy/rendering/gi_gpu/gpu_frame.h>
#include <cy/rendering/material/standard.h>
#include <cy/rendering/pipeline/coarse_casters.h>
#include <cy/rendering/pipeline/texture_reload.h>
#include <cy/rendering/skinning/frame_skinning.h>
#include <cy/rendering/skinning/skinned_scene.h>
#include <cy/rendering/sky_gpu/cloud_density_pass.h>
#include <cy/servers/render/geometry/skin_dispatch.h>
#include <cy/servers/render/mesh.h>
#include <cy/servers/render/sort.h>
#include <cy/terrain/region.h>

#include "ocean_preview.h"
#include "under_water_pass.h"
#include "water_bodies.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <limits>
#include <string_view>
#include <tuple>

namespace cy::sample::editor_window {
namespace {

namespace ser = scene::serialization;
using namespace rendering;
using namespace rendering::assembly;
using namespace rendering::pipeline;

Vec3 point(const Mat4& matrix, Vec3 model) noexcept;

constexpr u32 kCapacity = 4096;
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
constexpr u32 kVfxCapacity = 4096;
#endif
constexpr u32 kMaterialCapacity = 128;
/// The material slot the skinned preview is drawn with: the last one, which authored materials
/// never take (`material_slot` stops short of it).
constexpr u32 kSkinnedMaterialSlot = kMaterialCapacity - 1;
/// The painted plants' materials, before it.
constexpr u32 kPlantMaterials = 16;
constexpr u32 kFirstPlantMaterial = kSkinnedMaterialSlot - kPlantMaterials;
/// What an object is drawn with when its own material cannot be, before those.
constexpr u32 kErrorMaterialSlot = kFirstPlantMaterial - 1;
/// How far, in metres a second, the field that materials read their wind from may be behind a wind
/// that is still changing.
constexpr f32 kWindFieldStep = 0.5F;
constexpr const char* kTexturesFull = "the frame has no room for another texture";
/// The scene's instances, then the painted plants.
constexpr u32 kRows = kCapacity + PaintedPlants::kCapacity;
constexpr u32 kDraws = kCapacity * 16U;
constexpr u32 kLights = 256;
constexpr const char* kPosedGraph =
    "an animated character takes an imported material or a graph of one colour";

/// The identity the skinned preview is placed under. No authored node has it: identities are the
/// editor's stable node ids, and this one is reserved.
constexpr u64 kSkinnedIdentity = ~u64{0} - 1;
/// The reference its bind-pose mesh is kept under in the rigid streams, where its UVs are read.
constexpr std::string_view kSkinnedMesh = "editor:skinned-preview";
constexpr rhi::Format kOutputFormat = rhi::Format::Rgba8Srgb;
/// The editor preview's studio fill: the flat ambient the Editor view adds to the sky's.
constexpr f32 kStudioFill = 12000.0F;
/// About two texels of the sun's map, whatever the size of the world: what cy/frame.slang adds to a
/// depth before it is compared.
constexpr f32 kShadowBias = 1.0F / static_cast<f32>(kSunWorldTile);
/// The error material's radiance: about a sunlit wall's.
constexpr f32 kErrorGlow = 6000.0F;

/// `CyMaterialFieldBinding` in the generated Slang prelude: a scalar followed by a float3. The
/// buffer is separate from the material's authored parameter block so field origin changes do not
/// depend on the graph compiler's parameter layout.
struct alignas(16) SceneFieldBinding {
    u32 slot = 0;
    u32 padding[3] = {};
    f32 camera_to_image[3] = {};
    f32 trailing_padding = 0.0F;
};
static_assert(sizeof(SceneFieldBinding) == 32);
static_assert(offsetof(SceneFieldBinding, camera_to_image) == 16);

/// Milliseconds from a pair's first stamp to its second, or zero without both.
[[nodiscard]] f64 between_stamps(const rendering::FrameTimestamps& timer) noexcept {
    u64 stamps[2] = {};
    const bool timed = timer.read(Span<u64>(stamps)) && stamps[1] >= stamps[0];
    return timed ? static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6 : 0.0;
}

}  // namespace

namespace {

const ser::WorldValue* field_value(const ser::World& world, const ser::WorldNode& node,
                                   std::string_view type_name, std::string_view field_name) {
    for (const ser::WorldComponent& component : node.components()) {
        const ser::WorldTypeDecl* type = world.type(component.file_type);
        if (type == nullptr || world.text(type->name) != type_name) {
            continue;
        }
        for (const ser::WorldFieldDecl& declaration : type->fields()) {
            if (world.text(declaration.name) != field_name) {
                continue;
            }
            const ser::WorldField* field = component.find(declaration.file_field);
            return field == nullptr ? nullptr : &field->value;
        }
    }
    return nullptr;
}

std::string field_reference(const ser::World& world, const ser::WorldNode& node,
                            std::string_view type_name, std::string_view field_name) {
    const ser::WorldValue* value = field_value(world, node, type_name, field_name);
    if (value == nullptr || value->kind != ser::WorldValueKind::Text) {
        return {};
    }
    const Span<const u8> bytes = world.blob(*value);
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

f32 light_float(const ser::World& world, const ser::WorldNode& node, std::string_view name,
                f32 fallback) noexcept {
    const ser::WorldValue* value = field_value(world, node, "LightSource", name);
    return value != nullptr && value->kind == ser::WorldValueKind::Float ? value->lanes[0]
                                                                         : fallback;
}

bool light_enabled(const ser::World& world, const ser::WorldNode& node) noexcept {
    const ser::WorldValue* value = field_value(world, node, "LightSource", "enabled");
    return value == nullptr || (value->kind == ser::WorldValueKind::Bool && value->integer != 0);
}

bool has_light_source(const ser::World& world, const ser::WorldNode& node) noexcept {
    return field_value(world, node, "LightSource", "kind") != nullptr;
}

bool mesh_shadow_flag(const ser::World& world, const ser::WorldNode& node,
                      std::string_view name) noexcept {
    const ser::WorldValue* value = field_value(world, node, "MeshRenderer", name);
    return value == nullptr || (value->kind == ser::WorldValueKind::Bool && value->integer != 0);
}

bool append_light(const ser::World& world, const ser::WorldNode& node, const Mat4& matrix,
                  Array<render::LightDescription>& lights) noexcept {
    const ser::WorldValue* kind = field_value(world, node, "LightSource", "kind");
    if (kind == nullptr || kind->kind != ser::WorldValueKind::Int || !light_enabled(world, node)) {
        return true;
    }
    if (kind->integer < 0 || kind->integer >= static_cast<i64>(render::LightKind::Count)) {
        return true;
    }
    render::LightDescription light;
    light.kind = static_cast<render::LightKind>(kind->integer);
    light.transform.translation = point(matrix, Vec3{});
    const Vec3 forward =
        normalize(point(matrix, Vec3{0.0F, 0.0F, -1.0F}) - light.transform.translation);
    const Vec3 up = normalize(point(matrix, Vec3{0.0F, 1.0F, 0.0F}) - light.transform.translation);
    light.transform.rotation = Quat::look_rotation(forward, up);
    light.color[0] = light_float(world, node, "color.r", 1.0F);
    light.color[1] = light_float(world, node, "color.g", 1.0F);
    light.color[2] = light_float(world, node, "color.b", 1.0F);
    light.intensity = light_float(world, node, "intensity", 1000.0F);
    light.range = light_float(world, node, "range", 10.0F);
    light.inner_cone_radians = light_float(world, node, "inner_cone", 0.0F);
    light.outer_cone_radians = light_float(world, node, "outer_cone", 0.7853981634F);
    light.source_width = light_float(world, node, "source_width", 0.0F);
    light.source_height = light_float(world, node, "source_height", 0.0F);
    const ser::WorldValue* two_sided = field_value(world, node, "LightSource", "two_sided");
    light.two_sided = two_sided != nullptr && two_sided->kind == ser::WorldValueKind::Bool &&
                      two_sided->integer != 0;
    const ser::WorldValue* casts_shadow = field_value(world, node, "LightSource", "casts_shadow");
    light.casts_shadow =
        casts_shadow == nullptr ||
        (casts_shadow->kind == ser::WorldValueKind::Bool && casts_shadow->integer != 0);
    light.stable_id = node.identity;
    return static_cast<bool>(lights.push_back(light));
}

std::string mesh_reference(const ser::World& world, const ser::WorldNode& node) {
    return field_reference(world, node, "MeshRenderer", "mesh");
}

/// The reference the editor's evaluated terrain is kept under. Never a file: `resolve_meshes`
/// loads what `MeshRenderer.mesh` names, and no node names this.
constexpr std::string_view kTerrainMesh = "editor:terrain";

bool is_terrain_root(const ser::World& world, const ser::WorldNode& node) noexcept {
    return field_value(world, node, "TerrainAuthoring", "source") != nullptr;
}

[[nodiscard]] f32 field_of_view(const first_light::Camera& camera) noexcept {
    return camera.fov_y_radians > 0.0F ? camera.fov_y_radians : 0.9F;
}

/// Whether a matrix moves a mesh and does nothing else to it.
bool only_translates(const Mat4& matrix) noexcept {
    const Vec3 origin = point(matrix, Vec3{});
    const Vec3 axes[] = {Vec3{1, 0, 0}, Vec3{0, 1, 0}, Vec3{0, 0, 1}};
    return std::ranges::all_of(
        axes, [&](Vec3 axis) { return length(point(matrix, axis) - origin - axis) < 1.0e-4F; });
}

[[nodiscard]] Expected<rhi::BufferHandle, Error> upload(rhi::Device& device, const char* name,
                                                        const void* source, u64 bytes,
                                                        rhi::BufferUsage usage) noexcept {
    rhi::BufferDescription description;
    description.name = name;
    description.size = std::max<u64>(bytes, 16);
    description.usage = usage;
    description.memory = rhi::MemoryUse::HostVisibleDeviceLocal;
    Expected<rhi::BufferHandle, Error> buffer = device.create_buffer(description);
    if (!buffer) {
        return buffer;
    }
    void* mapped = device.buffer_mapped_pointer(*buffer);
    if (mapped == nullptr) {
        device.destroy_buffer(*buffer);
        return fail(ErrorCode::Internal, "authored frame: upload buffer was not mapped");
    }
    if (bytes != 0) {
        std::memcpy(mapped, source, static_cast<usize>(bytes));
    }
    return buffer;
}

/// One vertex of the normal stream.
using PackedNormal = std::array<u16, 4>;

PackedNormal packed_normal(const import::MeshData& data, usize vertex) noexcept {
    const Vec3 normal = data.normals.empty() ? Vec3{0, 1, 0} : data.normals[vertex];
    const Vec3 tangent = data.tangents.empty() ? Vec3{1, 0, 0} : data.tangents[vertex].xyz();
    PackedNormal packed;
    pack_normal_stream(normal, tangent, packed.data());
    return packed;
}

Vec3 point(const Mat4& matrix, Vec3 model) noexcept {
    return (matrix * Vec4{model.x, model.y, model.z, 1.0F}).xyz();
}

Aabb transformed_bounds(const Aabb& model, const Mat4& matrix) noexcept {
    Aabb result = Aabb::empty();
    for (u32 corner = 0; corner < 8; ++corner) {
        const Vec3 local{(corner & 1U) != 0U ? model.max.x : model.min.x,
                         (corner & 2U) != 0U ? model.max.y : model.min.y,
                         (corner & 4U) != 0U ? model.max.z : model.min.z};
        const Vec3 world = point(matrix, local);
        result.min = Vec3{std::min(result.min.x, world.x), std::min(result.min.y, world.y),
                          std::min(result.min.z, world.z)};
        result.max = Vec3{std::max(result.max.x, world.x), std::max(result.max.y, world.y),
                          std::max(result.max.z, world.z)};
    }
    return result;
}

f32 radius_of(const Aabb& bounds) noexcept {
    return length((bounds.max - bounds.min) * 0.5F);
}

InstanceTransform relative_transform(const Mat4& matrix, Vec3 eye) noexcept {
    InstanceTransform transform{};
    for (u32 axis = 0; axis < 3; ++axis) {
        f32* destination = transform.row0;
        if (axis == 1) {
            destination = transform.row1;
        } else if (axis == 2) {
            destination = transform.row2;
        }
        for (u32 column = 0; column < 4; ++column) {
            destination[column] = matrix.at(axis, column);
        }
    }
    transform.row0[3] -= eye.x;
    transform.row1[3] -= eye.y;
    transform.row2[3] -= eye.z;
    transform.tint[0] = 1.0F;
    transform.tint[1] = 1.0F;
    transform.tint[2] = 1.0F;
    transform.tint[3] = 1.0F;
    return transform;
}

/// By how much a matrix makes things larger, at most.
[[nodiscard]] f32 longest_axis(const Mat4& matrix) noexcept {
    f32 longest = 0.0F;
    for (u32 column = 0; column < 3; ++column) {
        longest = std::max(longest, length(Vec3{matrix.at(0, column), matrix.at(1, column),
                                                matrix.at(2, column)}));
    }
    return longest;
}

}  // namespace

struct AuthoredFrame::Mesh {
    explicit Mesh(Allocator& allocator) noexcept : coarse(allocator) {}
    std::string reference;
    import::MeshData data;
    Aabb bounds = Aabb::empty();
    u32 first_index = 0;
    u32 index_count = 0;
    i32 vertex_offset = 0;
    /// Indices the buffer keeps room for, when that is more than there are: a terrain gains
    /// triangle lists as holes are cut, and must not move the meshes after it.
    usize index_room = 0;
    /// The vertices of a terrain's full-detail tiles, which come before the coarser ones'.
    usize terrain_vertices = 0;
    /// Which of all the meshes that were loaded it is: one imported again is another, in the row
    /// and with the reference of the one before.
    u64 revision = 0;
    /// What it throws a small shadow with, behind its own indices.
    CoarseMesh coarse;
    bool coarse_made = false;
};

struct AuthoredFrame::Instance {
    u64 identity = 0;
    u32 mesh = 0;
    Aabb bounds = Aabb::empty();
    bool casts_shadow = true;
    bool receives_shadow = true;
    /// The metres of the world that one of its mesh's is.
    f32 scale = 1.0F;
    /// Its number in `characters_`, for a node drawn as it is posed.
    std::optional<u32> character;
    std::vector<u32> materials;
};

/// The skinned preview: the scene that skins it in one dispatch, its one instance, and where it
/// stands. Issue #29, the animation panel.
struct AuthoredFrame::Skinned {
    explicit Skinned(Allocator& allocator) noexcept : scene(allocator) {}

    skinning::SkinnedScene scene;
    skinning::SkinnedInstance instance;
    u64 mesh_identity = 0;
    Aabb bounds = Aabb::empty();
    Vec3 position;
    bool created = false;
    bool visible = false;
    u64 frame = 0;
};

/// One object's say over a graph's parameters.
struct AuthoredFrame::ObjectParameters {
    const ser::World& world;
    const ser::WorldNode& node;
    std::string component;
    /// The saved graph while an edit of it is previewed.
    const GraphSurface* saved = nullptr;

    /// The object's value for a parameter, or null where it has none of that kind.
    [[nodiscard]] const ser::WorldValue* override_of(std::string_view symbol,
                                                     ParameterKind kind) const noexcept;
};

struct AuthoredFrame::Readback {
    ResourceId output = kInvalidResource;
    rhi::BufferHandle buffer;
    u32 width = 0;
    u32 height = 0;
    u32 row_length = 0;
};

/// One object's use of a compiled graph: the shared program, and what is the object's own.
struct AuthoredFrame::MaterialVariant {
    u32 slot = 0;
    std::shared_ptr<const SurfacePrograms::Program> program;
    rhi::BufferHandle parameters;
    rhi::BufferHandle previous_transform;
    rhi::BufferHandle field_parameters[rhi::kMaxFramesInFlight];
    rhi::DescriptorSetHandle descriptor_set;
};

AuthoredFrame::AuthoredFrame(Allocator& allocator, rhi::Device& device) noexcept
    : allocator_(&allocator),
      device_(&device),
      assembly_(allocator),
      index_(allocator),
      graph_(allocator),
      material_program_(allocator),
      surface_programs_(allocator, device, pipelines_),
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
      vfx_records_(allocator),
#endif
      texture_server_(allocator),
      transforms_(allocator),
      row_identities_(allocator),
      lights_(allocator),
      pixels_(allocator),
      motion_texels_(allocator),
      terrain_detail_(allocator),
      lamp_shadows_(allocator),
      fog_(allocator, device),
      exposure_(allocator, device),
      bloom_(device),
      effects_(allocator, device) {
}

const ser::WorldValue* AuthoredFrame::ObjectParameters::override_of(
    std::string_view symbol, ParameterKind kind) const noexcept {
    struct Kind {
        ParameterKind parameter;
        ser::WorldValueKind value;
        usize lanes;
    };
    constexpr Kind kKinds[] = {{ParameterKind::Float, ser::WorldValueKind::Float, 1},
                               {ParameterKind::Vec2, ser::WorldValueKind::Vec2, 2},
                               {ParameterKind::Vec3, ser::WorldValueKind::Vec3, 3},
                               {ParameterKind::Vec4, ser::WorldValueKind::Vec4, 4},
                               {ParameterKind::Int, ser::WorldValueKind::Int, 0},
                               {ParameterKind::Bool, ser::WorldValueKind::Bool, 0}};
    const ser::WorldValue* value = field_value(world, node, component, symbol);
    const auto* expected =
        std::ranges::find_if(kKinds, [kind](const Kind& entry) { return entry.parameter == kind; });
    if (value == nullptr || expected == std::end(kKinds) || value->kind != expected->value) {
        return nullptr;
    }
    const Vec4* copied = saved == nullptr ? nullptr : saved->default_of(symbol);
    if (copied == nullptr || expected->lanes == 0) {
        return value;
    }
    const f32 before[4] = {copied->x, copied->y, copied->z, copied->w};
    const bool untouched =
        std::equal(before, before + expected->lanes, value->lanes,
                   [](f32 lhs, f32 rhs) { return std::abs(lhs - rhs) < 0.0001F; });
    return untouched ? nullptr : value;
}

Status AuthoredFrame::create_material_variant_layout() noexcept {
    const rhi::DescriptorBinding bindings[] = {
        {0, rhi::DescriptorKind::UniformBuffer, 1,
         rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, false},
        {1, rhi::DescriptorKind::UniformBuffer, 1, rhi::ShaderStage::Vertex, false},
        {2, rhi::DescriptorKind::UniformBuffer, 1,
         rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, false},
    };
    rhi::DescriptorSetLayoutDescription set;
    set.name = "editor scene material parameters";
    set.bindings = bindings;
    auto created_set = device_->create_descriptor_set_layout(set);
    if (!created_set) {
        return make_unexpected(created_set.error());
    }
    material_set_layout_ = *created_set;
    const rhi::DescriptorSetLayoutHandle sets[] = {pipelines_.set_layout(0),
                                                   pipelines_.set_layout(1),
                                                   pipelines_.set_layout(2), material_set_layout_};
    const rhi::PushConstantRange push{rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment, 0,
                                      sizeof(DrawPush)};
    rhi::PipelineLayoutDescription layout;
    layout.name = "editor scene material pipeline";
    layout.set_layouts = sets;
    layout.push_constants = {&push, 1};
    auto created_layout = device_->create_pipeline_layout(layout);
    if (!created_layout) {
        return make_unexpected(created_layout.error());
    }
    material_pipeline_layout_ = *created_layout;
    surface_programs_.set_layout(material_pipeline_layout_);
    return ok();
}

void AuthoredFrame::release_graph_variant(MaterialVariant& variant) noexcept {
    if (!variant.parameters.is_null()) {
        device_->destroy_buffer(variant.parameters);
    }
    if (!variant.previous_transform.is_null()) {
        device_->destroy_buffer(variant.previous_transform);
    }
    for (rhi::BufferHandle buffer : variant.field_parameters) {
        if (!buffer.is_null()) {
            device_->destroy_buffer(buffer);
        }
    }
    variant = {};
}

Status AuthoredFrame::preview(std::string_view reference,
                              std::string_view canonical_graph) noexcept {
    auto surface = read_graph_surface(canonical_graph, *allocator_);
    if (!surface) {
        return make_unexpected(surface.error());
    }
    if (!surface->flat) {
        const bool metal = device_->capabilities().native_shader_format() == rhi::ShaderFormat::Msl;
        if (Status drawable = check_scene_program(
                canonical_graph, *allocator_, metal ? shader::Target::Msl : shader::Target::SpirV);
            !drawable) {
            return drawable;
        }
    }
    preview_graph_ = std::make_pair(std::string(reference),
                                    GraphFile{std::string(canonical_graph), std::move(*surface)});
    return ok();
}

namespace {

namespace sky = cy::rendering::sky;

struct CloudActorSettings {
    u64 seed = 0;
    sky::CloudCoverPreset cover = sky::CloudCoverPreset::Broken;
    sky::CloudRenderTier quality = sky::CloudRenderTier::Balanced;
    f32 coverage = 0.57F;
    u32 self_shadow = 0;
};

sky::CloudCoverPreset cloud_cover_named(std::string_view name) {
    if (name == "clear") {
        return sky::CloudCoverPreset::Clear;
    }
    if (name == "few") {
        return sky::CloudCoverPreset::Few;
    }
    if (name == "overcast") {
        return sky::CloudCoverPreset::Overcast;
    }
    return sky::CloudCoverPreset::Broken;
}

sky::CloudRenderTier cloud_tier_named(std::string_view name) {
    if (name == "performance") {
        return sky::CloudRenderTier::Performance;
    }
    if (name == "cinematic") {
        return sky::CloudRenderTier::Cinematic;
    }
    return sky::CloudRenderTier::Balanced;
}

/// The marcher's self-shadow style code: 0 neutral, 1 soft, 2 defined.
u32 cloud_self_shadow_named(std::string_view name) {
    if (name == "soft") {
        return 1U;
    }
    return name == "defined" ? 2U : 0U;
}

/// The authored coverage when the volume overrides its preset's, else the preset's own.
f32 cloud_coverage_of(const ser::World& world, const ser::WorldNode& node, std::string_view type,
                      sky::CloudCoverPreset cover) {
    const f32 preset = sky::cloud_cover_recipe(cover).map_coverage;
    if (cover == sky::CloudCoverPreset::Clear) {
        return preset;
    }
    const auto* override = field_value(world, node, type, "override_coverage");
    const auto* coverage = field_value(world, node, type, "coverage");
    const bool overridden = override != nullptr && override->kind == ser::WorldValueKind::Bool &&
                            override->integer != 0;
    if (!overridden || coverage == nullptr || coverage->kind != ser::WorldValueKind::Float ||
        !std::isfinite(coverage->lanes[0])) {
        return preset;
    }
    return std::clamp(coverage->lanes[0], 0.0F, 1.0F);
}

std::optional<CloudActorSettings> read_cloud_actor(const ser::World& world) {
    constexpr std::string_view type = "CloudVolume";
    for (const ser::WorldNode& node : world.nodes().span()) {
        const auto* enabled = node.live ? field_value(world, node, type, "enabled") : nullptr;
        if (enabled == nullptr) {
            continue;
        }
        // One global sky. A disabled first volume does not allow a second to take over silently.
        if (enabled->kind != ser::WorldValueKind::Bool || enabled->integer == 0) {
            return std::nullopt;
        }
        CloudActorSettings settings;
        settings.seed = node.identity;
        settings.cover = cloud_cover_named(field_reference(world, node, type, "cover"));
        settings.coverage = cloud_coverage_of(world, node, type, settings.cover);
        settings.quality = cloud_tier_named(field_reference(world, node, type, "quality"));
        settings.self_shadow =
            cloud_self_shadow_named(field_reference(world, node, type, "self_shadow"));
        return settings;
    }
    return std::nullopt;
}

}  // namespace

struct AuthoredFrame::CloudPreview {
    struct Profile {
        sky::CloudDensityPass density;
        rhi::DescriptorSetHandle draw_set;
    };

    struct Push {
        f32 forward[4]{};
        f32 right[4]{};
        f32 up[4]{};
        f32 sun[4]{};
        f32 viewport[4]{};
    };
    static_assert(sizeof(Push) == 80);

    CloudPreview(Allocator& allocator, rhi::Device& owner) noexcept
        : device(&owner), map(allocator) {}

    ~CloudPreview() {
        for (auto& profile : profiles) {
            profile.density.destroy();
        }
        if (!pipeline.is_null()) {
            device->destroy_graphics_pipeline(pipeline);
        }
        if (!layout.is_null()) {
            device->destroy_pipeline_layout(layout);
        }
        if (!set_layout.is_null()) {
            device->destroy_descriptor_set_layout(set_layout);
        }
        if (!vertex.is_null()) {
            device->destroy_shader_module(vertex);
        }
        if (!fragment.is_null()) {
            device->destroy_shader_module(fragment);
        }
    }

    Status create(rhi::Format format) noexcept {
        if (!pipeline.is_null()) {
            return ok();
        }
        const bool metal = device->capabilities().native_shader_format() == rhi::ShaderFormat::Msl;
        const auto shader = [&](rhi::ShaderStage stage, const char* entry, auto& msl, auto& spirv) {
            rhi::ShaderModuleDescription description;
            description.name = entry;
            description.stage = stage;
            description.entry_point = metal ? entry : "main";
            if (metal) {
                description.native_format = rhi::ShaderFormat::Msl;
                description.native =
                    Span<const u8>(reinterpret_cast<const u8*>(msl), sizeof(msl) - 1U);
            } else {
                description.spirv = Span<const u32>(spirv);
            }
            return device->create_shader_module(description);
        };
        auto vs = shader(rhi::ShaderStage::Vertex, "cloudViewportVertex", kCloudViewportVertexMsl,
                         kCloudViewportVertexSpirv);
        if (!vs) {
            return make_unexpected(vs.error());
        }
        vertex = *vs;
        auto fs = shader(rhi::ShaderStage::Fragment, "cloudViewportFragment",
                         kCloudViewportFragmentMsl, kCloudViewportFragmentSpirv);
        if (!fs) {
            return make_unexpected(fs.error());
        }
        fragment = *fs;
        rhi::DescriptorBinding volume_binding;
        volume_binding.binding = 0;
        volume_binding.kind = rhi::DescriptorKind::StorageBuffer;
        volume_binding.count = 1;
        volume_binding.stages = rhi::ShaderStage::Fragment;
        rhi::DescriptorSetLayoutDescription set_up;
        set_up.name = "authored cloud volume";
        set_up.bindings = Span<const rhi::DescriptorBinding>(&volume_binding, 1);
        auto set = device->create_descriptor_set_layout(set_up);
        if (!set) {
            return make_unexpected(set.error());
        }
        set_layout = *set;
        const rhi::PushConstantRange range{rhi::ShaderStage::Fragment, 0, sizeof(Push)};
        rhi::PipelineLayoutDescription layout_desc;
        layout_desc.name = "authored sky layout";
        layout_desc.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(&set_layout, 1);
        layout_desc.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
        auto result = device->create_pipeline_layout(layout_desc);
        if (!result) {
            return make_unexpected(result.error());
        }
        layout = *result;

        rhi::ColorAttachmentState color;
        color.format = format;
        rhi::GraphicsPipelineDescription draw;
        draw.name = "authored volumetric clouds";
        draw.layout = layout;
        draw.vertex_shader = vertex;
        draw.fragment_shader = fragment;
        draw.color_attachments = Span<const rhi::ColorAttachmentState>(&color, 1);
        draw.rasterisation.cull_mode = rhi::CullMode::None;
        draw.depth_stencil.format = rhi::Format::D32Sfloat;
        draw.depth_stencil.depth_test_enable = true;
        draw.depth_stencil.depth_write_enable = false;
        draw.depth_stencil.depth_compare = rhi::CompareOp::Equal;
        auto made = device->create_graphics_pipeline(draw);
        if (!made) {
            return make_unexpected(made.error());
        }
        pipeline = *made;
        return ok();
    }

    /// Regenerate the weather map only when the volume's seed, preset or coverage changed.
    Status refresh_map(const CloudActorSettings& settings,
                       const sky::CloudCoverRecipe& recipe) noexcept {
        if (last_seed == settings.seed && last_cover == settings.cover &&
            last_coverage == settings.coverage) {
            return ok();
        }
        if (!map.configured()) {
            if (Status status = map.configure(40, 1000.0F); !status) {
                return status;
            }
        }
        if (Status status = map.generate(settings.seed, settings.coverage, recipe.storminess);
            !status) {
            return status;
        }
        last_seed = settings.seed;
        last_cover = settings.cover;
        last_coverage = settings.coverage;
        return ok();
    }

    /// The density pass and draw set of one quality tier, created on first use.
    Status ensure_profile(Profile& profile, const sky::CloudRenderProfile& preset) const noexcept {
        if (!profile.density.volume().is_null()) {
            return ok();
        }
        if (Status status = profile.density.create(*device, preset.volume); !status) {
            return status;
        }
        auto set = device->allocate_descriptor_set(set_layout, false);
        if (!set) {
            return make_unexpected(set.error());
        }
        profile.draw_set = *set;
        rhi::DescriptorWrite volume;
        volume.binding = 0;
        volume.kind = rhi::DescriptorKind::StorageBuffer;
        volume.buffer = profile.density.volume();
        return device->update_descriptor_set(*set, Span<const rhi::DescriptorWrite>(&volume, 1));
    }

    /// The mean radiance, over every direction, of the sky `cloud_viewport.slang` draws: its
    /// gradient above, with the clouds' ambient over as much of it as they cover, and the horizon's
    /// colour below. What stands in that sky's light — the fog, which ends in it at the horizon —
    /// takes it from here, since the picture's sky is brighter than the atmosphere the surfaces'
    /// ambient is integrated from.
    static Vec3 mean_radiance(const CloudActorSettings& settings, f32 sky_scale) noexcept {
        // The mean of `lerp(horizon, zenith, sqrt(altitude))` over a hemisphere is two thirds in.
        constexpr Vec3 kHorizon{0.58F, 0.69F, 0.80F};
        constexpr Vec3 kAbove{0.2533F, 0.4033F, 0.6733F};
        constexpr Vec3 kCloud{0.23F, 0.25F, 0.29F};
        const f32 diffuse = diffuse_blend(settings);
        const auto drawn = [diffuse](Vec3 clear) {
            const f32 grey = dot(clear, Vec3{0.2126F, 0.7152F, 0.0722F});
            return lerp(clear, Vec3{grey, grey, grey}, diffuse);
        };
        const Vec3 above = lerp(drawn(kAbove), kCloud, math::clamp(settings.coverage, 0.0F, 1.0F));
        return (above + drawn(kHorizon)) * (0.5F * kSkyRadiance * sky_scale);
    }

    /// The same sky overhead and at the horizon, for glass to reflect: the clouds as a veil that is
    /// thinner towards the horizon, where they are not drawn one behind the other.
    static void gradient(const CloudActorSettings& settings, f32 sky_scale, Vec3& zenith,
                         Vec3& horizon) noexcept {
        const f32 diffuse = diffuse_blend(settings);
        const f32 cover = math::clamp(settings.coverage, 0.0F, 1.0F);
        const auto seen = [&](Vec3 clear, f32 veil) {
            const f32 grey = dot(clear, Vec3{0.2126F, 0.7152F, 0.0722F});
            return lerp(lerp(clear, Vec3{grey, grey, grey}, diffuse), Vec3{0.23F, 0.25F, 0.29F},
                        veil) *
                   (kSkyRadiance * sky_scale);
        };
        zenith = seen(Vec3{0.09F, 0.26F, 0.61F}, cover);
        horizon = seen(Vec3{0.58F, 0.69F, 0.80F}, cover * 0.5F);
    }

    /// The radiance of the shader's one: a clear noon's sky, at the exposure it was painted for.
    static constexpr f32 kSkyRadiance = 65536.0F;

    /// How far the sky behind the clouds has gone from blue to grey.
    static f32 diffuse_blend(const CloudActorSettings& settings) noexcept {
        return sky::cloud_cover_recipe(settings.cover).diffuse_sky *
               std::clamp((settings.coverage - 0.55F) / 0.35F, 0.0F, 1.0F);
    }

    /// `AuthoredUpscale::noise_turn` of the frame.
    f32 noise_turn = 0.0F;

    /// The fragment's camera basis, sun, step budget, styles and projection.
    void write_push(const CloudActorSettings& settings, const sky::CloudRenderProfile& preset,
                    const rendering::assembly::FrameAssembly& assembly,
                    const first_light::Camera& camera, Vec3 eye, f32 fov, Vec3 to_sun,
                    f32 sky_scale) noexcept {
        const Vec3 forward = normalized_or(camera.forward, Vec3{0.0F, 0.0F, -1.0F});
        const Vec3 right = normalized_or(cross(forward, camera.up), Vec3{1.0F, 0.0F, 0.0F});
        const Vec3 up = normalized_or(cross(right, forward), Vec3{0.0F, 1.0F, 0.0F});
        to_sun = normalized_or(to_sun, Vec3{0.28F, 0.82F, 0.50F});
        const f32 diffuse = diffuse_blend(settings);
        const f32 tangent = std::tan(fov * 0.5F);
        const f32 aspect =
            static_cast<f32>(assembly.render_width()) / static_cast<f32>(assembly.render_height());
        const f32 steps = static_cast<f32>(preset.max_view_steps) + noise_turn;
        push = Push{{forward.x, forward.y, forward.z, steps},
                    {right.x, right.y, right.z, static_cast<f32>(settings.self_shadow)},
                    {up.x, up.y, up.z, diffuse},
                    {to_sun.x, to_sun.y, to_sun.z, kSkyRadiance * sky_scale},
                    {eye.x, eye.z, tangent * aspect, tangent}};
    }

    Status prepare(const CloudActorSettings& settings, rendering::RenderGraph& graph,
                   const rendering::assembly::FrameAssembly& assembly,
                   const first_light::Camera& camera, f32 time, const WorldWind& wind, f32 fov,
                   Vec3 to_sun, f32 sky_scale) noexcept {
        if (Status status = create(assembly.description().color_format); !status) {
            return status;
        }
        const auto recipe = sky::cloud_cover_recipe(settings.cover);
        const bool empty = settings.coverage <= 0.0F || recipe.layers.count == 0;
        if (!empty) {
            if (Status status = refresh_map(settings, recipe); !status) {
                return status;
            }
        }
        auto& profile = profiles[static_cast<usize>(settings.quality)];
        const auto preset = sky::cloud_render_profile(settings.quality);
        if (Status status = ensure_profile(profile, preset); !status) {
            return status;
        }
        sky::CloudField field;
        field.map = &map;
        field.layers = recipe.layers;
        for (sky::CloudLayer& layer : field.layers.layers) {
            layer.wind = wind.aloft(layer.wind);
        }
        field.seed = settings.seed;
        sky::CloudDensityFrame frame;
        frame.field = empty ? nullptr : &field;
        frame.eye = {static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                     static_cast<f32>(camera.position[2])};
        frame.time_seconds = static_cast<f64>(time);
        frame.quality.octaves = settings.quality == sky::CloudRenderTier::Cinematic ? 4U : 3U;
        if (Status status = profile.density.prepare(frame); !status) {
            return status;
        }
        volume_resource = profile.density.declare(graph);
        if (volume_resource == rendering::kInvalidResource) {
            return fail(ErrorCode::InvalidArgument,
                        "authored cloud density graph refused its input");
        }
        framebuffer = &assembly;
        binding = profile.draw_set;
        read = {volume_resource, rhi::Access::FragmentStorageRead};
        write_push(settings, preset, assembly, camera, frame.eye, fov, to_sun, sky_scale);
        return ok();
    }

    static void record(const rendering::PassContext& context, void* user) noexcept {
        const auto& preview = *static_cast<const CloudPreview*>(user);
        const auto& resources = preview.framebuffer->resources();
        const u32 width = preview.framebuffer->render_width();
        const u32 height = preview.framebuffer->render_height();
        rhi::RenderAttachment color;
        color.view = context.executor->view(resources.color);
        color.load = rhi::LoadOp::Load;
        color.store = rhi::StoreOp::Store;
        rhi::RenderingInfo render;
        render.render_area = {0, 0, width, height};
        render.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);
        render.depth_attachment.view = context.executor->view(resources.depth);
        render.depth_attachment.load = rhi::LoadOp::Load;
        render.depth_attachment.store = rhi::StoreOp::Store;
        context.commands->begin_rendering(render);
        context.commands->set_viewport(
            {0.0F, 0.0F, static_cast<f32>(width), static_cast<f32>(height), 0.0F, 1.0F});
        context.commands->set_scissor(render.render_area);
        context.commands->bind_graphics_pipeline(preview.pipeline);
        context.commands->bind_descriptor_sets(
            preview.layout, 0, Span<const rhi::DescriptorSetHandle>(&preview.binding, 1));
        context.commands->push_constants(
            preview.layout, rhi::ShaderStage::Fragment, 0,
            Span<const u8>(reinterpret_cast<const u8*>(&preview.push), sizeof(Push)));
        context.commands->draw(3, 1, 0, 0);
        context.commands->end_rendering();
    }

    rhi::Device* device;
    sky::CloudWeatherMap map;
    Profile profiles[3];
    u64 last_seed = 0;
    sky::CloudCoverPreset last_cover = sky::CloudCoverPreset::Clear;
    f32 last_coverage = -1.0F;
    rhi::ShaderModuleHandle vertex;
    rhi::ShaderModuleHandle fragment;
    rhi::DescriptorSetLayoutHandle set_layout;
    rhi::PipelineLayoutHandle layout;
    rhi::GraphicsPipelineHandle pipeline;
    rhi::DescriptorSetHandle binding;
    rendering::ResourceId volume_resource = rendering::kInvalidResource;
    rendering::FrameResourceRead read;
    const rendering::assembly::FrameAssembly* framebuffer = nullptr;
    Push push;
};

AuthoredFrame::~AuthoredFrame() {
    (void)device_->wait_idle();
    // Detached here, while the system it mirrors into is the caller's to keep alive: a caller
    // whose system goes first detaches with `set_global_illumination(nullptr)` before.
    gi_frame_.reset();
    cloud_preview_.reset();
    if (skinned_ != nullptr) {
        skinned_->scene.destroy();
    }
    characters_.reset();
    for (MaterialVariant& variant : material_variants_) {
        release_graph_variant(variant);
    }
    if (!wind_buffer_.is_null()) {
        device_->destroy_buffer(wind_buffer_);
    }
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    vfx_renderer_.shutdown();
#endif
    if (gi_overlay_ != nullptr) {
        gi_overlay_->shutdown();
    }
    sun_atlas_.destroy();
    spot_atlas_.destroy();
    sun_blocks_.destroy();
    lamp_shadows_.destroy();
    terrain_ground_.reset();
    plants_.reset();
    model_surface_.destroy();
    opaque_timer_.destroy();
    frame_timer_.destroy();
    glass_timer_.destroy();
    texture_table_.shutdown();
    texture_server_.shutdown();
    release_geometry();
    if (!readback_.is_null()) {
        device_->destroy_buffer(readback_);
    }
    if (!motion_readback_.is_null()) {
        device_->destroy_buffer(motion_readback_);
    }
    if (!output_.is_null()) {
        device_->destroy_texture(output_);
    }
    bindings_.shutdown();
    if (!material_pipeline_layout_.is_null()) {
        device_->destroy_pipeline_layout(material_pipeline_layout_);
    }
    if (!material_set_layout_.is_null()) {
        device_->destroy_descriptor_set_layout(material_set_layout_);
    }
    pipelines_.shutdown();
}

void AuthoredFrame::use_engine_content(const std::string& root, std::string plants) {
    ground_materials_ = GroundMaterials::above(root);
    plants_file_ = std::move(plants);
}

Status AuthoredFrame::add_overlay(FrameOverlay& overlay) noexcept {
    if (!initialized_) {
        return fail(ErrorCode::Unavailable, "authored frame: not initialized");
    }
    if (Status made = overlay.create({device_, &pipelines_, kOutputFormat, width_, height_});
        !made) {
        return made;
    }
    overlays_.push_back(&overlay);
    return ok();
}

Status AuthoredFrame::initialize(u32 width, u32 height, const char* project, bool temporal,
                                 bool capture_motion) noexcept {
    if (initialized_ || width == 0 || height == 0 || project == nullptr) {
        return fail(ErrorCode::InvalidArgument, "authored frame: invalid initialization");
    }
    width_ = width;
    height_ = height;
    project_ = project;
    surface_programs_.set_project(project_);
    time_origin_ = std::chrono::steady_clock::now();

    AssemblyDescription description;
    description.width = width;
    description.height = height;
    description.near_plane = 0.1F;
    description.far_plane = 10000.0F;
    description.clusters = ClusterGridConfig{16, 12, 16};
    description.material_capacity = kMaterialCapacity;
    description.max_draws = kDraws;
    description.max_instances = kRows;
    description.gpu_culling = false;
    description.post.temporal_antialiasing = temporal;
    // Read only by an upscaled frame.
    description.reactive_mask = temporal;
    // THE PREPASS NORMALS IN EVERY FRAME, so the device GI can be switched on and off from one
    // frame to the next over one set of depth pipelines; they change no colour.
    description.normal_prepass = true;
    if (Status status = assembly_.initialize(description); !status) {
        return status;
    }
    if (Status status = assembly_.attach_device(*device_); !status) {
        return status;
    }

    PipelineSetup setup;
    // The terrain's tier may change while the pipelines stand, so they are made for the dearest.
    setup.material_anisotropy =
        rendering::layered::ground_anisotropy(rendering::layered::GroundTier::High);
    setup.color_format = description.color_format;
    setup.depth_format = description.depth_format;
    setup.output_format = kOutputFormat;
    setup.prepass_normal = true;
    setup.prepass_velocity = temporal;
    setup.shadow_depth_only = true;
    // THE SKINNED VARIANTS, where they have run: issue #76 drew skinned meshes through the frame on
    // Vulkan only, and the Metal and D3D12 pipelines are compiled but have not run on a device. A
    // frame without them is byte-identical to one with them and no skinned draw.
    skinned_supported_ = device_->capabilities().backend() == rhi::BackendKind::Vulkan &&
                         skinning::SkinnedScene::supported(*device_);
    setup.skinned = skinned_supported_;
    characters_ = std::make_unique<SkinnedCharacters>(*allocator_, *device_);
    if (Status status = pipelines_.initialize(*device_, setup); !status) {
        return status;
    }
    if (Status status = create_material_variant_layout(); !status) {
        return status;
    }
    Expected<ClusterGrid, Error> grid = make_cluster_grid(
        description.clusters, width, height, description.near_plane, description.far_plane);
    if (!grid) {
        return make_unexpected(grid.error());
    }
    const BindingCapacity capacity =
        BindingCapacity::for_grid(*grid, kDraws, kRows, kMaterialCapacity, kLights);
    if (Status status = bindings_.initialize(*device_, pipelines_, capacity); !status) {
        return status;
    }
    if (Status status = recorder_.initialize(pipelines_, bindings_); !status) {
        return status;
    }
    recorder_.set_draw_pipeline(&AuthoredFrame::select_material_pipeline, this);
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    if (Status status = vfx_renderer_.initialize(*device_, pipelines_, kVfxCapacity); !status) {
        return status;
    }
#endif
    if (Status status = create_materials(); !status) {
        return status;
    }
    render::RenderServerConfig texture_config;
    texture_config.debug_primitive_capacity = 16;
    texture_config.debug_label_capacity = 4;
    if (Status status = texture_server_.configure(texture_config); !status) {
        return status;
    }
    if (Status status = texture_server_.initialize(); !status) {
        return status;
    }
    rhi::SamplerDescription texture_sampler;
    texture_sampler.name = "editor authored material textures";
    if (Status status = texture_table_.initialize(*device_, *allocator_, texture_sampler);
        !status) {
        return status;
    }
    if (Status status = upload_geometry(); !status) {
        return status;
    }

    rhi::BufferDescription readback;
    readback.name = "editor authored frame readback";
    readback.size = u64{width} * height * sizeof(u32);
    readback.usage = rhi::BufferUsage::TransferDestination;
    readback.memory = rhi::MemoryUse::Readback;
    Expected<rhi::BufferHandle, Error> buffer = device_->create_buffer(readback);
    if (!buffer) {
        return make_unexpected(buffer.error());
    }
    readback_ = *buffer;
    if (temporal && capture_motion) {
        const u64 row_length = ((u64{width} + 63U) / 64U) * 64U;
        if (row_length > std::numeric_limits<u32>::max()) {
            return fail(ErrorCode::OutOfRange, "authored frame: motion row is too wide");
        }
        motion_row_length_ = static_cast<u32>(row_length);
        readback.name = "editor authored motion readback";
        readback.size = u64{motion_row_length_} * height * sizeof(u32);
        auto motion_buffer = device_->create_buffer(readback);
        if (!motion_buffer) {
            return make_unexpected(motion_buffer.error());
        }
        motion_readback_ = *motion_buffer;
    }

    rhi::TextureDescription output;
    output.name = "editor authored frame output";
    output.format = kOutputFormat;
    output.extent = rhi::Extent3D{width, height, 1};
    output.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::TransferSource |
                   rhi::TextureUsage::Sampled;
    Expected<rhi::TextureHandle, Error> texture = device_->create_texture(output);
    if (!texture) {
        return make_unexpected(texture.error());
    }
    output_ = *texture;

    if (Status made = sun_atlas_.create(*device_); !made) {
        return made;
    }
    shadow_slot_ = kMaterialTextureSlots - 1U;
    gi_overlay_slot_ = kMaterialTextureSlots - 2U;
    gi_diffuse_slot_ = kMaterialTextureSlots - 3U;
    gi_specular_slot_ = kMaterialTextureSlots - 4U;
    fog_slot_ = kMaterialTextureSlots - 5U;
    spot_shadow_slot_ = kMaterialTextureSlots - 6U;
    terrain_ground_ = std::make_unique<TerrainGround>(
        *allocator_, *device_, texture_server_, texture_table_, pipelines_, spot_shadow_slot_);
    PlantTables tables;
    tables.server = &texture_server_;
    tables.textures = &texture_table_;
    tables.materials = &assembly_.materials();
    tables.program = &material_program_;
    tables.pipelines = &pipelines_;
    tables.first_material = kFirstPlantMaterial;
    tables.material_count = kPlantMaterials;
    tables.texture_limit = spot_shadow_slot_;
    plants_ = std::make_unique<PaintedPlants>(*allocator_, *device_, tables);
    if (ground_materials_) {
        terrain_ground_->set_content_root(ground_materials_->root());
        plants_->set_file(plants_file_);
    }
    opaque_timer_.create(*device_, "editor opaque timestamps", 2, 0);

    initialized_ = true;
    return ok();
}

usize AuthoredFrame::bind_shadow_blocks(Span<MaterialTextureSlot> resident, usize bound) noexcept {
    const auto bind = [&](rhi::TextureViewHandle view) {
        for (u32 slot = kMaterialTextureSlots; slot-- > 0U;) {
            if (std::ranges::none_of(
                    resident.subspan(0, bound),
                    [slot](const MaterialTextureSlot& taken) { return taken.slot == slot; })) {
                resident[bound++] = MaterialTextureSlot{slot, view};
                return rhi::BindlessIndex{slot};
            }
        }
        return rhi::BindlessIndex{kNoMaterialTexture};
    };
    lamp_blocks_slot_ =
        lamp_shadows_.active() ? bind(lamp_shadows_.blocks_view()) : kNoMaterialTexture;
    // The sun has its shadow without it, only not a soft one.
    sun_blocks_slot_ = sun_softness_ > 0.0F ? bind(sun_blocks_.view()) : kNoMaterialTexture;
    const bool without = (lamp_shadows_.active() && lamp_blocks_slot_ == kNoMaterialTexture) ||
                         (sun_softness_ > 0.0F && sun_blocks_slot_ == kNoMaterialTexture);
    if (without && !blocks_left_out_) {
        std::fprintf(stderr,
                     "authored frame: the materials' textures leave no room for soft shadows\n");
    }
    blocks_left_out_ = without;
    return bound;
}

Status AuthoredFrame::bind_scene_textures() noexcept {
    MaterialTextureSlot resident[kMaterialTextureSlots];
    const usize count =
        texture_table_.slots(Span<MaterialTextureSlot>(resident, kMaterialTextureSlots));
    if (count > kMaterialTextureSlots) {
        return fail(ErrorCode::OutOfRange, "authored frame: too many resident material textures");
    }
    // THE DEVICE GI, this frame: attached when the system's mode composites it or a device view
    // reads it, and with it two slots for its targets. The state is part of what the frame shades
    // with, so turning it on or off cuts the temporal history as a change of lighting does.
    const bool device_view = gi_device_mode_ != render::DebugViewMode::Off && gi_frame_ != nullptr;
    const bool gi_composites = gi_lights_surfaces();
    const bool gi_attached =
        gi_frame_ != nullptr && gi_system_ != nullptr && (gi_composites || device_view);
    sign_shading(gi_composites);
    const bool gi_overlay = gi_mode_ != render::DebugViewMode::Off && !device_view;
    sign_shading(gi_attached);
    const bool spot_maps = reads_spot_atlas();
    const usize extra = 1U + (gi_overlay || device_view ? 1U : 0U) + (gi_attached ? 2U : 0U) +
                        (fog_.active() ? 1U : 0U) + (spot_maps ? 1U : 0U);
    if (count + extra > kMaterialTextureSlots) {
        return fail(ErrorCode::OutOfRange,
                    "authored frame: no room for the shadow, GI, fog and spot shadow textures");
    }
    for (usize index = 0; index < count; ++index) {
        const rhi::BindlessIndex slot = resident[index].slot;
        if (slot == shadow_slot_ || ((gi_overlay || device_view) && slot == gi_overlay_slot_) ||
            (gi_attached && (slot == gi_diffuse_slot_ || slot == gi_specular_slot_)) ||
            (fog_.active() && slot == fog_slot_) || (spot_maps && slot == spot_shadow_slot_)) {
            return fail(
                ErrorCode::OutOfRange,
                "authored frame: shadow, GI, fog or spot shadow slot conflicts with a material");
        }
    }
    usize bound = count;
    resident[bound].slot = shadow_slot_;
    resident[bound++].view = sun_atlas_.view();
    if (gi_overlay) {
        resident[bound++] = gi_overlay_->slot(gi_overlay_slot_);
        // The view is drawn afresh each frame: no history of the lit frame bleeds into it.
        history_.cut();
    }
    if (gi_attached) {
        resident[bound++] = MaterialTextureSlot{gi_diffuse_slot_, gi_frame_->diffuse_view()};
        resident[bound++] = MaterialTextureSlot{gi_specular_slot_, gi_frame_->specular_view()};
    }
    if (device_view) {
        resident[bound++] = MaterialTextureSlot{gi_overlay_slot_, gi_frame_->debug_view()};
        history_.cut();
    }
    if (fog_.active()) {
        resident[bound++] = MaterialTextureSlot{fog_slot_, fog_.view()};
    }
    if (spot_maps) {
        resident[bound++] = MaterialTextureSlot{
            spot_shadow_slot_, lamp_shadows_.active() ? lamp_shadows_.view() : spot_atlas_.view()};
    }
    bound = effects_.bind(Span<MaterialTextureSlot>(resident, kMaterialTextureSlots), bound);
    bound = bind_shadow_blocks({resident, kMaterialTextureSlots}, bound);
    assembly_.set_volumetric_fog(fog_.active());
    assembly_.set_global_illumination(gi_attached);
    return bindings_.set_material_textures(Span<const MaterialTextureSlot>(resident, bound));
}

u32 AuthoredFrame::material_capacity() noexcept {
    return kMaterialCapacity;
}

Status AuthoredFrame::create_materials() noexcept {
    if (Status status =
            describe_standard_material(material_program_, Name::intern("standard"),
                                       render::ShadingModel::Lit, render::BlendMode::Opaque);
        !status) {
        return status;
    }
    const StandardParameters ids;
    const ParameterId wanted[4] = {ids.base_color_factor, ids.roughness_factor, ids.metallic_factor,
                                   ids.emission_color};
    for (u32 index = 0; index < 4; ++index) {
        const MaterialParameter* parameter = material_program_.find(wanted[index]);
        if (parameter == nullptr) {
            return fail(ErrorCode::NotFound, "authored frame: material parameter missing");
        }
        material_offsets_[index] = parameter->offset / 4U;
    }
    if (Status found = find_map_offsets(); !found) {
        return found;
    }
    MaterialTable& table = assembly_.materials();
    for (u32 slot = 0; slot < kMaterialCapacity; ++slot) {
        Expected<u32, Error> allocated = table.allocate();
        if (!allocated) {
            return make_unexpected(allocated.error());
        }
        if (Status status = apply_standard_defaults(material_program_, table, *allocated, ids);
            !status) {
            return status;
        }
    }
    // Magenta, and glowing so that no light or shadow hides it.
    const Vec4 magenta{1.0F, 0.0F, 1.0F, 1.0F};
    if (Status status =
            table.set_color(material_program_, kErrorMaterialSlot, ids.base_color_factor, magenta);
        !status) {
        return status;
    }
    if (Status status = table.set_color(material_program_, kErrorMaterialSlot, ids.emission_color,
                                        magenta * kErrorGlow);
        !status) {
        return status;
    }
    // The preview character's warm clay, so it reads against the grey studio and the authored
    // world alike.
    if (Status status = table.set_color(material_program_, kSkinnedMaterialSlot,
                                        ids.base_color_factor, Vec4{0.78F, 0.56F, 0.38F, 1.0F});
        !status) {
        return status;
    }
    return table.set_float(material_program_, kSkinnedMaterialSlot, ids.roughness_factor, 0.6F);
}

Expected<u32, Error> AuthoredFrame::material_slot(const ser::World& world,
                                                  const ser::WorldNode& node,
                                                  const std::string& reference) noexcept {
    if (reference.empty()) {
        return 0U;
    }
    const bool graph_reference = reference.ends_with(".cygraph");
    const std::string key =
        graph_reference ? reference + "#" + std::to_string(node.identity) : reference;
    const auto found = std::ranges::find_if(material_slots_,
                                            [&](const auto& entry) { return entry.first == key; });
    if (found != material_slots_.end() && !graph_reference) {
        const auto unusable =
            std::ranges::find(unusable_materials_, found->second, &std::pair<u32, Error>::first);
        if (unusable != unusable_materials_.end()) {
            return make_unexpected(unusable->second);
        }
        return found->second;
    }
    if (found == material_slots_.end() && material_slots_.size() + 1 >= kErrorMaterialSlot) {
        return fail(ErrorCode::OutOfRange, "authored frame: material capacity exceeded");
    }
    if (graph_reference) {
        const u32 slot = found == material_slots_.end()
                             ? static_cast<u32>(material_slots_.size() + 1)
                             : found->second;
        return graph_material_slot(world, node, reference, key, slot,
                                   found == material_slots_.end());
    }
    return cooked_material_slot(reference);
}

Expected<u32, Error> AuthoredFrame::cooked_material_slot(const std::string& reference) noexcept {
    import::StandardMaterial material;
    if (Status status = read_cooked_standard(project_, reference, *allocator_, material); !status) {
        return make_unexpected(status.error());
    }
    const u32 slot = static_cast<u32>(material_slots_.size() + 1);
    if (Status written = write_cooked_material(slot, material); !written) {
        return make_unexpected(written.error());
    }
    cooked_files_.note(project_, reference);
    material_slots_.emplace_back(reference, slot);
    return slot;
}

Expected<const AuthoredFrame::GraphFile*, Error> AuthoredFrame::graph_file(
    const std::string& reference) noexcept {
    // Read once a build however many objects use it, and parsed again only when it has changed.
    if (std::ranges::find(graphs_read_, reference) == graphs_read_.end()) {
        Array<u8> bytes(*allocator_);
        if (Status status = assets::fs::read_whole((project_ + "/" + reference).c_str(), bytes);
            !status) {
            return make_unexpected(status.error());
        }
        const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        const auto known = graph_files_.find(reference);
        if (known == graph_files_.end() || known->second.text != text) {
            auto surface = read_graph_surface(text, *allocator_);
            if (!surface) {
                return make_unexpected(surface.error());
            }
            graph_files_.insert_or_assign(reference,
                                          GraphFile{std::string(text), std::move(*surface)});
        }
        graphs_read_.push_back(reference);
    }
    return &graph_files_.find(reference)->second;
}

Expected<u32, Error> AuthoredFrame::graph_material_slot(const ser::World& world,
                                                        const ser::WorldNode& node,
                                                        const std::string& reference,
                                                        const std::string& key, u32 slot,
                                                        bool new_slot) noexcept {
    auto file = graph_file(reference);
    if (!file) {
        return make_unexpected(file.error());
    }
    const GraphFile& saved = **file;
    if (preview_graph_ && preview_graph_->first == reference &&
        preview_graph_->second.text == saved.text) {
        preview_graph_.reset();
    }
    const bool previewing = preview_graph_ && preview_graph_->first == reference;
    const GraphFile& active = previewing ? preview_graph_->second : saved;
    // An object's fields start as copies of the saved graph's defaults, so while a graph is being
    // edited a field still equal to one is not an override of the new default.
    const ObjectParameters object{world, node,
                                  "Material: " + std::filesystem::path(reference).stem().string(),
                                  previewing ? &saved.surface : nullptr};
    Vec3 colour = active.surface.colour;
    if (active.surface.flat && !active.surface.flat->parameter.empty()) {
        const ser::WorldValue* value =
            object.override_of(active.surface.flat->parameter, ParameterKind::Vec3);
        if (value != nullptr) {
            colour = Vec3{value->lanes[0], value->lanes[1], value->lanes[2]};
        }
    }
    sign_object(key.data(), key.size());
    sign_object(active.text.data(), active.text.size());
    sign_object(colour);
    const StandardParameters ids;
    if (Status status =
            assembly_.materials().set_color(material_program_, slot, ids.base_color_factor,
                                            Vec4{colour.x, colour.y, colour.z, 1.0F});
        !status) {
        return make_unexpected(status.error());
    }
    if (!active.surface.flat) {
        if (Status status = prepare_graph_variant(slot, active.text, object); !status) {
            return make_unexpected(status.error());
        }
    } else if (MaterialVariant* previous = variant_of(slot); previous != nullptr) {
        release_graph_variant(*previous);
        material_variants_.erase(material_variants_.begin() +
                                 (previous - material_variants_.data()));
        history_.cut();
    }
    if (new_slot) {
        material_slots_.emplace_back(key, slot);
    }
    return slot;
}

bool AuthoredFrame::wind_field_fits() const noexcept {
    if (!wind_->covers(field_camera_)) {
        return false;
    }
    const Vec3 wanted = world_wind_.for_materials();
    const f32 off = length(Vec2{wanted.x, wanted.z} - wind_->prevailing());
    // A new wind on its way is taken up in steps: making the field stops the frame.
    return off == 0.0F || (off < kWindFieldStep && world_wind_.easing());
}

Status AuthoredFrame::ensure_wind_field() noexcept {
    if (wind_ != nullptr && wind_field_fits()) {
        return ok();
    }
    if (device_->descriptor_model() != rhi::DescriptorModel::Bindless) {
        return fail(ErrorCode::Unsupported,
                    "authored scene wind graphs require bindless environment fields");
    }
    auto preview = std::make_unique<WindFieldPreview>(*allocator_);
    static_assert(Vec2{kMaterialWind.x, kMaterialWind.z} == WindFieldPreview::kPreviewWind);
    const Vec3 wanted = world_wind_.for_materials();
    if (Status prepared = preview->initialize(field_camera_, Vec2{wanted.x, wanted.z}); !prepared) {
        return prepared;
    }
    const auto words = preview->image().words.span();
    rhi::BufferDescription buffer;
    buffer.name = "editor weather wind field image";
    buffer.size = words.size() * sizeof(u32);
    buffer.usage = rhi::BufferUsage::Storage;
    buffer.memory = rhi::MemoryUse::Upload;
    auto created = device_->create_buffer(buffer);
    if (!created) {
        return make_unexpected(created.error());
    }
    void* mapped = device_->buffer_mapped_pointer(*created);
    if (mapped == nullptr) {
        device_->destroy_buffer(*created);
        return fail(ErrorCode::Internal, "authored scene wind image is not mapped");
    }
    std::memcpy(mapped, words.data(), buffer.size);
    if (!wind_buffer_.is_null()) {
        if (Status idle = device_->wait_idle(); !idle) {
            device_->destroy_buffer(*created);
            return idle;
        }
        device_->destroy_buffer(wind_buffer_);
    }
    wind_buffer_ = *created;
    wind_ = std::move(preview);
    return ok();
}

AuthoredFrame::MaterialVariant* AuthoredFrame::variant_of(u32 slot) noexcept {
    const auto found = std::ranges::find_if(
        material_variants_, [slot](const MaterialVariant& entry) { return entry.slot == slot; });
    return found == material_variants_.end() ? nullptr : &*found;
}

const AuthoredFrame::MaterialVariant* AuthoredFrame::variant_of(u32 slot) const noexcept {
    const auto found = std::ranges::find_if(
        material_variants_, [slot](const MaterialVariant& entry) { return entry.slot == slot; });
    return found == material_variants_.end() ? nullptr : &*found;
}

Status AuthoredFrame::create_variant_buffers(MaterialVariant& variant) noexcept {
    const auto create = [this](const char* name, u64 size, rhi::BufferHandle& out) -> Status {
        rhi::BufferDescription buffer;
        buffer.name = name;
        buffer.size = size;
        buffer.usage = rhi::BufferUsage::Uniform;
        buffer.memory = rhi::MemoryUse::Upload;
        auto created = device_->create_buffer(buffer);
        if (!created) {
            return make_unexpected(created.error());
        }
        out = *created;
        return device_->buffer_mapped_pointer(out) != nullptr
                   ? ok()
                   : fail(ErrorCode::Internal, "authored scene material buffer is not mapped");
    };
    if (Status status = create("editor scene material parameters", rendering::kMaterialBlockBytes,
                               variant.parameters);
        !status) {
        return status;
    }
    if (Status status = create("editor scene previous object transform", 3U * sizeof(Vec4),
                               variant.previous_transform);
        !status) {
        return status;
    }
    const InstanceTransform identity;
    std::memcpy(device_->buffer_mapped_pointer(variant.previous_transform), &identity,
                3U * sizeof(Vec4));
    for (u32 index = 0; index < device_->frames_in_flight(); ++index) {
        if (Status status = create("editor scene field parameters", sizeof(SceneFieldBinding),
                                   variant.field_parameters[index]);
            !status) {
            return status;
        }
    }
    return ok();
}

Status AuthoredFrame::write_material_block(const MaterialVariant& variant,
                                           const ObjectParameters& object) noexcept {
    alignas(16) u8 block[rendering::kMaterialBlockBytes] = {};
    for (const SceneProgramParameter& parameter : variant.program->compiled.parameters) {
        const bool integral =
            parameter.kind == ParameterKind::Int || parameter.kind == ParameterKind::Bool;
        const ser::WorldValue* value = object.override_of(parameter.name, parameter.kind);
        const i32 whole = value != nullptr ? static_cast<i32>(value->integer)
                                           : static_cast<i32>(parameter.value.mask);
        const void* source = &parameter.value;
        if (integral) {
            source = &whole;
        } else if (value != nullptr) {
            source = value->lanes;
        }
        std::memcpy(block + parameter.offset, source,
                    rendering::parameter_byte_size(parameter.kind));
    }
    for (const SceneProgramTexture& texture : variant.program->compiled.textures) {
        if (texture.asset.empty()) {
            return fail(ErrorCode::NotFound, "a texture node names no image");
        }
        auto identity = AssetId::parse(texture.asset);
        if (!identity) {
            return fail(ErrorCode::InvalidArgument,
                        "a texture node names something that is not an imported image");
        }
        auto index = texture_slot(*identity);
        if (!index) {
            return make_unexpected(index.error());
        }
        const u32 held = *index;
        std::memcpy(block + texture.offset, &held, sizeof(held));
    }
    std::memcpy(device_->buffer_mapped_pointer(variant.parameters), block, sizeof(block));
    sign_object(block, sizeof(block));
    return ok();
}

Status AuthoredFrame::prepare_graph_variant(u32 slot, std::string_view source,
                                            const ObjectParameters& object) noexcept {
    const auto program = surface_programs_.find(source);
    if (program->state == SurfacePrograms::State::Failed) {
        return make_unexpected(program->error);
    }
    if (program->state == SurfacePrograms::State::Compiling) {
        // Drawn as it was: with its last program, or with the graph's plain colour.
        return ok();
    }
    if (program->compiled.has_wind) {
        if (Status prepared = ensure_wind_field(); !prepared) {
            return prepared;
        }
    }
    MaterialVariant* variant = variant_of(slot);
    if (variant == nullptr) {
        MaterialVariant created;
        created.slot = slot;
        if (Status status = create_variant_buffers(created); !status) {
            release_graph_variant(created);
            return status;
        }
        material_variants_.push_back(std::move(created));
        variant = &material_variants_.back();
    }
    if (variant->program != program) {
        variant->program = program;
        history_.cut();
    }
    return write_material_block(*variant, object);
}

Status AuthoredFrame::bind_graph_variants(u32 frame_slot) noexcept {
    for (MaterialVariant& variant : material_variants_) {
        rhi::BufferHandle field_buffer = variant.field_parameters[frame_slot];
        auto* field_bytes = static_cast<u8*>(device_->buffer_mapped_pointer(field_buffer));
        if (field_bytes == nullptr) {
            return fail(ErrorCode::Internal, "authored scene field parameters are not mapped");
        }
        SceneFieldBinding field_binding;
        if (variant.program->compiled.has_wind) {
            if (wind_ == nullptr) {
                return fail(ErrorCode::Unavailable, "authored scene has no wind field image");
            }
            field_binding.slot = 0;
            const f32 camera_to_image[3] = {
                static_cast<f32>(field_camera_.x - wind_->image().origin_x),
                static_cast<f32>(field_camera_.y),
                static_cast<f32>(field_camera_.z - wind_->image().origin_z)};
            std::memcpy(field_binding.camera_to_image, camera_to_image, sizeof(camera_to_image));
        }
        std::memcpy(field_bytes, &field_binding, sizeof(field_binding));
        auto set = device_->allocate_descriptor_set(material_set_layout_, true);
        if (!set) {
            return make_unexpected(set.error());
        }
        variant.descriptor_set = *set;
        rhi::DescriptorWrite writes[3];
        writes[0].binding = 0;
        writes[0].kind = rhi::DescriptorKind::UniformBuffer;
        writes[0].buffer = variant.parameters;
        writes[0].buffer_range = rendering::kMaterialBlockBytes;
        writes[1].binding = 1;
        writes[1].kind = rhi::DescriptorKind::UniformBuffer;
        writes[1].buffer = variant.previous_transform;
        writes[1].buffer_range = 3U * sizeof(Vec4);
        writes[2].binding = 2;
        writes[2].kind = rhi::DescriptorKind::UniformBuffer;
        writes[2].buffer = field_buffer;
        writes[2].buffer_range = sizeof(SceneFieldBinding);
        if (Status status = device_->update_descriptor_set(variant.descriptor_set, writes);
            !status) {
            return status;
        }
    }
    return ok();
}

Expected<rhi::BindlessIndex, Error> AuthoredFrame::texture_slot(AssetId identity) noexcept {
    for (const auto& entry : texture_handles_) {
        if (entry.first == identity) {
            return texture_table_.slot_of(entry.second);
        }
    }
    char id_text[AssetId::kTextLength + 1] = {};
    (void)identity.format(id_text);
    // One that cannot be had now may be once it is imported again.
    cooked_files_.note(project_, id_text);
    if (textures_full_) {
        return fail(ErrorCode::OutOfRange, kTexturesFull);
    }
    Array<u8> cooked(*allocator_);
    if (Status status = assets::fs::read_whole(cooked_path(project_, id_text).c_str(), cooked);
        !status) {
        return make_unexpected(status.error());
    }
    // The runtime's reader, not a copy of it: `decode_cooked_texture` is the one the import suite
    // holds to the importer's writer, including its rule that an unencoded payload is RGBA8.
    Expected<rendering::pipeline::CookedTextureView, Error> view =
        rendering::pipeline::decode_cooked_texture(cooked.span());
    if (!view) {
        return make_unexpected(view.error());
    }
    // Several models may hold one image, and each has a texture of its own of the same bytes.
    const assets::ContentHash content = assets::content_hash(cooked.data(), cooked.size());
    if (const auto same = std::ranges::find(texture_contents_, content, &TextureContent::first);
        same != texture_contents_.end()) {
        texture_handles_.emplace_back(identity, same->second);
        return texture_table_.slot_of(same->second);
    }
    render::TextureRecord record;
    record.name = Name::intern(id_text);
    record.format = view->format;
    record.usage_class = render::TextureUsageClass::Color;
    record.width = view->width;
    record.height = view->height;
    record.mip_levels = view->mip_levels;
    Expected<render::TextureHandle, Error> handle = texture_server_.create_texture(record);
    if (!handle) {
        return make_unexpected(handle.error());
    }
    const render::TextureRecord* stored = texture_server_.texture(*handle);
    const Span<const u8> pixels = view->pixels;
    if (stored == nullptr || stored->bytes != pixels.size()) {
        texture_server_.destroy_texture(*handle);
        return fail(ErrorCode::InvalidArgument, "authored frame: cooked texture mip size mismatch");
    }
    const TextureUpload upload{*handle, pixels};
    if (Status status =
            texture_table_.upload(texture_server_, Span<const TextureUpload>(&upload, 1));
        !status) {
        texture_server_.destroy_texture(*handle);
        return make_unexpected(status.error());
    }
    if (texture_table_.slot_of(*handle) >= spot_shadow_slot_) {
        // The slots from the spots' maps on are the frame's own.
        (void)texture_table_.release(texture_server_, *handle);
        texture_server_.destroy_texture(*handle);
        textures_full_ = true;
        return fail(ErrorCode::OutOfRange, kTexturesFull);
    }
    texture_handles_.emplace_back(identity, *handle);
    texture_contents_.emplace_back(content, *handle);
    return texture_table_.slot_of(*handle);
}

Status AuthoredFrame::load_mesh(const std::string& reference) noexcept {
    auto mesh = std::make_unique<Mesh>(*allocator_);
    mesh->reference = reference;
    if (reference.ends_with(".cyprim")) {
        Array<u8> source(*allocator_);
        const std::string path = project_ + "/" + reference;
        if (Status status = assets::fs::read_whole(path.c_str(), source); !status) {
            return status;
        }
        const std::string_view text(reinterpret_cast<const char*>(source.data()), source.size());
        Expected<import::PrimitiveSpec, Error> spec = import::parse_primitive_source(text);
        if (!spec) {
            return make_unexpected(spec.error());
        }
        if (Status status = import::build_primitive_mesh(*spec, mesh->data); !status) {
            return status;
        }
    } else {
        Array<u8> cooked(*allocator_);
        if (Status status =
                assets::fs::read_whole(cooked_path(project_, reference).c_str(), cooked);
            !status) {
            return status;
        }
        Expected<Span<const u8>, Error> payload =
            assets::read_cooked_payload(cooked.data(), cooked.size(), true);
        if (!payload) {
            return make_unexpected(payload.error());
        }
        if (Status status = import::read_cooked_mesh(*payload, mesh->data); !status) {
            return status;
        }
    }
    if (Status status = mesh->data.validate(); !status) {
        return status;
    }
    mesh->bounds = mesh->data.bounds();
    mesh->revision = ++meshes_loaded_;
    meshes_.push_back(std::move(mesh));
    cooked_files_.note(project_, reference);
    return ok();
}

Expected<bool, Error> AuthoredFrame::reload_mesh(const std::string& reference) noexcept {
    const auto held = std::ranges::find_if(
        meshes_, [&](const auto& mesh) { return mesh->reference == reference; });
    // A character's streams are the skinning pass's, which keeps them for the session.
    if (held == meshes_.end() || !(*held)->data.skin.empty()) {
        return false;
    }
    const usize row = static_cast<usize>(held - meshes_.begin());
    if (Status loaded = load_mesh(reference); !loaded) {
        return make_unexpected(loaded.error());
    }
    meshes_[row] = std::move(meshes_.back());
    meshes_.pop_back();
    return true;
}

Status AuthoredFrame::resolve_meshes(const ser::World& world) noexcept {
    bool added = false;
    for (const ser::WorldNode& node : world.nodes()) {
        if (!node.live) {
            continue;
        }
        const std::string reference = mesh_reference(world, node);
        if (reference.empty()) {
            continue;
        }
        const auto found = std::ranges::find_if(
            meshes_, [&](const auto& mesh) { return mesh->reference == reference; });
        if (found != meshes_.end()) {
            continue;
        }
        if (Status status = load_mesh(reference); !status) {
            std::fprintf(stderr, "editor authored mesh '%s': %s\n", reference.c_str(),
                         status.error().message);
            return status;
        }
        added = true;
    }
    if (added) {
        history_.cut();
        return upload_geometry();
    }
    return ok();
}

namespace {

/// Room for eight more open tiles' triangle lists than there are.
usize terrain_index_room(const import::MeshData& mesh) noexcept {
    return mesh.indices.size() + (usize{8} * terrain::kPatternIndices);
}

}  // namespace

Status AuthoredFrame::set_terrain(const terrain::RegionSnapshot* snapshot, f32 metres,
                                  u64 generation) noexcept {
    const auto found = std::ranges::find_if(
        meshes_, [](const auto& mesh) { return mesh->reference == kTerrainMesh; });
    if (snapshot == nullptr) {
        if (found == meshes_.end()) {
            return ok();
        }
        meshes_.erase(found);
        terrain_generation_ = 0;
        history_.cut();
        return upload_geometry();
    }
    if (found != meshes_.end() && generation == terrain_generation_) {
        return ok();
    }
    cooked_looks_.clear();
    if (found != meshes_.end() && (*found)->terrain_vertices == snapshot->positions.size() &&
        generation > terrain_generation_) {
        return patch_terrain(**found, *snapshot, metres, generation);
    }
    auto mesh = std::make_unique<Mesh>(*allocator_);
    mesh->reference = std::string(kTerrainMesh);
    mesh->terrain_vertices = snapshot->positions.size();
    if (Status built = terrain_detail_.build(*snapshot, mesh->data); !built) {
        return built;
    }
    mesh->index_room = terrain_index_room(mesh->data);
    if (Status status = mesh->data.validate(); !status) {
        return status;
    }
    mesh->bounds = mesh->data.bounds();
    if (found != meshes_.end()) {
        *found = std::move(mesh);
    } else {
        meshes_.push_back(std::move(mesh));
    }
    map_terrain_layers(*snapshot, metres);
    terrain_generation_ = generation;
    history_.cut();
    return upload_geometry();
}

void AuthoredFrame::map_terrain_layers(const terrain::RegionSnapshot& snapshot,
                                       f32 metres) noexcept {
    if (Status mapped = terrain_ground_->set_region(snapshot, metres); !mapped) {
        // The terrain still draws, without its layers: `update_terrain_ground` says so.
        std::fprintf(stderr, "editor terrain layer map: %s\n", mapped.error().message);
    }
}

Status AuthoredFrame::patch_terrain(Mesh& mesh, const terrain::RegionSnapshot& snapshot, f32 metres,
                                    u64 generation) noexcept {
    // The buffers are written in place, so no frame may still be reading them.
    (void)device_->wait_idle();
    const auto first_vertex = static_cast<usize>(mesh.vertex_offset);
    auto* positions = static_cast<Vec3*>(device_->buffer_mapped_pointer(positions_)) + first_vertex;
    auto* normals =
        static_cast<PackedNormal*>(device_->buffer_mapped_pointer(normals_)) + first_vertex;
    f32 low = snapshot.tiles[0].low;
    f32 high = snapshot.tiles[0].high;
    std::vector<u32> changed;
    for (usize slot = 0; slot < snapshot.tiles.size(); ++slot) {
        const terrain::RegionTile& tile = snapshot.tiles[slot];
        low = std::min(low, tile.low);
        high = std::max(high, tile.high);
        if (tile.revision > terrain_generation_) {
            changed.push_back(static_cast<u32>(slot));
        }
    }
    std::vector<u32> written;
    if (Status updated =
            terrain_detail_.update(snapshot, {changed.data(), changed.size()}, mesh.data, written);
        !updated) {
        return updated;
    }
    for (const u32 first : written) {
        std::memcpy(positions + first, mesh.data.positions.data() + first,
                    terrain::kDetailTileVertices * sizeof(Vec3));
        for (usize vertex = first; vertex < first + terrain::kDetailTileVertices; ++vertex) {
            normals[vertex] = packed_normal(mesh.data, vertex);
        }
    }
    const bool outgrown = mesh.data.indices.size() > mesh.index_room;
    if (!outgrown && snapshot.index_revision > terrain_generation_) {
        mesh.index_count = static_cast<u32>(mesh.data.indices.size());
        auto* indices = static_cast<u32*>(device_->buffer_mapped_pointer(indices_));
        std::memcpy(indices + mesh.first_index, mesh.data.indices.data(),
                    mesh.data.indices.size() * sizeof(u32));
    }
    // The tiles are in rows from the terrain's minimum corner to its maximum.
    const Vec3 corner = snapshot.positions[0];
    const Vec3 opposite = snapshot.positions[snapshot.positions.size() - 1];
    mesh.bounds.min = Vec3{corner.x, low, corner.z};
    mesh.bounds.max = Vec3{opposite.x, high, opposite.z};
    if (snapshot.texel_revision > terrain_generation_ || !terrain_ground_->covers(metres)) {
        map_terrain_layers(snapshot, metres);
    }
    terrain_generation_ = generation;
    history_.cut();
    if (outgrown) {
        mesh.index_room = terrain_index_room(mesh.data);
        return upload_geometry();
    }
    return ok();
}

void AuthoredFrame::set_terrain_tier(rendering::layered::GroundTier tier) noexcept {
    if (terrain_ground_ != nullptr) {
        terrain_ground_->set_tier(tier);
    }
}

rendering::layered::GroundChoice AuthoredFrame::terrain_layers() const noexcept {
    return terrain_ground_ != nullptr ? terrain_ground_->drawn()
                                      : rendering::layered::GroundChoice{};
}

u32 AuthoredFrame::terrain_texture_uploads() const noexcept {
    return terrain_ground_ != nullptr ? terrain_ground_->texture_uploads() : 0;
}

u64 AuthoredFrame::terrain_texture_bytes() const noexcept {
    return terrain_ground_ != nullptr ? terrain_ground_->texture_bytes() : 0;
}

void AuthoredFrame::set_terrain_uncompressed(bool uncompressed) noexcept {
    if (terrain_ground_ != nullptr) {
        terrain_ground_->set_uncompressed(uncompressed);
    }
}

std::optional<GroundLook> AuthoredFrame::cooked_look(const std::string& reference) noexcept {
    const auto known = std::ranges::find_if(
        cooked_looks_, [&](const auto& entry) { return entry.first == reference; });
    if (known != cooked_looks_.end()) {
        return known->second;
    }
    std::optional<GroundLook> look;
    import::StandardMaterial material;
    cooked_files_.note(project_, reference);
    if (read_cooked_standard(project_, reference, *allocator_, material)) {
        look.emplace();
        look->colour =
            Vec3{material.base_colour[0], material.base_colour[1], material.base_colour[2]};
        const AssetId base_color = material.map(import::StandardMap::BaseColor).texture;
        if (!base_color.is_nil()) {
            const Expected<rhi::BindlessIndex, Error> texture = texture_slot(base_color);
            look->texture = texture ? *texture : rhi::kInvalidBindlessIndex;
        }
    }
    cooked_looks_.emplace_back(reference, look);
    return look;
}

std::optional<GroundLook> AuthoredFrame::graph_look(const std::string& reference) noexcept {
    const auto file = graph_file(reference);
    if (!file) {
        return std::nullopt;
    }
    const bool previewing = preview_graph_ && preview_graph_->first == reference;
    GroundLook look;
    look.colour = (previewing ? preview_graph_->second : **file).surface.colour;
    return look;
}

GroundLook AuthoredFrame::terrain_look(const std::string& material, Vec3 unassigned) noexcept {
    GroundLook look;
    look.colour = unassigned;
    if (names_shipped_ground(material)) {
        const GroundMaterials& shipped =
            ground_materials_ ? *ground_materials_ : GroundMaterials::installed();
        const GroundMaterial* named = shipped.named(material);
        look.colour = named != nullptr ? named->colour : unassigned;
        look.colour_is_average = named != nullptr;
        // One this installation does not have is reported as an image that is not there.
        look.image = named != nullptr ? shipped.albedo(*named) : material;
        look.metres = named != nullptr ? named->metres : look.metres;
        look.keeps_pattern = named != nullptr && named->keeps_pattern;
        return look;
    }
    if (material.ends_with(".png")) {
        look.colour = Vec3{1.0F, 1.0F, 1.0F};
        look.image = project_ + "/" + material;
        return look;
    }
    if (material.empty()) {
        return look;
    }
    return (material.ends_with(".cygraph") ? graph_look(material) : cooked_look(material))
        .value_or(look);
}

std::vector<GroundLook> AuthoredFrame::terrain_looks(const ser::World& world, usize root) noexcept {
    struct Layer {
        i64 order = 0;
        ser::EditorId identity;
        std::string material;
    };
    std::vector<Layer> layers;
    for (const ser::WorldNode& node : world.nodes()) {
        if (!node.live || node.parent != root) {
            continue;
        }
        const ser::WorldValue* order = field_value(world, node, "TerrainMaterialLayer", "order");
        if (order != nullptr) {
            layers.push_back(
                Layer{order->integer, node.full_identity,
                      field_reference(world, node, "TerrainMaterialLayer", "material")});
        }
    }
    // `TerrainStack::read`'s order, which numbered the layers the engine painted.
    std::ranges::sort(layers, [](const Layer& a, const Layer& b) {
        return std::tie(a.order, a.identity.high, a.identity.low) <
               std::tie(b.order, b.identity.high, b.identity.low);
    });
    std::vector<GroundLook> looks(1);
    looks[0] =
        terrain_look(field_reference(world, world.nodes()[root], "TerrainAuthoring", "ground"),
                     base_layer_colour());
    for (u32 index = 0; index < layers.size(); ++index) {
        looks.push_back(terrain_look(layers[index].material, unassigned_layer_colour(index)));
    }
    return looks;
}

void AuthoredFrame::update_terrain_ground(const ser::World& world) noexcept {
    terrain_layered_ = false;
    if (!terrain_place_) {
        return;
    }
    if (terrain_place_->own_material) {
        terrain_ground_->refuse("the terrain has a material of its own");
        return;
    }
    if (!only_translates(terrain_place_->matrix)) {
        // The layer map lies along the world's axes, in metres.
        terrain_ground_->refuse("the terrain is rotated or scaled");
        return;
    }
    const std::vector<GroundLook> looks = terrain_looks(world, terrain_place_->node);
    terrain_layered_ = terrain_ground_->set_layers({looks.data(), looks.size()});
    sign_shading(terrain_ground_->signature());
}

const AuthoredFrame::Mesh* AuthoredFrame::skinned_mesh() const noexcept {
    const auto found = std::ranges::find_if(
        meshes_, [](const auto& mesh) { return mesh->reference == kSkinnedMesh; });
    return found != meshes_.end() ? found->get() : nullptr;
}

u32 AuthoredFrame::skinned_draws() const noexcept {
    return recorder_.report().skinned_draws;
}

void AuthoredFrame::set_animated_nodes(Span<const AnimatedNode> nodes) {
    animated_.clear();
    if (skinned_supported_) {
        animated_.assign(nodes.begin(), nodes.end());
    }
}

u32 AuthoredFrame::characters() const noexcept {
    return characters_->count();
}

void AuthoredFrame::set_hidden_nodes(Span<const u64> identities) {
    hidden_.assign(identities.begin(), identities.end());
    effects_.hide(identities);
}

void AuthoredFrame::set_flown(Span<const FlownNode> flown) {
    flown_.assign(flown.begin(), flown.end());
}

const AnimatedNode* AuthoredFrame::animated_node(u64 identity) const noexcept {
    const auto found = std::ranges::find(animated_, identity, &AnimatedNode::identity);
    return found != animated_.end() ? &*found : nullptr;
}

Status AuthoredFrame::set_skinned_preview(const SkinnedPreview* preview) noexcept {
    if (preview == nullptr) {
        if (skinned_ != nullptr && skinned_->visible) {
            skinned_->visible = false;
            history_.cut();
        }
        return ok();
    }
    if (!skinned_supported_) {
        return fail(ErrorCode::Unsupported,
                    "this device's frame has no skinned pipelines: only Vulkan has drawn them");
    }
    if (preview->joints.size() != preview->positions.size() * 4U ||
        preview->weights.size() != preview->positions.size() * 4U ||
        preview->normals.size() != preview->positions.size() || preview->matrices.empty()) {
        return fail(ErrorCode::InvalidArgument,
                    "a skinned preview has four influences and a normal per vertex, and a pose");
    }
    if (skinned_ == nullptr || !skinned_->created ||
        skinned_->mesh_identity != preview->mesh_identity) {
        if (Status replaced = replace_skinned_mesh(*preview); !replaced) {
            return replaced;
        }
    }
    const auto bones = static_cast<u32>(preview->matrices.size());
    if (Status uploaded = skinned_->scene.upload_poses(preview->matrices, 0, bones); !uploaded) {
        return uploaded;
    }
    if (Status posed = skinned_->scene.set_pose(skinned_->instance, 0); !posed) {
        return posed;
    }
    if (!skinned_->visible) {
        history_.cut();
    }
    skinned_->visible = true;
    skinned_->position = preview->position;
    return ok();
}

Status AuthoredFrame::replace_skinned_mesh(const SkinnedPreview& preview) noexcept {
    (void)device_->wait_idle();
    if (skinned_ != nullptr) {
        skinned_->scene.destroy();
    }
    skinned_ = std::make_unique<Skinned>(*allocator_);
    // THE BIND POSE IN THE RIGID STREAMS, where a skinned draw reads its UVs (the mesh has none:
    // zeros) and nothing else.
    auto mesh = std::make_unique<Mesh>(*allocator_);
    mesh->reference = std::string(kSkinnedMesh);
    if (Status copied = mesh->data.positions.append(preview.positions); !copied) {
        return copied;
    }
    if (Status copied = mesh->data.normals.append(preview.normals); !copied) {
        return copied;
    }
    if (Status copied = mesh->data.indices.append(preview.indices); !copied) {
        return copied;
    }
    if (Status status = mesh->data.validate(); !status) {
        return status;
    }
    mesh->bounds = mesh->data.bounds();
    // Every pose of a character stays within a metre and a half of its bind pose's box.
    skinned_->bounds = Aabb::from_min_max(mesh->bounds.min - Vec3{1.5F, 1.5F, 1.5F},
                                          mesh->bounds.max + Vec3{1.5F, 1.5F, 1.5F});
    std::erase_if(meshes_, [](const auto& entry) { return entry->reference == kSkinnedMesh; });
    meshes_.push_back(std::move(mesh));
    if (Status uploaded = upload_geometry(); !uploaded) {
        return uploaded;
    }

    Array<render::PackedNormalTangent> frames(*allocator_);
    Array<render::geometry::GpuSkinInfluence> influences(*allocator_);
    for (usize vertex = 0; vertex < preview.positions.size(); ++vertex) {
        const Vec3 normal = preview.normals[vertex];
        const Vec3 tangent = std::fabs(normal.y) > 0.9F
                                 ? Vec3{1.0F, 0.0F, 0.0F}
                                 : normalize(cross(Vec3{0.0F, 1.0F, 0.0F}, normal));
        if (!frames.push_back(render::pack_normal_tangent(normal, tangent, 1.0F)) ||
            !influences.push_back(packed_influence(preview.joints.data() + (vertex * 4U),
                                                   preview.weights.data() + (vertex * 4U)))) {
            return fail(ErrorCode::OutOfMemory, "authored frame: skinned preview streams");
        }
    }
    const auto vertices = static_cast<u32>(preview.positions.size());
    const auto bones = static_cast<u32>(preview.matrices.size());
    skinning::SkinnedSceneDescription description;
    description.max_mesh_vertices = vertices;
    description.max_instance_vertices = vertices;
    description.max_pose_matrices = bones;
    description.max_meshes = 1;
    description.max_instances = 1;
    if (Status created = skinned_->scene.create(*device_, description); !created) {
        return created;
    }
    skinning::SkinnedMeshDescription described;
    described.positions = preview.positions;
    described.frames = frames.span();
    described.influences = influences.span();
    described.bone_count = bones;
    Expected<skinning::SkinnedMeshId, Error> added = skinned_->scene.add_mesh(described);
    if (!added) {
        return make_unexpected(added.error());
    }
    Expected<skinning::SkinnedInstance, Error> instance = skinned_->scene.add_instance(*added);
    if (!instance) {
        return make_unexpected(instance.error());
    }
    skinned_->instance = *instance;
    skinned_->mesh_identity = preview.mesh_identity;
    skinned_->created = true;
    history_.cut();
    return ok();
}

Status AuthoredFrame::append_skinned_preview(Vec3 eye) noexcept {
    const Mesh* mesh = skinned_mesh();
    if (skinned_ == nullptr || !skinned_->visible || mesh == nullptr) {
        return ok();
    }
    if (instances_.size() >= kCapacity) {
        return fail(ErrorCode::OutOfRange, "authored frame: no slot for the skinned preview");
    }
    const Mat4 matrix = Mat4::from_translation(skinned_->position);
    const Aabb bounds = transformed_bounds(skinned_->bounds, matrix);
    Instance instance;
    instance.identity = kSkinnedIdentity;
    instance.mesh = static_cast<u32>(
        std::ranges::find_if(meshes_, [mesh](const auto& entry) { return entry.get() == mesh; }) -
        meshes_.begin());
    instance.bounds = bounds;
    instance.materials.push_back(kSkinnedMaterialSlot);
    SpatialEntry entry;
    entry.bounds = bounds;
    entry.stable_id = kSkinnedIdentity;
    entry.gpu_slot = static_cast<u32>(instances_.size());
    entry.radius = radius_of(bounds);
    entry.flags |= kSpatialSkinned;
    if (Expected<u32, Error> inserted = index_.insert(entry); !inserted) {
        return make_unexpected(inserted.error());
    }
    instances_.push_back(std::move(instance));
    current_models_.emplace_back(kSkinnedIdentity, matrix);
    sign_shading(kSkinnedIdentity);
    return transforms_.push_back(relative_transform(matrix, eye));
}

Status AuthoredFrame::set_gi_overlay(render::DebugViewMode mode, Span<const u32> texels, u32 width,
                                     u32 height) noexcept {
    const bool gi_view =
        rendering::gi::gi_debug_view_from_name(render::debug_view_mode_name(mode)) !=
        rendering::gi::GiDebugView::Count;
    if (!gi_view) {
        if (gi_mode_ != render::DebugViewMode::Off) {
            history_.cut();
        }
        gi_mode_ = render::DebugViewMode::Off;
        return ok();
    }
    if (width != width_ || height != height_ || texels.size() != usize{width} * height) {
        return fail(ErrorCode::InvalidArgument, "authored frame: a GI view is the frame's size");
    }
    if (gi_overlay_ == nullptr) {
        gi_overlay_ = std::make_unique<rendering::lightmaps::GiDebugOverlayTexture>();
        gi_overlay_->initialize(*device_, *allocator_);
    }
    if (Status uploaded = gi_overlay_->upload(texels, width, height); !uploaded) {
        gi_mode_ = render::DebugViewMode::Off;
        return uploaded;
    }
    gi_mode_ = mode;
    return ok();
}

bool AuthoredFrame::global_illumination_supported() const noexcept {
    // THE DEVICE GI HAS RUN ON VULKAN ONLY. Its Metal shaders are compiled and committed, and no
    // suite has run them on a device, so the viewport keeps the processor's views there — the
    // skinned variants' rule.
    return device_->capabilities().backend() == rhi::BackendKind::Vulkan &&
           rendering::gi_gpu::GpuGiFrame::supported(*device_);
}

Status AuthoredFrame::make_gi_frame(rendering::gi::IlluminationSystem& system) noexcept {
    auto made = std::make_unique<rendering::gi_gpu::GpuGiFrame>();
    rendering::gi_gpu::GpuGiFrameDescription description;
    description.width = assembly_.render_width();
    description.height = assembly_.render_height();
    if (Status created = made->create(*allocator_, *device_, system, description); !created) {
        gi_system_ = nullptr;
        return created;
    }
    gi_frame_ = std::move(made);
    history_.cut();
    return ok();
}

Status AuthoredFrame::fit_global_illumination() noexcept {
    if (gi_frame_ == nullptr || gi_system_ == nullptr ||
        gi_frame_->fits(assembly_.render_width(), assembly_.render_height())) {
        return ok();
    }
    if (Status made = gi_frame_->resize(assembly_.render_width(), assembly_.render_height());
        !made) {
        return made;
    }
    history_.cut();
    return set_device_gi_view(gi_device_mode_);
}

Status AuthoredFrame::set_global_illumination(const AuthoredGi* gi) noexcept {
    if (gi == nullptr || gi->system == nullptr) {
        if (gi_frame_ != nullptr) {
            (void)device_->wait_idle();
            gi_frame_.reset();
            history_.cut();
        }
        gi_system_ = nullptr;
        gi_composite_ = false;
        gi_device_mode_ = render::DebugViewMode::Off;
        return ok();
    }
    if (!initialized_) {
        return fail(ErrorCode::Unavailable, "authored frame: not initialized");
    }
    if (!global_illumination_supported()) {
        return fail(ErrorCode::Unsupported,
                    "authored frame: the device GI needs compute and a shader format it ships");
    }
    if (gi_frame_ != nullptr && (gi_system_ != gi->system || gi_generation_ != gi->generation)) {
        // THE OLD SYSTEM IS GONE: the preview rebuilt it. Its device half is released without a
        // word to it — it mirrored into nothing that outlives it.
        (void)device_->wait_idle();
        gi_frame_->forget_system();
        gi_frame_.reset();
    }
    if (gi_frame_ != nullptr && !gi_frame_->holds(*gi->system)) {
        gi_frame_.reset();
    }
    if (gi_frame_ == nullptr) {
        if (Status made = make_gi_frame(*gi->system); !made) {
            return made;
        }
    }
    gi_system_ = gi->system;
    gi_generation_ = gi->generation;
    gi_bounds_ = gi->bounds;
    gi_frame_index_ = gi->frame;
    gi_slice_height_ = gi->field_slice_height;
    if (gi_composite_ != gi->composite) {
        history_.cut();
    }
    gi_composite_ = gi->composite;
    // The view the editor asked for, kept across a rebuild of the device half.
    return set_device_gi_view(gi_device_mode_);
}

Status AuthoredFrame::set_device_gi_view(render::DebugViewMode mode) noexcept {
    const rendering::gi::GiDebugView view =
        rendering::gi::gi_debug_view_from_name(render::debug_view_mode_name(mode));
    if (view == rendering::gi::GiDebugView::Count) {
        if (gi_device_mode_ != render::DebugViewMode::Off) {
            history_.cut();
        }
        gi_device_mode_ = render::DebugViewMode::Off;
        return gi_frame_ != nullptr ? gi_frame_->set_debug_view({}) : ok();
    }
    if (gi_frame_ == nullptr) {
        return fail(ErrorCode::Unavailable, "authored frame: no device GI to draw the view with");
    }
    rendering::gi_gpu::GpuGiDebugViewSettings settings;
    settings.view = view;
    settings.field_slice_height = gi_slice_height_;
    if (Status set = gi_frame_->set_debug_view(settings); !set) {
        gi_device_mode_ = render::DebugViewMode::Off;
        return set;
    }
    gi_device_mode_ = mode;
    return ok();
}

Vec3 AuthoredFrame::ambient_radiance(bool editor_lighting) const noexcept {
    const f32 fill = editor_lighting ? studio_fill() : 0.0F;
    return assembly_.sky_irradiance() + Vec3{fill, fill, fill};
}

f32 AuthoredFrame::studio_fill() const noexcept {
    const AuthoredExposureSettings& exposure = exposure_.settings();
    return exposure.authored && world_lit_ ? 0.0F : kStudioFill * exposure.studio_scale();
}

f64 AuthoredFrame::gi_device_ms() const noexcept {
    if (gi_frame_ == nullptr) {
        return 0.0;
    }
    const rendering::gi_gpu::GpuGiCost cost = gi_frame_->last_cost();
    return cost.any() ? cost.total_ms() : 0.0;
}

Status AuthoredFrame::prepare_world(const ser::World& world) noexcept {
    if (Status status = resolve_meshes(world); !status) {
        return status;
    }
    return build_instances(world, Vec3{});
}

void AuthoredFrame::release_geometry() noexcept {
    for (rhi::BufferHandle* buffer : {&positions_, &normals_, &uvs_, &places_, &indices_}) {
        if (!buffer->is_null()) {
            device_->destroy_buffer(*buffer);
            *buffer = {};
        }
    }
}

Status AuthoredFrame::append_coarse(Mesh& mesh, Array<u32>& indices) noexcept {
    // A mesh that changes where it stands keeps to its own triangles.
    if (mesh.index_room != 0U || mesh.reference == kTerrainMesh) {
        return ok();
    }
    if (!mesh.coarse_made) {
        std::vector<u32> parts;
        parts.reserve(mesh.data.skin.size());
        for (const auto& skin : mesh.data.skin) {
            const auto* const heaviest = std::ranges::max_element(skin.weights);
            parts.push_back(skin.joints[heaviest - std::begin(skin.weights)]);
        }
        std::vector<IndexRun> runs;
        for (const import::MeshSection& section : mesh.data.sections) {
            runs.push_back({section.first_index, section.index_count});
        }
        if (runs.empty()) {
            runs.push_back({0, static_cast<u32>(mesh.data.indices.size())});
        }
        if (Status made =
                mesh.coarse.build(mesh.data.positions.span(), {parts.data(), parts.size()},
                                  mesh.data.indices.span(), {runs.data(), runs.size()});
            !made) {
            return made;
        }
        mesh.coarse_made = true;
    }
    return indices.append(mesh.coarse.indices());
}

f32 AuthoredFrame::drawn_shadow_texel(const Instance& caster) const noexcept {
    if (cast_everything_) {
        return 0.0F;
    }
    if (recorder_.draws_sun_world()) {
        return sun_fit_.texel_world_size;
    }
    if (const u32 cascade = recorder_.drawn_sun_cascade(); cascade < sun_fit_.cascade_count) {
        return sun_fit_.cascades[cascade].texel_world_size;
    }
    const u32 lamp = recorder_.drawn_lamp_view();
    if (lamp >= lamp_views_.size()) {
        return 0.0F;
    }
    // A lamp's maps have the sides it lights, whose own shadow is nearer to them than the sun's far
    // sides are: half a texel there.
    const Vec3 middle = (caster.bounds.min + caster.bounds.max) * 0.5F;
    const f32 reach = length(caster.bounds.max - middle);
    const f32 away = length(middle - lamp_views_[lamp].eye) - reach;
    return 0.5F * lamp_views_[lamp].least_angle * std::max(away, 0.0F);
}

void AuthoredFrame::coarsen(const Instance& caster, u32 surface, u32 material, u32& first,
                            u32& count) const noexcept {
    const f32 texel = drawn_shadow_texel(caster);
    if (texel <= 0.0F || model_surface_.cuts(material)) {
        return;
    }
    const Mesh& mesh = *meshes_[caster.mesh];
    const CoarseLevel* const level =
        coarse_level(mesh.coarse.levels(mesh.data.sections.empty() ? 0U : surface),
                     texel / std::max(caster.scale, 1.0e-6F));
    if (level != nullptr) {
        first = mesh.first_index + mesh.index_count + level->first_index;
        count = level->index_count;
    }
}

Status AuthoredFrame::upload_geometry() noexcept {
    Array<f32> positions(*allocator_);
    Array<u16> normals(*allocator_);
    Array<f32> uvs(*allocator_);
    Array<u32> indices(*allocator_);
    for (const auto& mesh : meshes_) {
        mesh->first_index = static_cast<u32>(indices.size());
        mesh->index_count = static_cast<u32>(mesh->data.indices.size());
        mesh->vertex_offset = static_cast<i32>(positions.size() / 3U);
        for (usize vertex = 0; vertex < mesh->data.positions.size(); ++vertex) {
            const Vec3 p = mesh->data.positions[vertex];
            if (Status status = positions.push_back(p.x); !status) {
                return status;
            }
            if (Status status = positions.push_back(p.y); !status) {
                return status;
            }
            if (Status status = positions.push_back(p.z); !status) {
                return status;
            }
            for (u16 lane : packed_normal(mesh->data, vertex)) {
                if (Status status = normals.push_back(lane); !status) {
                    return status;
                }
            }
            const Vec2 uv = mesh->data.uvs.empty() ? Vec2{} : mesh->data.uvs[vertex];
            if (Status status = uvs.push_back(uv.x); !status) {
                return status;
            }
            if (Status status = uvs.push_back(uv.y); !status) {
                return status;
            }
        }
        for (u32 index : mesh->data.indices) {
            if (Status status = indices.push_back(index); !status) {
                return status;
            }
        }
        if (Status status = append_coarse(*mesh, indices); !status) {
            return status;
        }
        if (mesh->index_room > mesh->data.indices.size()) {
            const usize room = indices.size() + mesh->index_room - mesh->data.indices.size();
            if (Status status = indices.resize(room); !status) {
                return status;
            }
        }
    }
    Array<f32> places(*allocator_);
    if (plants_ != nullptr && plants_->loaded()) {
        // No draw of the scene's reads this stream, which is as long as the others.
        if (Status status = places.resize(uvs.size()); !status) {
            return status;
        }
        if (Status status = plants_->append({&positions, &normals, &uvs, &places, &indices});
            !status) {
            return status;
        }
    }
    (void)device_->wait_idle();
    release_geometry();
    struct Request {
        const char* name;
        const void* data;
        u64 bytes;
        rhi::BufferUsage usage;
        rhi::BufferHandle* out;
    };
    const Request requests[] = {
        {"editor positions", positions.data(), positions.size() * sizeof(f32),
         rhi::BufferUsage::Vertex, &positions_},
        {"editor normals", normals.data(), normals.size() * sizeof(u16), rhi::BufferUsage::Vertex,
         &normals_},
        {"editor uvs", uvs.data(), uvs.size() * sizeof(f32), rhi::BufferUsage::Vertex, &uvs_},
        {"editor indices", indices.data(), indices.size() * sizeof(u32), rhi::BufferUsage::Index,
         &indices_},
        {"editor plant places", places.data(), places.size() * sizeof(f32),
         rhi::BufferUsage::Vertex, &places_},
    };
    for (const Request& request : requests) {
        if (request.out == &places_ && places.empty()) {
            continue;
        }
        Expected<rhi::BufferHandle, Error> buffer =
            upload(*device_, request.name, request.data, request.bytes, request.usage);
        if (!buffer) {
            return make_unexpected(buffer.error());
        }
        *request.out = *buffer;
    }
    GeometrySource source;
    source.streams[kPositionStream] = positions_;
    source.streams[kNormalStream] = normals_;
    source.streams[kUvStream] = uvs_;
    source.lightmap_uvs = places_;
    source.geometry = &AuthoredFrame::geometry;
    source.user = this;
    recorder_.set_geometry(source);
    return ok();
}

Status AuthoredFrame::build_instances(const ser::World& world, Vec3 eye,
                                      bool editor_lighting) noexcept {
    history_.begin();
    sign_shading(editor_lighting);
    index_.reset();
    terrain_place_.reset();
    instances_.clear();
    current_models_.clear();
    standing_.clear();
    light_markers_.clear();
    camera_markers_.clear();
    material_problems_.clear();
    graphs_read_.clear();
    surface_programs_.collect();
    transforms_.clear();
    lights_.clear();
    characters_->begin();
    bool authored_light_present = false;
    const Span<const ser::WorldNode> nodes = world.nodes().span();
    Array<Transform> stands(*allocator_);
    if (Status status = ser::world_transforms(world, stands); !status) {
        return status;
    }
    std::vector<const AnimatedNode*> posed_by(animated_.empty() ? 0U : nodes.size());
    for (usize row = 0; row < nodes.size(); ++row) {
        const ser::WorldNode& node = nodes[row];
        const AnimatedNode* animated = nullptr;
        if (!posed_by.empty() && node.live) {
            animated = animated_by(node, row, posed_by);
        }
        if (!node.shown()) {
            prepare_hidden(world, node);
            continue;
        }
        if (std::ranges::binary_search(hidden_, node.identity)) {
            continue;
        }
        const Mat4 matrix = stands[row].to_matrix();
        const u32 parent = ser::parent_row(world, node);
        const Quat above =
            parent == ser::WorldNode::kNoParent ? Quat::identity() : stands[parent].rotation;
        Transform own;
        standing_.push_back({node.identity,
                             {stands[row].translation, stands[row].rotation, above},
                             ser::transform_of(world, node, own)});
        authored_light_present |= has_light_source(world, node);
        if (Status status = append_lights(world, node, matrix); !status) {
            return status;
        }
        if (Status status = append_instance(world, node, node.identity, matrix, eye, animated);
            !status) {
            return status;
        }
    }
    if (Status status = append_flown(world, eye); !status) {
        return status;
    }
    if (Status status = characters_->finish(); !status) {
        return status;
    }
    if (Status status = append_skinned_preview(eye); !status) {
        return status;
    }
    if (Status status = cut_on_changed_objects(eye); !status) {
        return status;
    }
    world_lit_ = authored_light_present;
    if (lights_.empty() && editor_lighting && !authored_light_present) {
        render::LightDescription preview;
        preview.kind = render::LightKind::Directional;
        preview.intensity = 22000.0F * exposure_.settings().studio_scale();
        preview.transform.rotation =
            Quat::look_rotation(normalize(Vec3{-0.28F, -0.82F, -0.50F}), Vec3{0, 1, 0});
        preview.color[1] = 0.96F;
        preview.color[2] = 0.88F;
        preview.stable_id = 1;
        if (Status status = lights_.push_back(preview); !status) {
            return status;
        }
    }
    surface_programs_.release_unused();
    return ok();
}

Status AuthoredFrame::append_lights(const ser::World& world, const ser::WorldNode& node,
                                    const Mat4& matrix) noexcept {
    if (!append_light(world, node, matrix, lights_)) {
        return fail(ErrorCode::OutOfMemory, "authored frame: cannot append light");
    }
    const Vec3 origin = point(matrix, Vec3{});
    const Vec3 forward = normalize(point(matrix, Vec3{0, 0, -1}) - origin);
    const ser::WorldValue* kind =
        has_light_source(world, node) ? field_value(world, node, "LightSource", "kind") : nullptr;
    if (kind != nullptr && kind->kind == ser::WorldValueKind::Int && kind->integer >= 0 &&
        kind->integer < static_cast<i64>(render::LightKind::Count)) {
        light_markers_.push_back(LightMarker{
            node.identity, static_cast<render::LightKind>(kind->integer), origin, forward});
    }
    if (field_value(world, node, "Camera", "projection.fov_y") != nullptr) {
        camera_markers_.push_back(CameraMarker{node.identity, origin, forward});
    }
    return ok();
}

void AuthoredFrame::prepare_hidden(const ser::World& world, const ser::WorldNode& node) noexcept {
    if (!node.live) {
        return;
    }
    const std::string reference = mesh_reference(world, node);
    const auto found = std::ranges::find_if(
        meshes_, [&reference](const auto& mesh) { return mesh->reference == reference; });
    if (!reference.empty() && found != meshes_.end()) {
        (void)section_materials(world, node, **found, false);
    }
}

Status AuthoredFrame::cut_on_changed_objects(Vec3 eye) noexcept {
    // Only a complete list compares with the last frame's: the animation preview is in both.
    if (playing_ ||
        std::ranges::equal(current_models_, previous_models_, {}, &std::pair<u64, Mat4>::first,
                           &std::pair<u64, Mat4>::first)) {
        return ok();
    }
    history_.cut();
    for (usize row = 0; row < instances_.size(); ++row) {
        const Instance& placed = instances_[row];
        if (Status status =
                update_previous_transform(placed.identity, current_models_[row].second, eye,
                                          {placed.materials.data(), placed.materials.size()});
            !status) {
            return status;
        }
    }
    return ok();
}

const AnimatedNode* AuthoredFrame::animated_by(
    const ser::WorldNode& node, usize row,
    std::vector<const AnimatedNode*>& posed_by) const noexcept {
    const AnimatedNode* animated = animated_node(node.identity);
    if (animated == nullptr && node.parent < row) {
        animated = posed_by[node.parent];
    }
    posed_by[row] = animated;
    return animated;
}

std::vector<u32> AuthoredFrame::section_materials(const ser::World& world,
                                                  const ser::WorldNode& node, const Mesh& mesh,
                                                  bool posed) noexcept {
    std::vector<u32> materials;
    const std::string primary = field_reference(world, node, "MeshRenderer", "material");
    const usize sections = std::max<usize>(mesh.data.sections.size(), 1);
    for (usize section = 0; section < sections; ++section) {
        const u32 material_index =
            mesh.data.sections.empty() ? 0U : mesh.data.sections[section].material;
        std::string material_reference = field_reference(world, node, "ImportedMaterialSlots",
                                                         "slot_" + std::to_string(material_index));
        if (material_reference.empty() && material_index == 0) {
            material_reference = primary;
        }
        // A material that cannot be drawn costs its own object and nothing else.
        Expected<u32, Error> material = material_slot(world, node, material_reference);
        if (material && posed && variant_of(*material) != nullptr) {
            material = fail(ErrorCode::Unsupported, kPosedGraph);
        }
        if (!material) {
            material_problems_.push_back(
                MaterialProblem{node.identity, std::string(world.text(node.name)),
                                material_reference, material.error().message});
        }
        materials.push_back(material.value_or(kErrorMaterialSlot));
    }
    return materials;
}

void AuthoredFrame::pose_instance(const AnimatedNode* animated, const Mat4& matrix,
                                  const ser::World& world, const ser::WorldNode& node,
                                  Instance& instance) noexcept {
    const Mesh& mesh = *meshes_[instance.mesh];
    if (animated == nullptr || animated->mesh != mesh.reference) {
        return;
    }
    Aabb bounds;
    const auto character =
        characters_->add(node.identity, mesh.reference, mesh.data, animated->matrices, bounds);
    if (!character) {
        // Drawn at rest, and said: one stale character does not stop the frame.
        material_problems_.push_back(MaterialProblem{node.identity,
                                                     std::string(world.text(node.name)),
                                                     mesh.reference, character.error().message});
        return;
    }
    instance.character = *character;
    instance.bounds = transformed_bounds(bounds, matrix);
}

Status AuthoredFrame::append_flown(const ser::World& world, Vec3 eye) noexcept {
    // Those of one kind follow each other as a rule.
    const ser::WorldNode* node = nullptr;
    for (const FlownNode& flown : flown_) {
        if (node == nullptr || node->identity != flown.node) {
            const Span<const ser::WorldNode> nodes = world.nodes().span();
            const auto found = std::ranges::find(nodes, flown.node, &ser::WorldNode::identity);
            node = found != nodes.end() ? &*found : nullptr;
        }
        if (node == nullptr) {
            continue;
        }
        const u64 identity = hash_combine(flown.node, flown.key + 1U);
        if (Status status = append_instance(world, *node, identity, flown.placed, eye, nullptr);
            !status) {
            return status;
        }
    }
    return ok();
}

Status AuthoredFrame::append_instance(const ser::World& world, const ser::WorldNode& node,
                                      u64 identity, const Mat4& matrix, Vec3 eye,
                                      const AnimatedNode* animated) noexcept {
    std::string reference = mesh_reference(world, node);
    if (reference.empty() && is_terrain_root(world, node)) {
        reference = kTerrainMesh;
    }
    if (reference.empty()) {
        return ok();
    }
    const auto found = std::ranges::find_if(
        meshes_, [&](const auto& mesh) { return mesh->reference == reference; });
    if (found == meshes_.end()) {
        return ok();
    }
    if (instances_.size() >= kCapacity) {
        return fail(ErrorCode::OutOfRange, "authored frame: more than 4096 mesh instances");
    }

    Instance instance;
    instance.identity = identity;
    instance.mesh = static_cast<u32>(found - meshes_.begin());
    instance.bounds = transformed_bounds((*found)->bounds, matrix);
    instance.scale = longest_axis(matrix);
    pose_instance(animated, matrix, world, node, instance);
    instance.casts_shadow = mesh_shadow_flag(world, node, "casts_shadow");
    instance.receives_shadow = mesh_shadow_flag(world, node, "receives_shadow");
    const std::string primary = field_reference(world, node, "MeshRenderer", "material");
    instance.materials = section_materials(world, node, **found, instance.character.has_value());
    if (Status status = update_previous_transform(
            identity, matrix, eye, {instance.materials.data(), instance.materials.size()});
        !status) {
        return status;
    }
    SpatialEntry entry;
    entry.bounds = instance.bounds;
    entry.stable_id = identity;
    entry.gpu_slot = static_cast<u32>(instances_.size());
    entry.radius = radius_of(instance.bounds);
    if (instance.character) {
        entry.flags |= kSpatialSkinned;
    }
    // Neither at rest, which is how the editor shows it, nor what it wears.
    if (animated == nullptr && (*found)->data.skin.empty()) {
        entry.layer_mask |= effects::kDecalReceiver;
    }
    if (!instance.casts_shadow) {
        entry.flags &= ~kSpatialCastsShadow;
    }
    if (!instance.receives_shadow) {
        entry.flags &= ~kSpatialReceivesShadow;
    }
    // A terrain goes in tile by tile once the camera is known: `place_terrain`.
    if (reference != kTerrainMesh) {
        if (Expected<u32, Error> inserted = index_.insert(entry); !inserted) {
            return make_unexpected(inserted.error());
        }
    }
    if (reference == kTerrainMesh && !terrain_place_) {
        terrain_place_ = TerrainPlace{static_cast<usize>(&node - world.nodes().data()),
                                      instances_.size(), matrix, !primary.empty()};
    }
    instances_.push_back(std::move(instance));
    current_models_.emplace_back(identity, matrix);
    InstanceTransform transformed = relative_transform(matrix, eye);
    const ser::WorldValue* tint = field_value(world, node, "MeshRenderer", "tint");
    if (tint != nullptr && tint->kind == ser::WorldValueKind::Vec3) {
        for (u32 channel = 0; channel < 3; ++channel) {
            transformed.tint[channel] = tint->lanes[channel];
        }
    }
    const Instance& placed = instances_.back();
    sign_object(placed.identity);
    sign_object(placed.mesh);
    sign_object(placed.materials.data(), placed.materials.size() * sizeof(u32));
    // Whether it is posed, not how: its motion vectors follow a pose, but not a rig that came or
    // went.
    sign_object(placed.character.has_value());
    for (u32 channel = 0; channel < 3; ++channel) {
        sign_object(transformed.tint[channel]);
    }
    return transforms_.push_back(transformed);
}

Status AuthoredFrame::place_terrain(Vec3 eye, f32 pixels_per_radian) noexcept {
    terrain_patches_.clear();
    patch_of_slot_.clear();
    std::vector<TerrainPatch> chosen;
    usize placement = 0;
    for (usize row = 0; row < instances_.size(); ++row) {
        const Instance& placed = instances_[row];
        if (meshes_[placed.mesh]->reference != kTerrainMesh) {
            continue;
        }
        const Mat4& matrix = current_models_[row].second;
        if (Status status =
                terrain_detail_.select(placement, matrix, eye, pixels_per_radian, chosen);
            !status) {
            return status;
        }
        ++placement;
        for (const TerrainPatch& patch : chosen) {
            SpatialEntry entry;
            entry.bounds = transformed_bounds(patch.bounds, matrix);
            // One object drawn in parts, as a mesh's sections are: the draws share an identity and
            // differ in their surface.
            entry.stable_id = placed.identity;
            entry.gpu_slot = static_cast<u32>(row);
            entry.radius = radius_of(entry.bounds);
            entry.layer_mask |= effects::kDecalReceiver;
            entry.flags &= ~((placed.casts_shadow ? 0U : u32{kSpatialCastsShadow}) |
                             (placed.receives_shadow ? 0U : u32{kSpatialReceivesShadow}));
            Expected<u32, Error> slot = index_.insert(entry);
            if (!slot) {
                return make_unexpected(slot.error());
            }
            terrain_patches_.push_back(patch);
            patch_of_slot_.resize(std::max<usize>(patch_of_slot_.size(), usize{*slot} + 1), 0U);
            patch_of_slot_[*slot] = static_cast<u32>(terrain_patches_.size());
        }
    }
    return ok();
}

Status AuthoredFrame::place_plants(const FoliageView& view, const Mat4& terrain) noexcept {
    row_identities_.clear();
    for (const auto& placed : current_models_) {
        if (Status status = row_identities_.push_back(placed.first); !status) {
            return status;
        }
    }
    sign_shading(plants_->signature());
    return plants_->place(view, terrain, static_cast<u32>(transforms_.size()), index_, transforms_,
                          row_identities_);
}

const TerrainPatch* AuthoredFrame::patch_at(u32 slot) const noexcept {
    const u32 held = slot < patch_of_slot_.size() ? patch_of_slot_[slot] : 0U;
    return held != 0 ? &terrain_patches_[held - 1U] : nullptr;
}

void AuthoredFrame::count_terrain() noexcept {
    terrain_drawn_ = {};
    terrain_drawn_.tiles = static_cast<u32>(terrain_patches_.size());
    const auto is_terrain = [this](const render::DrawItem& item) {
        return !plants_->owns(item.instance_slot) &&
               meshes_[instances_[item.instance_slot].mesh]->reference == kTerrainMesh;
    };
    for (const render::DrawItem& item : assembly_.layer(render::SortLayer::Opaque)) {
        if (is_terrain(item)) {
            ++terrain_drawn_.seen;
            terrain_drawn_.triangles += terrain_patches_[item.surface].index_count / 3U;
        }
    }
    for (const render::DrawItem& item : assembly_.unseen_casters()) {
        terrain_drawn_.shadow_only += is_terrain(item) ? 1U : 0U;
    }
}

Status AuthoredFrame::set_foliage(const cy::foliage::PaintedFoliage* painted,
                                  Span<const std::string> keys) noexcept {
    return plants_->set(painted, keys) ? upload_geometry() : ok();
}

const FoliageDrawn& AuthoredFrame::foliage_drawn() const noexcept {
    return plants_->drawn();
}

FoliageView AuthoredFrame::foliage_view(const first_light::Camera& camera,
                                        f32 seconds) const noexcept {
    FoliageView out;
    out.eye = Vec3{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                   static_cast<f32>(camera.position[2])};
    out.fov_y_radians = field_of_view(camera);
    out.height = height_;
    out.seconds = seconds;
    out.wind = world_wind_.now();
    out.previous_wind = world_wind_.before();
    const Mat4 projection = perspective_reversed_z(
        out.fov_y_radians, static_cast<f32>(width_) / static_cast<f32>(height_),
        camera.near_plane > 0.0F ? camera.near_plane : 0.1F, 10000.0F);
    out.relative_to_clip = projection * look_at(Vec3{}, camera.forward, camera.up);
    out.frustum = Frustum::from_view_projection(
        projection * look_at(out.eye, out.eye + camera.forward, camera.up));
    return out;
}

void AuthoredFrame::light_grass_as_terrain() noexcept {
    if (!plants_->grass_grows() || !terrain_place_) {
        return;
    }
    const auto draws = assembly_.draws().instances.span();
    for (u32 draw = 0; draw < draws.size(); ++draw) {
        if (draws[draw].instance_slot == terrain_place_->instance) {
            plants_->light_grass_as(draw);
            return;
        }
    }
}

Status AuthoredFrame::update_previous_transform(u64 identity, const Mat4& matrix, Vec3 eye,
                                                Span<const u32> materials) noexcept {
    Mat4 prior = matrix;
    Vec3 prior_eye = eye;
    if (history_.kept_so_far()) {
        const auto found = std::ranges::find_if(
            previous_models_, [identity](const auto& entry) { return entry.first == identity; });
        if (found != previous_models_.end()) {
            prior = found->second;
            prior_eye = previous_eye_;
        }
    }
    const InstanceTransform relative = relative_transform(prior, prior_eye);
    for (u32 slot : materials) {
        const MaterialVariant* variant = variant_of(slot);
        if (variant == nullptr) {
            continue;
        }
        void* mapped = device_->buffer_mapped_pointer(variant->previous_transform);
        if (mapped == nullptr) {
            return fail(ErrorCode::Internal, "authored scene previous transform is not mapped");
        }
        std::memcpy(mapped, &relative, 3U * sizeof(Vec4));
    }
    return ok();
}

Span<const DrawSurface> AuthoredFrame::surfaces(const VisibleInstance& instance,
                                                void* user) noexcept {
    static thread_local std::vector<DrawSurface> surfaces;
    const auto& frame = *static_cast<const AuthoredFrame*>(user);
    if (frame.plants_->owns(instance.gpu_slot)) {
        return frame.plants_->surfaces(instance);
    }
    if (instance.gpu_slot >= frame.instances_.size()) {
        return {};
    }
    const Instance& placed = frame.instances_[instance.gpu_slot];
    const TerrainPatch* patch = frame.patch_at(instance.slot);
    surfaces.resize(placed.materials.size());
    for (usize section = 0; section < surfaces.size(); ++section) {
        DrawSurface& surface = surfaces[section];
        surface = DrawSurface{};
        surface.mesh = placed.mesh + 1U;
        surface.material = placed.materials[section];
        surface.surface = patch != nullptr ? static_cast<u32>(patch - frame.terrain_patches_.data())
                                           : static_cast<u32>(section);
        surface.blend = render::BlendMode::Opaque;
    }
    if (frame.model_surface_.sees_through()) {
        frame.see_through_surfaces(surfaces);
    }
    return {surfaces.data(), surfaces.size()};
}

bool AuthoredFrame::character_geometry(const render::DrawItem& item, const Instance& placed,
                                       u32 material, DrawGeometry& out) const noexcept {
    const Mesh& mesh = *meshes_[placed.mesh];
    skinning::SkinnedDrawMesh draw;
    draw.indices = indices_;
    draw.wide_indices = true;
    draw.index_count = mesh.index_count;
    draw.first_index = mesh.first_index;
    draw.static_vertex_offset = mesh.vertex_offset;
    if (!mesh.data.sections.empty()) {
        if (item.surface >= mesh.data.sections.size()) {
            return false;
        }
        draw.first_index += mesh.data.sections[item.surface].first_index;
        draw.index_count = mesh.data.sections[item.surface].index_count;
    }
    coarsen(placed, item.surface, material, draw.first_index, draw.index_count);
    return placed.character && characters_->geometry(*placed.character, draw, out);
}

bool AuthoredFrame::geometry(const render::DrawItem& item, const GpuDrawInstance& instance,
                             void* user, DrawGeometry& out) noexcept {
    const auto& frame = *static_cast<const AuthoredFrame*>(user);
    if (frame.plants_->owns(instance.instance_slot)) {
        return frame.plants_->geometry(item, frame.indices_, out);
    }
    if (instance.instance_slot >= frame.instances_.size()) {
        return false;
    }
    const Instance& placed = frame.instances_[instance.instance_slot];
    const Mesh& mesh = *frame.meshes_[placed.mesh];
    if (placed.character) {
        return frame.character_geometry(item, placed, instance.material, out);
    }
    if (placed.identity == kSkinnedIdentity && frame.skinned_ != nullptr) {
        // The skinning pass's output, with the mesh's indices and its UVs in the rigid streams.
        skinning::SkinnedDrawMesh draw;
        draw.indices = frame.indices_;
        draw.wide_indices = true;
        draw.index_count = mesh.index_count;
        draw.first_index = mesh.first_index;
        draw.static_vertex_offset = mesh.vertex_offset;
        return skinning::skinned_draw_geometry(frame.skinned_->scene, frame.skinned_->instance,
                                               draw, out);
    }
    out.indices = frame.indices_;
    out.wide_indices = true;
    out.first_index = mesh.first_index;
    out.index_count = mesh.index_count;
    out.vertex_offset = mesh.vertex_offset;
    if (mesh.reference == kTerrainMesh) {
        const TerrainPatch& patch = frame.terrain_patches_[item.surface];
        out.first_index += patch.first_index;
        out.index_count = patch.index_count;
        out.vertex_offset += static_cast<i32>(patch.vertex_offset);
        return true;
    }
    if (!mesh.data.sections.empty()) {
        if (item.surface >= mesh.data.sections.size()) {
            return false;
        }
        const import::MeshSection& section = mesh.data.sections[item.surface];
        out.first_index += section.first_index;
        out.index_count = section.index_count;
    }
    frame.coarsen(placed, item.surface, instance.material, out.first_index, out.index_count);
    return true;
}

bool AuthoredFrame::select_material_pipeline(FramePipelineKind kind, const render::DrawItem& item,
                                             const GpuDrawInstance& instance, void* user,
                                             DrawPipelineSelection& out) noexcept {
    const auto& frame = *static_cast<const AuthoredFrame*>(user);
    if (frame.plants_->owns(instance.instance_slot)) {
        return frame.plants_->select(kind, item, out);
    }
    if (kind == FramePipelineKind::Opaque && frame.terrain_layered_ && frame.terrain_place_ &&
        instance.instance_slot == frame.terrain_place_->instance) {
        frame.terrain_ground_->select(out);
        return true;
    }
    const MaterialVariant* found = frame.variant_of(instance.material);
    if (found == nullptr) {
        const bool skinned = instance.instance_slot < frame.instances_.size() &&
                             frame.instances_[instance.instance_slot].character.has_value();
        return frame.model_surface_.select(kind, instance.material, skinned, out);
    }
    switch (kind) {
        case FramePipelineKind::Depth:
            out.pipeline = found->program->depth_pipeline;
            break;
        case FramePipelineKind::Opaque:
            out.pipeline = found->program->visible_pipeline;
            break;
        case FramePipelineKind::Shadow:
            out.pipeline = found->program->shadow_pipeline;
            break;
        default:
            return false;
    }
    if (out.pipeline.is_null()) {
        // The graph moves nothing: this pass is the frame's own.
        return false;
    }
    out.layout = frame.material_pipeline_layout_;
    out.material_set = found->descriptor_set;
    out.vertex_streams = kForwardPassStreamCount;
    return true;
}

void AuthoredFrame::record_opaque(const PassContext& context, void* user) noexcept {
    auto& frame = *static_cast<AuthoredFrame*>(user);
    // Reset here, before the pass opens its rendering scope: a reset is not allowed within one.
    frame.opaque_timer_.reset(*context.commands);
    frame.opaque_timer_.stamp(*context.commands, 0);
    frame.opaque_pass_.record(context, frame.opaque_pass_.user);
    frame.opaque_timer_.stamp(*context.commands, 1);
    frame.opaque_timer_.complete();
}

void AuthoredFrame::record_frame_begin(const PassContext& context, void* user) noexcept {
    const auto& timer = static_cast<AuthoredFrame*>(user)->frame_timer_;
    timer.reset(*context.commands);
    timer.stamp(*context.commands, 0);
}

void AuthoredFrame::record_frame_end(const PassContext& context, void* user) noexcept {
    auto& timer = static_cast<AuthoredFrame*>(user)->frame_timer_;
    timer.stamp(*context.commands, 1);
    timer.complete();
}

void AuthoredFrame::time_frames(bool timed) noexcept {
    frame_timer_.destroy();
    if (timed) {
        frame_timer_.create(*device_, "editor frame timestamps", 2, 0);
    }
}

f64 AuthoredFrame::frame_device_ms() const noexcept {
    return between_stamps(frame_timer_);
}

f64 AuthoredFrame::opaque_device_ms() const noexcept {
    return between_stamps(opaque_timer_);
}

void AuthoredFrame::readback(const PassContext& context, void* user) noexcept {
    const auto& read = *static_cast<const Readback*>(user);
    rhi::BufferTextureCopy region;
    region.texture_extent = rhi::Extent3D{read.width, read.height, 1};
    region.buffer_row_length = read.row_length;
    context.commands->copy_texture_to_buffer(context.executor->texture(read.output), read.buffer,
                                             Span<const rhi::BufferTextureCopy>(&region, 1));
}

void AuthoredFrame::record_motion_capture(Readback& motion) noexcept {
    if (motion.output == kInvalidResource || motion.buffer.is_null()) {
        return;
    }
    BufferRequest request;
    request.name = "editor motion capture";
    request.size = u64{motion.row_length} * motion.height * sizeof(u32);
    request.extra_usage = rhi::BufferUsage::TransferDestination;
    const ResourceId destination = graph_.import_buffer(request, motion.buffer);
    graph_.add_pass("editor motion capture", rhi::QueueKind::Graphics)
        .read(motion.output, rhi::Access::TransferRead)
        .write(destination, rhi::Access::TransferWrite)
        .record(&AuthoredFrame::readback, &motion);
    graph_.add_pass("editor motion capture host", rhi::QueueKind::Graphics)
        .read(destination, rhi::Access::HostRead)
        .side_effect();
}

Status AuthoredFrame::copy_motion_readback(const Readback& motion) noexcept {
    if (motion.output == kInvalidResource || motion.buffer.is_null()) {
        motion_texels_.clear();
        return ok();
    }
    if (Status resized = motion_texels_.resize(usize{motion.width} * motion.height); !resized) {
        return resized;
    }
    const void* mapped = device_->buffer_mapped_pointer(motion.buffer);
    if (mapped == nullptr) {
        return fail(ErrorCode::Internal, "authored frame: motion readback not mapped");
    }
    const auto* rows = static_cast<const u8*>(mapped);
    for (u32 row = 0; row < motion.height; ++row) {
        std::memcpy(motion_texels_.data() + (usize{row} * motion.width),
                    rows + (usize{row} * motion.row_length * sizeof(u32)),
                    usize{motion.width} * sizeof(u32));
    }
    return ok();
}

void AuthoredFrame::reflect_sections(usize row, Vec3 eye) noexcept {
    const auto& instance = instances_[row];
    if (instance.identity == kSkinnedIdentity || instance.character) {
        return;
    }
    const auto& mesh = *meshes_[instance.mesh];
    auto transform = current_models_[row].second;
    transform.columns[3].x -= eye.x;
    transform.columns[3].y -= eye.y;
    transform.columns[3].z -= eye.z;
    for (usize i = 0; i < instance.materials.size(); ++i) {
        const auto slot = instance.materials[i];
        Vec3 colour;
        const auto offset =
            (static_cast<usize>(slot) * kMaterialBlockBytes) + (material_offsets_[0] * sizeof(f32));
        std::memcpy(&colour, assembly_.materials().bytes().data() + offset, sizeof(Vec3));
        for (usize channel = 0; channel < 3; ++channel) {
            colour[channel] *= transforms_[row].tint[channel];
        }
        ReflectedSection section{transform, colour, mesh.first_index, mesh.index_count,
                                 mesh.vertex_offset};
        if (!mesh.data.sections.empty()) {
            section.first += mesh.data.sections[i].first_index;
            section.count = mesh.data.sections[i].index_count;
        }
        if (mesh.reference != kTerrainMesh) {
            ocean_->sections.push_back(section);
            continue;
        }
        for (u32 held = 0; held < index_.slot_count(); ++held) {
            const TerrainPatch* patch = patch_at(held);
            if (patch == nullptr || index_.entry(held).gpu_slot != row) {
                continue;
            }
            ReflectedSection part = section;
            part.first += patch->first_index;
            part.count = patch->index_count;
            part.offset += static_cast<i32>(patch->vertex_offset);
            ocean_->sections.push_back(part);
        }
    }
}

Status AuthoredFrame::update_ocean(const ser::World& world, Vec3 eye) noexcept {
    auto settings = water::read_ocean_authoring(world);
    if (!settings) {
        return make_unexpected(settings.error());
    }
    ocean_enabled_ = settings->has_value();
    if (!ocean_enabled_) {
        return ok();
    }
    if (!ocean_ || !ocean_->fits(assembly_.render_width(), assembly_.render_height())) {
        auto preview = std::make_unique<OceanPreview>(*allocator_, *device_);
        if (auto status = preview->initialize(assembly_.description()); !status) {
            return status;
        }
        ocean_ = std::move(preview);
    }
    auto& actor = **settings;
    if (world_wind_.settings().authored) {
        blow_over(world_wind_.settings(), actor.params);
    }
    ocean_->actor = actor;
    ocean_->own_wind = !world_wind_.settings().authored;
    sign_shading(actor.params.sea_level);
    // The world's wind is no edit of the sea: it comes up by itself.
    if (!world_wind_.settings().authored) {
        sign_shading(actor.params.wind_speed_mps);
        sign_shading(actor.params.wind_direction_degrees);
    }
    sign_shading(actor.params.choppiness);
    sign_shading(actor.params.fetch_km);
    sign_shading(actor.params.swell_height_metres);
    sign_shading(actor.params.swell_period_seconds);
    sign_shading(actor.params.swell_direction_degrees);
    sign_shading(actor.visual_ripples);
    sign_shading(actor.material);
    ocean_->sections.clear();
    ocean_->positions = positions_;
    ocean_->indices = indices_;
    for (usize row = 0; row < current_models_.size(); ++row) {
        reflect_sections(row, eye);
    }
    return ok();
}

Status AuthoredFrame::render(const ser::World& world, const first_light::Camera& camera,
                             bool editor_lighting, const vfx::SimulationWorld* preview,
                             std::optional<f32> time_seconds,
                             const vfx::SimulationWorld* scene_vfx) noexcept {
    if (!initialized_) {
        return fail(ErrorCode::Unavailable, "authored frame: not initialized");
    }
    if (time_seconds.has_value() && !std::isfinite(*time_seconds)) {
        return fail(ErrorCode::InvalidArgument, "authored frame: time must be finite");
    }
    if (Status status = resolve_meshes(world); !status) {
        return status;
    }
    exposure_.read(world);
    if (Status made = exposure_.prepare(kOutputFormat); !made) {
        return made;
    }
    bloom_.read(world);
    if (Status made = bloom_.prepare(pipelines_, width_, height_); !made) {
        return made;
    }
    const effects::DecalImages images{
        [](void* self, const AssetId& image) noexcept {
            const auto slot = static_cast<AuthoredFrame*>(self)->texture_slot(image);
            return slot ? *slot : rendering::pipeline::kNoMaterialTexture;
        },
        this};
    if (Status made = effects_.update(world, assembly_, pipelines_.material_sampler_description(),
                                      images, project_);
        !made) {
        return made;
    }
    bindings_.set_material_sampler(effects_.upscale().material_sampler());
    if (Status fitted = fit_global_illumination(); !fitted) {
        return fitted;
    }
    if (Status made = exposure_.grade(effects_.grade(), kOutputFormat); !made) {
        return made;
    }
    const Vec3 eye{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                   static_cast<f32>(camera.position[2])};
    field_camera_ =
        cy::world::WorldVec3d{camera.position[0], camera.position[1], camera.position[2]};
    const f32 seconds = time_seconds.value_or(
        std::chrono::duration<f32>(std::chrono::steady_clock::now() - time_origin_).count());
    world_wind_.step(read_wind(world), static_cast<f64>(seconds));
    if (wind_ != nullptr && !wind_field_fits()) {
        if (Status refreshed = ensure_wind_field(); !refreshed) {
            return refreshed;
        }
    }
    if (Status status = build_instances(world, eye, editor_lighting); !status) {
        return status;
    }
    note_effects_without_file(world);
    if (Status status =
            place_terrain(eye, terrain::pixels_per_radian(height_, field_of_view(camera)));
        !status) {
        return status;
    }
    const FoliageView looks = foliage_view(camera, seconds);
    const Mat4 terrain_stands = terrain_place_ ? terrain_place_->matrix : Mat4::identity();
    if (Status status = place_plants(looks, terrain_stands); !status) {
        return status;
    }
    update_terrain_ground(world);
    if (auto status = update_ocean(world, eye); !status) {
        return status;
    }
    read_waters(world, static_cast<f64>(seconds));
    if (Status entered = enter_water(world, camera, field_of_view(camera)); !entered) {
        return entered;
    }
    for (const render::LightDescription& light : lights_) {
        sign_shading(light.kind);
        sign_shading(light.transform.rotation.x);
        sign_shading(light.transform.rotation.y);
        sign_shading(light.transform.rotation.z);
        sign_shading(light.transform.rotation.w);
        sign_shading(light.transform.translation.x);
        sign_shading(light.transform.translation.y);
        sign_shading(light.transform.translation.z);
        sign_shading(light.color);
        sign_shading(light.intensity);
        sign_shading(light.range);
        sign_shading(light.inner_cone_radians);
        sign_shading(light.outer_cone_radians);
        sign_shading(light.casts_shadow);
        sign_shading(light.source_width);
        sign_shading(light.source_height);
        sign_shading(light.two_sided);
        sign_shading(light.stable_id);
    }
    const auto clouds = read_cloud_actor(world);
    if (clouds) {
        sign_shading(clouds->seed);
        sign_shading(clouds->cover);
        sign_shading(clouds->coverage);
        sign_shading(clouds->quality);
        sign_shading(clouds->self_shadow);
    }
    // The exposure itself is applied to the finished picture, history and all.
    if (exposure_.settings().authored) {
        sign_shading(exposure_.settings().sky_stops);
        sign_shading(studio_fill());
    }
    if (Status made = fog_.update(world, static_cast<f64>(seconds), world_wind_,
                                  assembly_.description().color_format, assembly_.temporal());
        !made) {
        return made;
    }
    if (Status lit = bounce_into_fog(); !lit) {
        return lit;
    }
    if (fog_.active()) {
        std::vector<f32> said;
        fog_.settings().append_to(said);
        sign_object(said.data(), said.size() * sizeof(f32));
    }
    if (const Span<const f32> said = effects_.said(); !said.empty()) {
        sign_object(said.data(), said.size() * sizeof(f32));
    }
    if (!wind_buffer_.is_null()) {
        const EnvironmentFieldSlot field{0, wind_buffer_};
        if (Status bound = bindings_.set_environment_fields({&field, 1}); !bound) {
            return bound;
        }
    }
    fit_sun(camera);
    if (Status room = sun_atlas_.make_room(sun_fit_.cascade_count); !room) {
        return room;
    }
    if (sun_softness_ > 0.0F) {
        const rhi::Extent3D maps = sun_atlas_.extent();
        if (Status room = sun_blocks_.make_room(*device_, maps.width, maps.height); !room) {
            return room;
        }
    }
    if (auto status = bind_scene_textures(); !status) {
        return status;
    }
    Expected<u32, Error> begun = device_->begin_frame();
    if (!begun) {
        return make_unexpected(begun.error());
    }
    Status bound_materials = bind_graph_variants(*begun);
    if (bound_materials) {
        bound_materials = place_models(*begun);
    }
    if (!bound_materials) {
        (void)device_->end_frame();
        return bound_materials;
    }
    if (terrain_layered_ && terrain_place_) {
        const Vec3 corner = point(terrain_place_->matrix, Vec3{});
        const Vec3 above{eye.x, eye.y - corner.y, eye.z};
        // The ocean shows the ground through it and tints it by depth itself, so the ground is only
        // wet beside it.
        const f32 water = ocean_enabled_
                              ? static_cast<f32>(ocean_->actor.params.sea_level) - corner.y
                              : rendering::layered::kNoWater;
        terrain_ground_->place(*begun,
                               rendering::layered::eye_from_corner(
                                   above, static_cast<f64>(corner.x), static_cast<f64>(corner.z)),
                               water);
    }
    recorder_.clear_extensions();
    if (Status prepared = plants_->prepare(*begun, looks, terrain_stands, recorder_); !prepared) {
        (void)device_->end_frame();
        return prepared;
    }
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    if (Status prepared = prepare_vfx(preview, scene_vfx, eye); !prepared) {
        (void)device_->end_frame();
        return prepared;
    }
#else
    (void)preview;
    (void)scene_vfx;
#endif
    const auto started = std::chrono::steady_clock::now();
    Status result = capture(*begun, world, camera, editor_lighting, time_seconds);
    Status ended = device_->end_frame();
    last_frame_ms_ =
        std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - started).count();
    lamp_shadows_.ended(result.has_value() && ended.has_value());
    if (!result) {
        return result;
    }
    if (!ended) {
        return ended;
    }
    previous_models_ = current_models_;
    previous_eye_ = eye;
    history_.drawn();
    return ok();
}

#if defined(CY_EDITOR_WINDOW_HAS_VFX)
Status AuthoredFrame::prepare_vfx(const vfx::SimulationWorld* preview,
                                  const vfx::SimulationWorld* scene_vfx, Vec3 eye) noexcept {
    vfx_renderer_.reset_report();
    vfx_drawn_ = false;
    if (preview == nullptr && scene_vfx == nullptr) {
        return ok();
    }
    vfx_records_.clear();
    vfx_published_ = {};
    if (scene_vfx != nullptr) {
        if (Status published =
                vfx::publish_sprites(*scene_vfx, eye, kVfxCapacity, vfx_records_, vfx_published_,
                                     {hidden_.data(), hidden_.size()});
            !published) {
            return published;
        }
    }
    if (preview != nullptr) {
        Array<rendering::particles::ParticleInstance> preview_records(*allocator_);
        vfx::PublishReport preview_report;
        const u32 remaining = kVfxCapacity - static_cast<u32>(vfx_records_.size());
        if (Status published =
                vfx::publish_sprites(*preview, eye, remaining, preview_records, preview_report);
            !published) {
            return published;
        }
        if (Status appended = vfx_records_.append(preview_records.span()); !appended) {
            return appended;
        }
        vfx_published_.particles += preview_report.particles;
        vfx_published_.emitters += preview_report.emitters;
        vfx_published_.dropped += preview_report.dropped;
    }
    vfx_drawn_ = true;
    return recorder_.add_extension(vfx_renderer_.extension());
}

Status AuthoredFrame::upload_vfx(u32 slot) noexcept {
    if (!vfx_drawn_) {
        return ok();
    }
    if (in_water_) {
        sink_particles(*in_water_, vfx_records_.span());
    }
    return vfx_renderer_.upload(slot, vfx_records_.span());
}
#endif

Status AuthoredFrame::publish(const first_light::Camera& camera,
                              Array<render::GpuInstance>& instances,
                              Array<render::DrawItem>& draws) const noexcept {
    instances.clear();
    draws.clear();
    const Vec3 eye{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                   static_cast<f32>(camera.position[2])};
    for (const Instance& visible : instances_) {
        const Vec3 centre = (visible.bounds.min + visible.bounds.max) * 0.5F - eye;
        render::GpuInstance record;
        record.bounds_center[0] = centre.x;
        record.bounds_center[1] = centre.y;
        record.bounds_center[2] = centre.z;
        record.bounds_radius = radius_of(visible.bounds);
        record.set_stable_id(visible.identity);
        record.flags = render::kInstanceActive |
                       (visible.casts_shadow ? render::kInstanceCastsShadow : 0U) |
                       (visible.receives_shadow ? render::kInstanceReceivesShadow : 0U);
        record.layer_mask = 0xFFFF'FFFFU;
        const u32 slot = static_cast<u32>(instances.size());
        if (Status status = instances.push_back(record); !status) {
            return status;
        }
        render::DrawKeyInputs key;
        key.layer = seen_through(visible.materials) ? render::SortLayer::Transparent
                                                    : render::SortLayer::Opaque;
        key.view_depth = length(centre);
        render::DrawItem item;
        item.key = render::make_sort_key(key);
        item.stable_id = visible.identity;
        item.instance_slot = slot;
        if (Status status = draws.push_back(item); !status) {
            return status;
        }
    }
    render::sort_draws(draws.span());
    return ok();
}

bool AuthoredFrame::pivot_for(u64 identity, Vec3& pivot) const noexcept {
    for (const StandingNode& node : standing_) {
        if (node.identity == identity) {
            pivot = node.stands.origin;
            return true;
        }
    }
    return false;
}

void AuthoredFrame::gizmo_objects(Span<const u64> identities,
                                  std::vector<render::GizmoObject>& out) const {
    out.clear();
    std::unordered_map<u64, usize> wanted;
    for (usize index = 0; index < identities.size(); ++index) {
        wanted.emplace(identities[index], index);
    }
    std::vector<const StandingNode*> found(identities.size(), nullptr);
    bool any_placed = false;
    for (const StandingNode& node : standing_) {
        if (const auto at = wanted.find(node.identity); at != wanted.end()) {
            found[at->second] = &node;
            any_placed |= node.placed;
        }
    }
    for (const StandingNode* node : found) {
        if (node != nullptr && (node->placed || !any_placed)) {
            out.push_back(node->stands);
        }
    }
}

bool AuthoredFrame::previous_material_transform(u64 identity,
                                                InstanceTransform& out) const noexcept {
    const auto placed = std::ranges::find_if(
        instances_, [identity](const Instance& instance) { return instance.identity == identity; });
    if (placed == instances_.end()) {
        return false;
    }
    for (u32 slot : placed->materials) {
        const MaterialVariant* variant = variant_of(slot);
        if (variant == nullptr) {
            continue;
        }
        const void* mapped = device_->buffer_mapped_pointer(variant->previous_transform);
        if (mapped == nullptr) {
            return false;
        }
        out = InstanceTransform{};
        const auto* rows = static_cast<const u8*>(mapped);
        std::memcpy(out.row0, rows, sizeof(out.row0));
        std::memcpy(out.row1, rows + sizeof(Vec4), sizeof(out.row1));
        std::memcpy(out.row2, rows + (2U * sizeof(Vec4)), sizeof(out.row2));
        return true;
    }
    return false;
}

bool AuthoredFrame::scene_camera(const ser::World& world, u64 identity,
                                 first_light::Camera& camera) noexcept {
    for (const ser::WorldNode& node : world.nodes()) {
        const ser::WorldValue* enabled = field_value(world, node, "Camera", "enabled");
        const ser::WorldValue* fov = field_value(world, node, "Camera", "projection.fov_y");
        if (!node.live || fov == nullptr || fov->kind != ser::WorldValueKind::Float ||
            (enabled != nullptr && enabled->kind == ser::WorldValueKind::Bool &&
             enabled->integer == 0) ||
            (identity != 0 && identity != node.identity)) {
            continue;
        }
        Transform stands;
        (void)ser::world_transform_of(world, node, stands);
        const Mat4 matrix = stands.to_matrix();
        const Vec3 origin = point(matrix, Vec3{});
        const Vec3 forward = normalize(point(matrix, Vec3{0.0F, 0.0F, -1.0F}) - origin);
        const Vec3 up = normalize(point(matrix, Vec3{0.0F, 1.0F, 0.0F}) - origin);
        camera.position[0] = static_cast<f64>(origin.x);
        camera.position[1] = static_cast<f64>(origin.y);
        camera.position[2] = static_cast<f64>(origin.z);
        camera.forward = forward;
        camera.up = up;
        camera.fov_y_radians = fov->lanes[0];
        const ser::WorldValue* near = field_value(world, node, "Camera", "projection.near");
        camera.near_plane =
            near != nullptr && near->kind == ser::WorldValueKind::Float ? near->lanes[0] : 0.1F;
        return true;
    }
    return false;
}

first_light::Camera AuthoredFrame::framing(const first_light::Camera& fallback) const noexcept {
    if (instances_.empty()) {
        return fallback;
    }
    Aabb bounds = Aabb::empty();
    for (const Instance& visible : instances_) {
        bounds.min = Vec3{std::min(bounds.min.x, visible.bounds.min.x),
                          std::min(bounds.min.y, visible.bounds.min.y),
                          std::min(bounds.min.z, visible.bounds.min.z)};
        bounds.max = Vec3{std::max(bounds.max.x, visible.bounds.max.x),
                          std::max(bounds.max.y, visible.bounds.max.y),
                          std::max(bounds.max.z, visible.bounds.max.z)};
    }
    const Vec3 centre = (bounds.min + bounds.max) * 0.5F;
    const Vec3 size = bounds.max - bounds.min;
    const f32 extent = std::max({size.x, size.y, size.z, 1.0F});
    const f32 distance = (extent * 1.1F) + 1.0F;
    first_light::Camera camera = fallback;
    camera.position[0] = static_cast<f64>(centre.x + (distance * 0.65F));
    camera.position[1] = static_cast<f64>(centre.y + (distance * 0.55F));
    camera.position[2] = static_cast<f64>(centre.z + (distance * 0.65F));
    camera.forward = normalize(centre - Vec3{static_cast<f32>(camera.position[0]),
                                             static_cast<f32>(camera.position[1]),
                                             static_cast<f32>(camera.position[2])});
    return camera;
}

Status AuthoredFrame::declare_skinning() noexcept {
    skinned_reads_.clear();
    if (skinned_ != nullptr && skinned_->visible) {
        if (Status status = skinned_->scene.declare(graph_, ++skinned_->frame); !status) {
            return status;
        }
        const Span<const ResourceId> reads = skinned_->scene.vertex_reads();
        skinned_reads_.assign(reads.begin(), reads.end());
    }
    if (Status status = characters_->declare(graph_); !status) {
        return status;
    }
    const Span<const ResourceId> reads = characters_->reads();
    skinned_reads_.insert(skinned_reads_.end(), reads.begin(), reads.end());
    return ok();
}

Status AuthoredFrame::capture(u32 slot, const ser::World& world, const first_light::Camera& camera,
                              bool editor_lighting, std::optional<f32> time_seconds) noexcept {
    graph_.reset();
    if (frame_timer_.created()) {
        frame_timer_.advance();
        graph_.add_pass("frame timer begin", rhi::QueueKind::Graphics)
            .side_effect()
            .record(&AuthoredFrame::record_frame_begin, this);
    }
    const Vec3 eye{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                   static_cast<f32>(camera.position[2])};
    const Vec3 forward = camera.forward;
    const Mat4 view_matrix = look_at(eye, eye + forward, camera.up);
    const Mat4 relative_view = look_at(Vec3{}, forward, camera.up);
    const f32 fov = field_of_view(camera);
    const f32 near_plane = camera.near_plane > 0.0F ? camera.near_plane : 0.1F;
    const Mat4 projection = perspective_reversed_z(
        fov, static_cast<f32>(width_) / static_cast<f32>(height_), near_plane, 10000.0F);
    AssemblyView view;
    view.fov_y_radians = fov;
    view.view = view_matrix;
    view.projection = projection;
    view.cull.frustum = Frustum::from_view_projection(projection * view_matrix);
    view.cull.camera_position = eye;
    view.cull.camera_forward = forward;
    view.cull.fov_y_radians = view.fov_y_radians;
    view.lights = lights_.span();
    view.sun_direction = Vec3{0.28F, 0.82F, 0.50F};
    view.atmosphere.stellar_illuminance *= exposure_.settings().sky_scale();
    const bool cut_surfaces = history_.settle({view_identity_, eye, forward});
    view.cut = history_.cuts_world();
    // A frame drawn small is all it has without a history, and the upscaler finds for itself what
    // of its own is another surface or lit another way.
    view.cut_surfaces = effects_.upscale().active() ? view.cut : cut_surfaces;
    TextureRequest output;
    output.name = "editor authored output";
    output.format = kOutputFormat;
    output.width = width_;
    output.height = height_;
    output.extra_usage = rhi::TextureUsage::TransferSource;
    view.output = graph_.import_texture(output, output_, rhi::ImageUse::Undefined);
    const u32 shadow_light = sun_light_;
    if (shadow_light < lights_.size()) {
        const SunShadowTargets targets = sun_atlas_.import_into(graph_);
        view.shadow_color = targets.color;
        view.shadow_depth = targets.depth;
    }
    // The GI's and the lightmaps' views are colours with a meaning, and no light of the scene's.
    const bool shows_light =
        gi_mode_ == render::DebugViewMode::Off && gi_device_mode_ == render::DebugViewMode::Off;
    bloom_.attach(assembly_, recorder_, graph_, view, exposure_.stops_in_force(), shows_light);
    // The glow has motion vectors to follow however fast the camera turns.
    bloom_.follow(!history_.cuts_world());
    if (Status attached =
            effects_.attach(assembly_, graph_, view, effect_view(projection, relative_view));
        !attached) {
        return attached;
    }
    recorder_.set_black_background(exposure_.settings().authored);
    recorder_.set_shadow_targets(view.shadow_color, view.shadow_depth, kSunWorldTile);
    recorder_.set_sun_atlas(sun_atlas_.grown(), sun_fit_.cascade_count);
    if (Status status = recorder_.bind(assembly_); !status) {
        return status;
    }
    // THE SKINNING PASS BEFORE THE FRAME'S, so every pass that draws the preview reads vertices the
    // graph has ordered after it. Nothing is declared without a visible preview, which leaves the
    // frame what it was.
    if (Status status = declare_skinning(); !status) {
        return status;
    }
    FrameSinks sinks = recorder_.sinks();
    if (ocean_enabled_) {
        ocean_->attach(sinks);
    }
    if (Status status = attach_waters(view.cull.frustum, eye, sinks); !status) {
        return status;
    }
    sinks.surfaces = &AuthoredFrame::surfaces;
    sinks.surfaces_user = this;
    for (const FramePassKind kind : {FramePassKind::DepthPrepass, FramePassKind::Shadow,
                                     FramePassKind::Opaque, FramePassKind::Transparent}) {
        sinks.passes[static_cast<usize>(kind)].vertex_reads = {skinned_reads_.data(),
                                                               skinned_reads_.size()};
    }
    FramePassCallback& shadow_pass = sinks.passes[static_cast<usize>(FramePassKind::Shadow)];
    shadow_pass = sun_atlas_.timed(shadow_pass);
    if (Status status = plants_->declare(graph_); !status) {
        return status;
    }
    const Span<const FrameResourceRead> grass_reads = plants_->reads();
    sinks.passes[static_cast<usize>(FramePassKind::DepthPrepass)].reads = grass_reads;
    ShadowCullView spot_casters[kMaxSpotShadows];
    const ResourceId lamp_shadows =
        lamp_shadows_.active()
            ? attach_lamp_shadows(world, view, time_seconds.value_or(previous_frame_time_))
            : attach_spot_shadows(world, view, spot_casters);
    lamp_views_ = view.spot_shadow_casters;
    // The shadow maps, the GI's view and the grass's two buffers.
    FrameResourceRead opaque_reads[7];
    usize opaque_read_count = 0;
    for (const FrameResourceRead& read : grass_reads) {
        opaque_reads[opaque_read_count++] = read;
    }
    if (shadow_light < lights_.size()) {
        opaque_reads[opaque_read_count++] =
            FrameResourceRead{view.shadow_color, rhi::Access::FragmentSampledRead};
        if (sun_softness_ > 0.0F) {
            opaque_reads[opaque_read_count++] = FrameResourceRead{sun_blocks_.import_into(graph_),
                                                                  rhi::Access::FragmentSampledRead};
            sinks.shadow_drawn = {&AuthoredFrame::sun_drawn, this};
        }
    }
    if (lamp_shadows != kInvalidResource) {
        opaque_reads[opaque_read_count++] =
            FrameResourceRead{lamp_shadows, rhi::Access::FragmentSampledRead};
        if (lamp_shadows_.active()) {
            opaque_reads[opaque_read_count++] =
                FrameResourceRead{lamp_shadows_.blocks(), rhi::Access::FragmentSampledRead};
        }
    }
    const bool gi_attached = assembly_.description().global_illumination;
    if (gi_attached) {
        // THE DEVICE GI: the caches the system's update left, synced and resolved for this view.
        rendering::gi_gpu::GpuGiFrameView gi_view;
        gi_view.eye = eye;
        gi_view.world_to_clip = projection * view_matrix;
        gi_view.projection = projection;
        gi_view.relative_to_view = relative_view;
        rendering::gi_gpu::GpuGiFrameTargets targets;
        if (Status prepared = gi_frame_->prepare(graph_, gi_view, gi_frame_index_, targets);
            !prepared) {
            return prepared;
        }
        view.screen_space_gi = targets.diffuse;
        view.screen_space_gi_specular = targets.specular;
        sinks.screen_space_gi = gi_frame_->stage();
        if (targets.debug_view != kInvalidResource) {
            opaque_reads[opaque_read_count++] =
                FrameResourceRead{targets.debug_view, rhi::Access::FragmentSampledRead};
        }
    }
    const OverlayView seen{
        projection, relative_view, eye,
        time_seconds.value_or(
            std::chrono::duration<f32>(std::chrono::steady_clock::now() - time_origin_).count())};
    for (FrameOverlay* overlay : overlays_) {
        if (Status looked = overlay->look(seen); !looked) {
            return looked;
        }
        if (Status declared =
                overlay->declare(recorder_, {skinned_reads_.data(), skinned_reads_.size()}, sinks);
            !declared) {
            return declared;
        }
    }
    assembly_.set_selection_outlines(sinks.selection_outlines.declare != nullptr);
    assembly_.set_fog_of_war(sinks.fog_of_war.declare != nullptr);
    if (opaque_read_count != 0) {
        sinks.passes[static_cast<usize>(FramePassKind::Opaque)].reads =
            Span<const FrameResourceRead>(opaque_reads, opaque_read_count);
    }
    FramePassCallback& opaque = sinks.passes[static_cast<usize>(FramePassKind::Opaque)];
    if (opaque_timer_.created() && opaque.record != nullptr) {
        opaque_timer_.advance();
        opaque_pass_ = opaque;
        opaque.record = &AuthoredFrame::record_opaque;
        opaque.user = this;
    }
    drawn_sky_ = Vec3{};
    if (const auto clouds = read_cloud_actor(world);
        clouds && sky::CloudDensityPass::supported(*device_)) {
        if (cloud_preview_ == nullptr) {
            cloud_preview_ = std::unique_ptr<CloudPreview>(new (std::nothrow)
                                                               CloudPreview(*allocator_, *device_));
            if (cloud_preview_ == nullptr) {
                return fail(ErrorCode::OutOfMemory, "cannot allocate authored clouds");
            }
        }
        Vec3 to_sun = view.sun_direction;
        for (const auto& light : lights_) {
            if (light.kind == render::LightKind::Directional) {
                const Mat4 transform = light.transform.to_matrix();
                to_sun = light.transform.translation - point(transform, Vec3{0, 0, -1});
                break;
            }
        }
        const f32 seconds = time_seconds.value_or(
            std::chrono::duration<f32>(std::chrono::steady_clock::now() - time_origin_).count());
        cloud_preview_->noise_turn = effects_.upscale().noise_turn();
        if (Status prepared =
                cloud_preview_->prepare(*clouds, graph_, assembly_, camera, seconds, world_wind_,
                                        fov, to_sun, exposure_.settings().sky_scale());
            !prepared) {
            cloud_preview_.reset();
            return prepared;
        }
        auto& sky_pass = sinks.passes[static_cast<usize>(FramePassKind::Sky)];
        sky_pass = FramePassCallback{&CloudPreview::record, cloud_preview_.get(), {}};
        sky_pass.reads = Span<const FrameResourceRead>(&cloud_preview_->read, 1);
        drawn_sky_ = CloudPreview::mean_radiance(*clouds, exposure_.settings().sky_scale());
        CloudPreview::gradient(*clouds, exposure_.settings().sky_scale(), drawn_zenith_,
                               drawn_horizon_);
    }
    // After whatever draws the sky, which the fog stands in front of.
    if (fog_.active()) {
        if (Status attached = attach_fog(relative_view, fov, eye, shadow_light, lamp_shadows,
                                         editor_lighting, view, sinks);
            !attached) {
            return attached;
        }
    }
    surround_waters(fog_.active() ? view.volumetric_fog : kInvalidResource, view.shadow_color);
    // A hill or a wall outside the picture still throws its shadow into it.
    ShadowCullView casters;
    ShadowCullView cascade_casters[kMaxSunCascades];
    if (sun_shadows_) {
        casters = sun_world_casters(sun_fit_, view.cull.frustum);
        view.shadow_casters = &casters;
        const SunShadowReader reader = sun_reader(eye, fov);
        for (u32 index = 0; index < sun_fit_.cascade_count; ++index) {
            cascade_casters[index] = sun_cascade_casters(sun_fit_, index, view.cull.frustum);
        }
        for (u32 index = 0; index <= sun_fit_.cascade_count && !cast_everything_; ++index) {
            const bool world_map = index == sun_fit_.cascade_count;
            leave_out_unseen(world_map ? casters : cascade_casters[index], sun_fit_, index, reader);
        }
        view.sun_cascade_casters = {cascade_casters, sun_fit_.cascade_count};
    }
    exposure_.attach(graph_, shows_light,
                     sinks.passes[static_cast<usize>(FramePassKind::PostProcess)]);
    bloom_.time(sinks.passes[static_cast<usize>(FramePassKind::Bloom)]);
    effects_.declare(sinks, exposure_.stops_in_force());
    attach_glass(sinks);
    AssemblyReport report;
    if (Status status = assembly_.assemble(index_, view, sinks, graph_, report); !status) {
        return status;
    }
    history_dropped_ = report.temporal_invalidated;
    count_terrain();
    light_grass_as_terrain();
    GlobalsData globals;
    const auto now = std::chrono::steady_clock::now();
    globals.time_seconds =
        time_seconds.value_or(std::chrono::duration<f32>(now - time_origin_).count());
    // Vertex motion reconstructs the prior animation sample from this exact elapsed time.
    // Clamping it makes the depth pass disagree with the previous visible frame after a slow
    // frame or an explicit editor time step.
    globals.delta_seconds = has_frame_time_ ? globals.time_seconds - previous_frame_time_ : 0.0F;
    previous_frame_time_ = globals.time_seconds;
    has_frame_time_ = true;
    globals.exposure_stops = exposure_.settings().stops();
    if (Status metered =
            exposure_.meter(graph_, assembly_.resources(), width_, height_,
                            {view_identity_, eye, globals.time_seconds}, dither_steps());
        !metered) {
        return metered;
    }
    FrameUpload data = upload_for(assembly_, report, projection * relative_view, relative_view,
                                  transforms_.span(), globals, material_offsets_);
    data.instance_ids = row_identities_.span();
    apply_lighting(data, editor_lighting, gi_attached);
    if (Status settled = effects_.settle(data.view); !settled) {
        return settled;
    }
    surround_glass(editor_lighting);
    if (ocean_enabled_) {
        if (auto status = ocean_->prepare(data, assembly_.sky(), lights_.span(), field_camera_);
            !status) {
            return status;
        }
    }
    if (Status status = prepare_waters(data, forward, editor_lighting); !status) {
        return status;
    }
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    if (Status status = upload_vfx(slot); !status) {
        return status;
    }
#endif
    if (Status status = bindings_.upload(slot, data); !status) {
        return status;
    }
    if (Status lit = light_fog(shadow_light, editor_lighting); !lit) {
        return lit;
    }
    return execute_capture(report);
}

void AuthoredFrame::fit_sun(const first_light::Camera& camera) noexcept {
    const auto* const casting =
        std::ranges::find_if(lights_, [](const render::LightDescription& light) {
            return light.kind == render::LightKind::Directional && light.casts_shadow;
        });
    sun_light_ = static_cast<u32>(casting - lights_.begin());
    sun_shadows_ = sun_light_ < lights_.size() && !instances_.empty();
    sun_fit_ = {};
    sun_softness_ = sun_shadows_ ? sun_softness(lights_[sun_light_]) : 0.0F;
    if (!sun_shadows_) {
        return;
    }
    CascadeCamera seen;
    seen.position = Vec3{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                         static_cast<f32>(camera.position[2])};
    seen.forward = camera.forward;
    seen.fov_y_radians = field_of_view(camera);
    seen.aspect = static_cast<f32>(width_) / static_cast<f32>(height_);
    const f32 near_plane = camera.near_plane > 0.0F ? camera.near_plane : 0.1F;
    const Frustum view = Frustum::from_view_projection(
        perspective_reversed_z(seen.fov_y_radians, seen.aspect, near_plane, 10000.0F) *
        look_at(seen.position, seen.position + seen.forward, camera.up));
    SunShadowScene scene;
    scene.body = Aabb::empty();
    for (const Instance& instance : instances_) {
        scene.body = merge(scene.body, instance.bounds);
        if (view.intersects(instance.bounds)) {
            const Vec3 farthest =
                cwise_max(seen.position - instance.bounds.min, instance.bounds.max - seen.position);
            scene.farthest_seen = std::max(scene.farthest_seen, length(farthest));
        }
    }
    // The tops of the trees are not what a camera over them looks at: with them in the box it would
    // spend a rung on the air between them.
    scene.bounds = merge(scene.body, plants_->bounds());
    sun_floor_ = scene.bounds.min.y;
    const Quat turned = lights_[sun_light_].transform.rotation;
    sun_fit_ = fit_sun_shadows(sun_cascade_settings(sun_softness_ > 0.0F), seen,
                               turned * Vec3{0.0F, 0.0F, -1.0F}, scene);
    for (u32 index = 0; index < sun_fit_.cascade_count; ++index) {
        sun_clips_[index] = sun_cascade_clip(sun_fit_.cascades[index], sun_fit_.relative_to_clip);
    }
}

rendering::pipeline::SunShadowReader AuthoredFrame::sun_reader(Vec3 eye, f32 fov) const noexcept {
    SunShadowReader reader;
    reader.eye = eye;
    // Of the finished picture, whatever it is drawn at.
    reader.pixels_per_radian = static_cast<f32>(height_) * 0.5F / std::tan(fov * 0.5F);
    reader.blend = sun_cascade_settings().blend;
    reader.soft = sun_softness_ > 0.0F;
    // An ocean may lie below everything there is.
    reader.floor = ocean_enabled_ ? -std::numeric_limits<f32>::infinity() : sun_floor_;
    return reader;
}

void AuthoredFrame::note_effects_without_file(const ser::World& world) {
    const Span<const ser::WorldNode> nodes = world.nodes().span();
    const effects::AuthoredGrade& grade = effects_.grade();
    if (const auto node =
            std::ranges::find(nodes, grade.settings().identity, &ser::WorldNode::identity);
        grade.problem() != nullptr && node != nodes.end()) {
        material_problems_.push_back(MaterialProblem{node->identity,
                                                     std::string(world.text(node->name)),
                                                     grade.settings().look, grade.problem()});
    }
    for (const u64 identity : effects_.decals().without_image()) {
        const auto node = std::ranges::find(nodes, identity, &ser::WorldNode::identity);
        if (node != nodes.end()) {
            material_problems_.push_back(
                MaterialProblem{identity, std::string(world.text(node->name)),
                                field_reference(world, *node, "Decal", "image"),
                                "the image of the decal is not an imported texture, or cannot be "
                                "read, or the texture table is full: import and assign it again"});
        }
    }
}

effects::EffectView AuthoredFrame::effect_view(const Mat4& projection,
                                               const Mat4& relative_view) const noexcept {
    effects::EffectView seen;
    seen.projection = projection;
    seen.eye = Vec3{static_cast<f32>(field_camera_.x), static_cast<f32>(field_camera_.y),
                    static_cast<f32>(field_camera_.z)};
    seen.relative_to_view = relative_view;
    seen.sun_shadows = sun_shadows_;
    if (sun_shadows_) {
        seen.to_sun = lights_[sun_light_].transform.rotation * Vec3{0.0F, 0.0F, 1.0F};
    }
    if (gi_lights_surfaces()) {
        seen.gi_cell = gi_system_->field().voxel_size();
    }
    return seen;
}

void AuthoredFrame::sun_drawn(rendering::RenderGraph& graph, ResourceId maps, void* user) noexcept {
    auto& self = *static_cast<AuthoredFrame*>(user);
    u32 count = 0;
    self.sun_tiles_[count++] = sun_world_tile(self.sun_atlas_.grown());
    for (u32 index = 0; index < self.sun_fit_.cascade_count; ++index) {
        self.sun_tiles_[count++] = sun_cascade_tile(index);
    }
    self.sun_blocks_.declare(graph, maps, {self.sun_tiles_, count});
}

fog::FogShadow AuthoredFrame::fog_shadow() const noexcept {
    // The map is written and read in this frame, and only when something is there to draw into it.
    fog::FogShadow shadow;
    shadow.enabled = sun_shadows_;
    if (!shadow.enabled) {
        return shadow;
    }
    shadow.relative_to_uv = fog::shadow_uv_rows(sun_fit_.relative_to_clip, true);
    shadow.bias = kShadowBias;
    shadow.extent = kSunWorldTile;
    const rhi::Rect2D world = sun_world_tile(sun_atlas_.grown());
    shadow.x = static_cast<u32>(world.x);
    shadow.y = static_cast<u32>(world.y);
    shadow.cascade_count = sun_fit_.cascade_count;
    shadow.cascade_extent = kSunCascadeTile;
    shadow.cascade_blend = sun_cascade_settings().blend;
    shadow.last_strength = sun_fit_.last_strength;
    static_assert(fog::kMaxFogShadowCascades == kMaxSunCascades);
    for (u32 index = 0; index < sun_fit_.cascade_count; ++index) {
        const SunCascade& cascade = sun_fit_.cascades[index];
        const rhi::Rect2D tile = sun_cascade_tile(index);
        fog::FogShadowCascade& out = shadow.cascades[index];
        out.scale = cascade.scale;
        out.offset_u = (1.0F - cascade.scale + cascade.offset_x) * 0.5F;
        out.offset_v = (1.0F - cascade.scale - cascade.offset_y) * 0.5F;
        out.reach = cascade.reach;
        out.x = static_cast<u32>(tile.x);
        out.y = static_cast<u32>(tile.y);
    }
    return shadow;
}

fog::FogLight AuthoredFrame::fog_light(u32 shadow_light, bool editor_lighting) const noexcept {
    fog::FogLight light;
    light.ambient_radiance = drawn_sky_ != Vec3{} ? drawn_sky_ : ambient_radiance(editor_lighting);
    // The sun whose shadows there are, or the first one.
    usize sun = shadow_light;
    for (usize index = 0; sun >= lights_.size() && index < lights_.size(); ++index) {
        if (lights_[index].kind == render::LightKind::Directional) {
            sun = index;
        }
    }
    if (sun < lights_.size()) {
        const render::LightDescription& shining = lights_[sun];
        light.to_sun = shining.transform.rotation * Vec3{0.0F, 0.0F, 1.0F};
        light.sun_illuminance =
            Vec3{shining.color[0], shining.color[1], shining.color[2]} * shining.intensity;
    }
    return light;
}

bool AuthoredFrame::reads_spot_atlas() noexcept {
    lamp_shadows_.follow(*device_, lights_.span());
    if (lamp_shadows_.active()) {
        return true;
    }
    const bool casts = std::ranges::any_of(lights_, [](const render::LightDescription& light) {
        return light.kind == render::LightKind::Spot && light.casts_shadow;
    });
    // Without its maps a frame is lit through what stands in the way, and is still a frame.
    return casts && (spot_atlas_.created() || spot_atlas_.create(*device_));
}

ResourceId AuthoredFrame::attach_spot_shadows(const ser::World& world, AssemblyView& view,
                                              Span<ShadowCullView> casters) noexcept {
    spot_shadow_count_ = 0;
    if (!spot_atlas_.created() || instances_.empty()) {
        return kInvalidResource;
    }
    const u32 count = choose_spot_shadows(lights_.span(), view.cull.camera_position,
                                          view.cull.frustum, spot_shadows_);
    if (count == 0U) {
        return kInvalidResource;
    }
    for (u32 index = 0; index < count; ++index) {
        casters[index] = spot_shadow_casters(spot_shadows_[index]);
    }
    view.spot_shadow_casters = {casters.data(), count};
    spot_shadow_count_ = count;
    if (count == kMaxSpotShadows) {
        note_unshadowed_spots(world, view.cull.frustum);
    }
    return spot_atlas_.declare(graph_, recorder_, count,
                               {skinned_reads_.data(), skinned_reads_.size()});
}

void AuthoredFrame::note_unshadowed_spots(const ser::World& world, const Frustum& view) noexcept {
    Array<u32> without(*allocator_);
    if (!spots_without_map(lights_.span(), view, {spot_shadows_, spot_shadow_count_}, without)) {
        return;  // Out of memory for a list of names; the frame goes on.
    }
    name_unshadowed(world, without.span(), false);
}

void AuthoredFrame::name_unshadowed(const ser::World& world, Span<const u32> lights,
                                    bool lamps) noexcept {
    for (const u32 light : lights) {
        const u64 identity = lights_[light].stable_id;
        if (std::ranges::find(unshadowed_spots_, identity, &UnshadowedSpot::identity) !=
            unshadowed_spots_.end()) {
            continue;
        }
        const auto nodes = world.nodes().span();
        const auto node = std::ranges::find(nodes, identity, &ser::WorldNode::identity);
        unshadowed_spots_.push_back(
            {identity, node == nodes.end() ? std::string() : std::string(world.text(node->name)),
             lamps});
    }
}

Caster AuthoredFrame::caster_of(const SpatialEntry& entry, u32 slot) const noexcept {
    Caster caster;
    caster.key = entry.stable_id;
    caster.bounds = entry.bounds;
    caster.content = hash_bytes(&entry.bounds, sizeof(entry.bounds), 1U);
    if (plants_->owns(entry.gpu_slot)) {
        caster.restless = true;
        return caster;
    }
    const auto add = [&caster](u64 part) { caster.content = hash_combine(caster.content, part); };
    const Instance& placed = instances_[entry.gpu_slot];
    const Mat4& matrix = current_models_[entry.gpu_slot].second;
    add(hash_bytes(&matrix, sizeof(matrix), 1U));
    // By what was loaded and not by the row it is in: an import and a sculpted tile are written
    // over what was there.
    add(meshes_[placed.mesh]->revision);
    add(imports_taken_);
    for (const u32 material : placed.materials) {
        add(material);
        const MaterialVariant* variant = variant_of(material);
        if (variant != nullptr && variant->program) {
            add(reinterpret_cast<uintptr_t>(variant->program.get()));
            // Only a graph that moves its vertices has a shadow pipeline of its own.
            caster.restless = caster.restless || !variant->program->shadow_pipeline.is_null();
        }
    }
    if (const TerrainPatch* patch = patch_at(slot); patch != nullptr) {
        caster.key = hash_combine(caster.key, patch->first_index);
        add(patch->index_count);
        add(patch->revision);
    }
    if ((entry.flags & kSpatialSkinned) != 0U) {
        // Its vertices are this frame's own.
        add(bindings_.uploads());
    }
    return caster;
}

Status AuthoredFrame::watch_casters() noexcept {
    lamp_shadows_.begin();
    const Span<const SpatialEntry> entries = index_.entries();
    for (u32 slot = 0; slot < entries.size(); ++slot) {
        if ((entries[slot].flags & kSpatialCastsShadow) == 0U) {
            continue;
        }
        if (Status watched = lamp_shadows_.watch(caster_of(entries[slot], slot)); !watched) {
            return watched;
        }
    }
    return ok();
}

ResourceId AuthoredFrame::attach_lamp_shadows(const ser::World& world, AssemblyView& view,
                                              f32 seconds) noexcept {
    spot_shadow_count_ = instances_.empty()
                             ? 0U
                             : choose_spot_shadows(lights_.span(), view.cull.camera_position,
                                                   view.cull.frustum, spot_shadows_);
    if (spot_shadow_count_ == kMaxSpotShadows) {
        note_unshadowed_spots(world, view.cull.frustum);
    }
    ShadowMoment moment;
    moment.eye = view.cull.camera_position;
    moment.view = view.cull.frustum;
    const f32 passed = lamp_clock_.step({view_identity_, moment.eye, seconds});
    moment.cut = passed >= ExposureClock::kWhole;
    // A clock that stands still does not leave a shadow half there.
    moment.seconds = std::max(passed, 1.0F / 60.0F);
    if (!watch_casters() ||
        !lamp_shadows_.plan(lights_.span(), {spot_shadows_, spot_shadow_count_}, moment, view)) {
        // Out of memory for a list: the frame goes on without them.
        lamp_shadows_.ended(false);
        spot_shadow_count_ = 0;
        view.spot_shadow_casters = {};
        return kInvalidResource;
    }
    Array<u32> without(*allocator_);
    if (lamps_without_map(lights_.span(), moment.view, lamp_shadows_.lamps(), without)) {
        name_unshadowed(world, without.span(), true);
    }
    return lamp_shadows_.declare(graph_, recorder_, {skinned_reads_.data(), skinned_reads_.size()});
}

bool AuthoredFrame::gi_lights_surfaces() const noexcept {
    return gi_frame_ != nullptr && gi_system_ != nullptr && gi_composite_ &&
           gi_frame_->composites();
}

Status AuthoredFrame::bounce_into_fog() noexcept {
    // The fog takes the light the surfaces take, or neither does: a world of baked light, and one
    // of none, has the ambient on both.
    if (!gi_lights_surfaces()) {
        return fog_.light_by(nullptr);
    }
    AuthoredGi gi;
    gi.system = gi_system_;
    gi.generation = gi_generation_;
    gi.frame = gi_frame_index_;
    gi.bounds = gi_bounds_;
    return fog_.light_by(&gi);
}

Status AuthoredFrame::light_fog(u32 shadow_light, bool editor_lighting) noexcept {
    if (!fog_.active()) {
        return ok();
    }
    const LightBuffers lists = bindings_.light_buffers();
    fog::FogLight light = fog_light(shadow_light, editor_lighting);
    const fog::FogLamps lamps = fog_lamps();
    const bool any = std::ranges::any_of(
        lamps.lights, [](const GpuLight& lamp) { return fog::fog_takes_light(lamp.kind); });
    light.lamps = any ? &lamps : nullptr;
    return fog_.relight(light, {lists.lights, lists.cluster_headers, lists.cluster_indices});
}

fog::FogLamps AuthoredFrame::fog_lamps() const noexcept {
    fog::FogLamps lamps;
    for (u32 index = 0; index < spot_shadow_count_; ++index) {
        const rhi::Rect2D tile = spot_shadow_tile(index);
        fog::FogLampShadow& shadow = lamps.shadows[index];
        shadow.relative_to_uv = fog::shadow_uv_rows(spot_shadows_[index].relative_to_clip, true);
        shadow.x = static_cast<u32>(tile.x);
        shadow.y = static_cast<u32>(tile.y);
        shadow.size = kSpotShadowTile;
    }
    lamps.shadow_count = spot_shadow_count_;
    if (lamp_shadows_.active()) {
        lamp_shadows_.light_fog(lamps);
    }
    lamps.lights = assembly_.lights();
    const ClusterAssignment& clusters = assembly_.clusters();
    lamps.grid = assembly_.cluster_grid();
    lamps.header_count = static_cast<u32>(clusters.headers.size());
    lamps.index_count = static_cast<u32>(clusters.indices.size());
    return lamps;
}

Status AuthoredFrame::attach_fog(const Mat4& relative_view, f32 fov, Vec3 eye, u32 shadow_light,
                                 ResourceId lamp_shadows, bool editor_lighting, AssemblyView& view,
                                 FrameSinks& sinks) noexcept {
    const f32 aspect = static_cast<f32>(width_) / static_cast<f32>(height_);
    if (Status attached =
            fog_.attach(graph_, fog::fog_view_from(relative_view, fov, aspect, Vec3{}, eye),
                        fog_light(shadow_light, editor_lighting), fog_shadow(), view.shadow_color,
                        lamp_shadows, assembly_, view.volumetric_fog, sinks.volumetric_fog);
        !attached) {
        return attached;
    }
    fog_.cover(sinks.passes[static_cast<usize>(FramePassKind::Sky)]);
    return ok();
}

void AuthoredFrame::apply_lighting(FrameUpload& data, bool editor_lighting,
                                   bool gi_attached) noexcept {
    // The studio fill belongs to Editor preview only. Game renders the authored lighting without
    // silently adding a light the scene does not contain.
    if (editor_lighting) {
        for (u32 channel = 0; channel < 3; ++channel) {
            data.view.ambient_and_occlusion[channel] += studio_fill();
        }
    }
    if (!texture_handles_.empty() || plants_->loaded()) {
        data.view.material_textures[0] = map_offsets_[0];
    }
    for (usize map = 1; map < import::kStandardMapCount; ++map) {
        if (maps_used_[map]) {
            data.view.material_textures[map] = map_offsets_[map];
        }
    }
    if (sun_shadows_) {
        write_sun_shadows(shadow_slot_, sun_light_, sun_fit_, sun_cascade_settings().blend,
                          sun_atlas_.grown(), data.view,
                          sun_blocks_slot_ != kNoMaterialTexture ? sun_softness_ : 0.0F,
                          sun_blocks_slot_);
        data.sun_cascades = {sun_clips_, sun_fit_.cascade_count};
    }
    if (fog_.active()) {
        data.view.volumetric_fog_control[0] = fog_slot_;
        data.view.temporal_feedback[2] = dither_steps();
    }
    for (u32 index = 0; index < spot_shadow_count_; ++index) {
        spot_clips_[index] = spot_shadows_[index].relative_to_clip;
        assembly_.set_light_shadow_slot(spot_shadows_[index].light, index);
    }
    data.spot_shadows = {spot_clips_, spot_shadow_count_};
    write_spot_shadows(spot_shadow_slot_, {spot_shadows_, spot_shadow_count_}, data.view,
                       lamp_blocks_slot_);
    if (lamp_blocks_slot_ != kNoMaterialTexture) {
        lamp_shadows_.apply(spot_shadow_slot_, assembly_, data);
    }
    if (gi_attached) {
        gi_frame_->set_jitter(Vec2{data.view.temporal_jitter[0], data.view.temporal_jitter[1]});
        if (gi_lights_surfaces()) {
            gi_frame_->write_control(gi_diffuse_slot_, gi_specular_slot_, data.view.gi_control);
        }
    }
    if (gi_device_mode_ != render::DebugViewMode::Off && gi_attached) {
        (void)rendering::lightmaps::write_gi_debug_view(gi_device_mode_, gi_overlay_slot_,
                                                        data.view);
    } else if (gi_mode_ != render::DebugViewMode::Off) {
        (void)rendering::lightmaps::write_gi_debug_view(gi_mode_, gi_overlay_slot_, data.view);
    }
}

void AuthoredFrame::record_pixel_capture(Readback& read) noexcept {
    if (!pixels_kept_) {
        // `output()` is left as the copy would leave it, and nothing that draws it is culled.
        graph_.add_pass("editor frame shown", rhi::QueueKind::Graphics)
            .read(read.output, rhi::Access::TransferRead)
            .side_effect();
        return;
    }
    BufferRequest request;
    request.name = "editor authored capture";
    request.size = u64{width_} * height_ * sizeof(u32);
    request.extra_usage = rhi::BufferUsage::TransferDestination;
    const ResourceId destination = graph_.import_buffer(request, readback_);
    graph_.add_pass("editor capture", rhi::QueueKind::Graphics)
        .read(read.output, rhi::Access::TransferRead)
        .write(destination, rhi::Access::TransferWrite)
        .record(&AuthoredFrame::readback, &read);
    graph_.add_pass("editor capture host", rhi::QueueKind::Graphics)
        .read(destination, rhi::Access::HostRead)
        .side_effect();
}

Status AuthoredFrame::copy_pixels() noexcept {
    if (!pixels_kept_) {
        pixels_.clear();
        return ok();
    }
    if (Status sized = pixels_.resize(usize{width_} * height_); !sized) {
        return sized;
    }
    const void* mapped = device_->buffer_mapped_pointer(readback_);
    if (mapped == nullptr) {
        return fail(ErrorCode::Internal, "authored frame: readback not mapped");
    }
    std::memcpy(pixels_.data(), mapped, pixels_.size() * sizeof(u32));
    return ok();
}

Status AuthoredFrame::execute_capture(AssemblyReport& report) noexcept {
    Readback read{assembly_.resources().output, readback_, width_, height_, 0};
    record_pixel_capture(read);
    Readback motion{assembly_.resources().velocity, motion_readback_, assembly_.render_width(),
                    assembly_.render_height(), motion_row_length_};
    record_motion_capture(motion);
    if (frame_timer_.created()) {
        graph_.add_pass("frame timer end", rhi::QueueKind::Graphics)
            .side_effect()
            .record(&AuthoredFrame::record_frame_end, this);
    }
    GraphExecutor executor(*allocator_, *device_);
    Status executed = assembly_.execute(executor, graph_, report);
    if (executed) {
        executed = device_->wait_idle();
    }
    if (executed) {
        bloom_.executed();
    }
    if (executed && ocean_enabled_) {
        executed = ocean_->recorded;
    }
    if (executed) {
        executed = waters_recorded();
    }
    if (executed) {
        executed = copy_motion_readback(motion);
    }
    if (executed) {
        executed = copy_pixels();
    }
    executor.release();
    return executed;
}

}  // namespace cy::sample::editor_window
