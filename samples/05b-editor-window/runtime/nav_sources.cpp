// SPDX-License-Identifier: MIT
#include "nav_sources.h"

#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/game_backend/authored_navigation.h>
#include <cy/game_backend/painted_strokes.h>
#include <cy/import/mesh.h>
#include <cy/import/primitive.h>
#include <cy/scene/serialization/component_reader.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <utility>

#include "authored_components.h"
#include "nav_author.h"

namespace cy::sample::editor_window {
namespace {

namespace nav = navigation;

[[nodiscard]] bool overlaps_including(Span<const nav::NavSurfaceVolume> surfaces,
                                      const Aabb& bounds) noexcept {
    return std::ranges::any_of(surfaces, [&](const nav::NavSurfaceVolume& surface) {
        return !surface.exclude && surface.bounds.intersects(bounds);
    });
}

/// Appends triangles, each corner put through `place`, to the source buffers.
template <class Place>
[[nodiscard]] Status append_triangles(Span<const Vec3> positions, Span<const u32> indices,
                                      Place place, editor::NavSourceBuffers& out) noexcept {
    const usize base = out.vertices.size();
    if (base + positions.size() > std::numeric_limits<u32>::max()) {
        return fail(ErrorCode::OutOfRange, "navigation sources exceed 2^32 vertices");
    }
    for (const Vec3 position : positions) {
        if (Status pushed = out.vertices.push_back(place(position)); !pushed) {
            return pushed;
        }
    }
    for (const u32 index : indices) {
        if (Status pushed = out.indices.push_back(static_cast<u32>(base) + index); !pushed) {
            return pushed;
        }
    }
    return ok();
}

[[nodiscard]] bool has_terrain(const ser::World& world, const ser::WorldNode& node) noexcept {
    return node.live && ComponentReader(world, node, "TerrainAuthoring").present();
}

/// What the solver moves is not ground, nor is what stands on it: a crate or a gate would leave its
/// hole, or its top, in the mesh after it had gone.
[[nodiscard]] bool is_moved_by_the_solver(const ser::World& world,
                                          const ser::WorldNode& node) noexcept {
    return ComponentReader(world, node, "RigidBody").present() ||
           ComponentReader(world, node, "KinematicBody").present();
}

/// Every trunk that reaches into an including surface. The others are left out, so that a tree
/// painted elsewhere does not make a bake stale.
[[nodiscard]] Status append_trunks(const game_backend::TrunkStand& stand, Vec3 origin,
                                   editor::NavSourceBuffers& out) noexcept {
    for (const game_backend::TrunkSegment& each : stand.segments) {
        const nav::NavPillar pillar{each.foot + origin, each.top + origin, each.radius};
        const Vec3 round{each.radius, each.radius, each.radius};
        const Aabb bounds = merge(Aabb::from_min_max(pillar.foot - round, pillar.foot + round),
                                  Aabb::from_min_max(pillar.top - round, pillar.top + round));
        if (!overlaps_including(out.surfaces.span(), bounds)) {
            continue;
        }
        if (Status pushed = out.pillars.push_back(pillar); !pushed) {
            return pushed;
        }
    }
    return ok();
}

/// The terrain stands where its node does and is turned by nothing, as it is drawn and as it is
/// solid in Play.
[[nodiscard]] Status append_terrain(const ser::World& world, const ser::WorldNode& node,
                                    const NavigationGround& ground,
                                    editor::NavSourceBuffers& out) noexcept {
    const terrain::RegionSnapshot* surface =
        ground.terrain == nullptr ? nullptr : ground.terrain->snapshot();
    if (surface == nullptr) {
        return fail(ErrorCode::Unavailable,
                    "the terrain is not built yet; bake again when it is drawn");
    }
    if (ground.trunks == nullptr && game_backend::paints_plants(world)) {
        return fail(ErrorCode::Unavailable,
                    "the painted plants have not grown yet; bake again when they are drawn");
    }
    Transform placed;
    (void)ser::world_transform_of(world, node, placed);
    const Vec3 origin = placed.translation;
    if (ground.trunks != nullptr) {
        if (Status stood = append_trunks(*ground.trunks, origin, out); !stood) {
            return stood;
        }
    }
    Aabb bounds;
    for (const Vec3 position : surface->positions) {
        bounds = merge(bounds, Aabb::from_point(position + origin));
    }
    if (!overlaps_including(out.surfaces.span(), bounds)) {
        return ok();
    }
    return append_triangles(
        surface->positions.span(), surface->indices.span(),
        [origin](Vec3 position) { return position + origin; }, out);
}

/// A box around a primitive, from its parameters: its mesh is made with sines.
[[nodiscard]] Aabb primitive_box(const import::PrimitiveSpec& spec) noexcept {
    const import::PrimitiveParameters& of = spec.parameters;
    const f32 round = of.radius * 2.0F;
    Vec3 size{round, of.height, round};
    switch (spec.shape) {
        case import::PrimitiveShape::Box:
            size = of.extent;
            break;
        case import::PrimitiveShape::Plane:
            size = {of.extent.x, 0.0F, of.extent.z};
            break;
        case import::PrimitiveShape::Sphere:
            size.y = round;
            break;
        case import::PrimitiveShape::Capsule:
            size.y = of.height + round;
            break;
        case import::PrimitiveShape::Cylinder:
            break;
    }
    const Vec3 half = size * 0.5F;
    const f32 lift = spec.origin == import::PrimitiveOrigin::Base ? half.y : 0.0F;
    return Aabb::from_min_max({-half.x, lift - half.y, -half.z}, {half.x, lift + half.y, half.z});
}

/// How a mesh came to be, so that none is taken for another's.
enum class MeshAuthor : u8 { Primitive = 1, Import, Cooked };

[[nodiscard]] u64 primitive_digest(const import::PrimitiveSpec& spec) noexcept {
    const import::PrimitiveParameters& of = spec.parameters;
    nav::SourceDigest out;
    out.u8_value(static_cast<u8>(MeshAuthor::Primitive));
    out.u8_value(static_cast<u8>(spec.shape));
    out.u8_value(static_cast<u8>(spec.origin));
    out.vec3(of.extent);
    out.f32_value(of.radius);
    out.f32_value(of.height);
    out.u32_value(of.segments);
    out.u32_value(of.rings);
    out.u32_value(of.subdivisions_x);
    out.u32_value(of.subdivisions_z);
    return out.value();
}

[[nodiscard]] std::string text_of(const std::string& path) {
    Array<u8> bytes(system_allocator(MemoryDomain::Assets));
    if (!assets::fs::read_whole(path.c_str(), bytes)) {
        return {};
    }
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

/// Every import record of a project, outside its own working folders. They stand beside what was
/// imported and are committed with it.
[[nodiscard]] std::vector<std::string> import_records(const std::string& project) {
    namespace files = std::filesystem;
    std::vector<std::string> out;
    std::error_code failed;
    files::recursive_directory_iterator at(
        project, files::directory_options::skip_permission_denied, failed);
    for (; !failed && at != files::recursive_directory_iterator(); at.increment(failed)) {
        const files::path& path = at->path();
        std::error_code unknown;
        if (path.filename().string().starts_with(".") && at->is_directory(unknown)) {
            at.disable_recursion_pending();
        } else if (path.extension() == ".import") {
            out.push_back(path.string());
        }
    }
    return out;
}

}  // namespace

bool stays_in_the_mesh(const ser::World& world, u32 row) noexcept {
    while (row != ser::WorldNode::kNoParent) {
        const ser::WorldNode& node = world.nodes()[row];
        const ComponentReader obstacle(world, node, "NavObstacle");
        if (!ComponentReader(world, node, "NodeFlags").flag("enabled", true) ||
            (obstacle.present() && obstacle.integer("area", nav::kAreaNull) == nav::kAreaNull)) {
            return false;
        }
        row = ser::parent_row(world, node);
    }
    return true;
}

struct NavigationSources::LoadedMesh {
    import::MeshData data;
    Aabb bounds;
    AuthoredMesh authored;
};

NavigationSources::NavigationSources(Allocator& allocator, std::string project) noexcept
    : allocator_(&allocator), project_(std::move(project)) {}

NavigationSources::~NavigationSources() = default;

std::string NavigationSources::import_record(const std::string& reference) {
    const auto names = [&](const ImportRecord& record) {
        return record.text.find(reference) != std::string::npos;
    };
    auto found = std::ranges::find_if(imports_, names);
    if (found == imports_.end()) {
        imports_.clear();
        for (std::string& path : import_records(project_)) {
            std::string text = text_of(path);
            imports_.push_back({std::move(path), std::move(text)});
        }
        found = std::ranges::find_if(imports_, names);
    }
    // Read again, for an import made since the records were found.
    return found == imports_.end() ? std::string() : text_of(found->path);
}

Status NavigationSources::load(const std::string& reference, LoadedMesh& out) noexcept {
    if (Status read = read_mesh_reference(project_, reference, *allocator_, out.data); !read) {
        return read;
    }
    out.bounds = out.data.bounds();
    if (is_primitive(reference)) {
        import::PrimitiveSpec spec;
        if (Status read = read_primitive_spec(project_ + "/" + reference, *allocator_, spec);
            !read) {
            return read;
        }
        out.authored = {primitive_digest(spec), primitive_box(spec)};
        return ok();
    }
    nav::SourceDigest digest;
    std::string record = import_record(reference);
    if (record.empty()) {
        // Nothing says what it was imported from, so whoever shares it shares the cooked file.
        assets::ContentHash content;
        if (Status read =
                read_cooked_content(cooked_path(project_, reference), *allocator_, content);
            !read) {
            return read;
        }
        digest.u8_value(static_cast<u8>(MeshAuthor::Cooked));
        for (const u8 byte : content.bytes) {
            digest.u8_value(byte);
        }
    } else {
        // The source's hash, the importer and its options, and the name of every part.
        std::erase(record, '\r');
        digest.u8_value(static_cast<u8>(MeshAuthor::Import));
        digest.text(reference);
        digest.text(record);
    }
    out.authored = {digest.value(), out.bounds};
    return ok();
}

const NavigationSources::LoadedMesh* NavigationSources::mesh(
    const std::string& reference) noexcept {
    const auto found = meshes_.find(reference);
    if (found != meshes_.end()) {
        return found->second.get();
    }
    auto loaded = std::make_unique<LoadedMesh>();
    if (Status read = load(reference, *loaded); !read) {
        mesh_failures_ += 1;
        std::fprintf(stderr, "navigation source mesh '%s': %s\n", reference.c_str(),
                     read.error().message);
        return nullptr;
    }
    return meshes_.emplace(reference, std::move(loaded)).first->second.get();
}

const Aabb* NavigationSources::mesh_bounds(const std::string& reference) noexcept {
    const LoadedMesh* loaded = mesh(reference);
    return loaded == nullptr ? nullptr : &loaded->bounds;
}

Status NavigationSources::gather(const ser::World& authored, const NavigationGround& ground,
                                 u32 world, editor::NavSourceBuffers& out) noexcept {
    Status read = game_backend::gather_navigation(authored, world, game_backend::navigation_surface,
                                                  out.surfaces);
    read = read ? game_backend::gather_navigation(authored, world, game_backend::navigation_area,
                                                  out.areas)
                : read;
    Array<Transform> stands(*allocator_);
    read = read ? ser::world_transforms(authored, stands) : read;
    NavigationAuthor author(authored, world);
    for (usize row = 0; read && row < stands.size(); ++row) {
        read = gather_node(authored, row, stands[row].to_matrix(), ground, author, out);
    }
    out.authored = author.value();
    return read;
}

bool NavigationSources::goes_about(const ser::World& authored, u32 row) noexcept {
    while (row != ser::WorldNode::kNoParent) {
        const ser::WorldNode& node = authored.nodes()[row];
        const std::string reference = ComponentReader(authored, node, "MeshRenderer").text("mesh");
        const LoadedMesh* loaded = reference.empty() ? nullptr : mesh(reference);
        if (is_moved_by_the_solver(authored, node) ||
            (loaded != nullptr && !loaded->data.skin.empty())) {
            return true;
        }
        row = ser::parent_row(authored, node);
    }
    return false;
}

Status NavigationSources::gather_node(const ser::World& authored, usize row, const Mat4& matrix,
                                      const NavigationGround& ground, NavigationAuthor& author,
                                      editor::NavSourceBuffers& out) noexcept {
    const ser::WorldNode& node = authored.nodes()[row];
    if (has_terrain(authored, node)) {
        if (Status stood = append_terrain(authored, node, ground, out); !stood) {
            return stood;
        }
        author.add_terrain(row, *ground.terrain, ground.foliage);
        return ok();
    }
    const std::string reference = ComponentReader(authored, node, "MeshRenderer").text("mesh");
    if (reference.empty() || !node.live || !stays_in_the_mesh(authored, static_cast<u32>(row))) {
        return ok();
    }
    const LoadedMesh* loaded = mesh(reference);
    if (loaded == nullptr || goes_about(authored, static_cast<u32>(row))) {
        return ok();
    }
    author.add_mesh(row, loaded->authored);
    if (!overlaps_including(out.surfaces.span(), transformed(loaded->bounds, matrix))) {
        return ok();
    }
    return append_triangles(
        loaded->data.positions.span(), loaded->data.indices.span(),
        [&matrix](Vec3 position) { return transform_point(matrix, position); }, out);
}

}  // namespace cy::sample::editor_window
