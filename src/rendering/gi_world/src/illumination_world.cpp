// SPDX-License-Identifier: MIT
// A world of placed meshes as the GI holds it. See cy/rendering/gi_world/illumination_world.h.

#include <cy/rendering/gi_world/illumination_world.h>

#include <cy/core/memory/hash.h>
#include <cy/rendering/gi/classification.h>
#include <cy/rendering/gi/emissive.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace cy::rendering::gi_world {

u64 illumination_object_id(u64 node) noexcept {
    return node & ~gi::kObjectCellTag;
}

namespace {

/// Cards every half metre, as the per-pixel resolve's first scenes are carded.
constexpr f32 kCardSpacing = 0.5F;
constexpr u32 kMeshFieldDimension = 24;
constexpr f32 kMeshFieldMargin = 0.5F;
/// A rebuilt GI converges in at most this many frames before it is shown.
constexpr u32 kConvergeFrames = 8;
constexpr f32 kConvergedThreshold = 0.95F;
/// The field's finest level covers at least this much, and the probe window this many probes.
constexpr f32 kMinimumExtent = 8.0F;
constexpr u32 kFieldResolution = 64;
constexpr u32 kProbeHalfExtent = 4;
/// A world that is followed is built again once it wants this many times the reach it was given.
constexpr f32 kOutgrown = 1.25F;

/// FNV-1a over bytes, folded field by field so padding never enters it.
class Digest {
public:
    Digest& add(const void* data, usize size) noexcept {
        const auto* bytes = static_cast<const u8*>(data);
        for (usize index = 0; index < size; ++index) {
            value_ ^= bytes[index];
            value_ *= 1'099'511'628'211ULL;
        }
        return *this;
    }
    Digest& add(f32 value) noexcept { return add(&value, sizeof(value)); }
    Digest& add(u64 value) noexcept { return add(&value, sizeof(value)); }
    Digest& add(Vec3 value) noexcept { return add(value.x).add(value.y).add(value.z); }
    Digest& add(const std::string& text) noexcept {
        return add(static_cast<u64>(text.size())).add(text.data(), text.size());
    }
    Digest& add(const Mat4& matrix) noexcept {
        for (u32 column = 0; column < 4; ++column) {
            for (u32 row = 0; row < 4; ++row) {
                add(matrix.at(row, column));
            }
        }
        return *this;
    }
    [[nodiscard]] u64 value() const noexcept { return value_; }

private:
    u64 value_ = 14'695'981'039'346'656'037ULL;
};

/// What a rebuild depends on: the triangles, where they are, what they are made of, the lights and
/// which objects move. Settings, volumes, classes and emitter rules are applied in place.
[[nodiscard]] u64 geometry_digest(const IlluminationScene& scene) noexcept {
    Digest digest;
    for (const IlluminationMesh& mesh : scene.meshes) {
        digest.add(mesh.key).add(static_cast<u64>(mesh.positions.size()));
        digest.add(static_cast<u64>(mesh.indices.size()));
        digest.add(mesh.positions.data(), mesh.positions.size() * sizeof(Vec3));
        digest.add(mesh.indices.data(), mesh.indices.size() * sizeof(u32));
    }
    for (const IlluminationMaterial& material : scene.materials) {
        digest.add(material.name)
            .add(material.albedo)
            .add(material.emission)
            .add(material.roughness);
    }
    for (const IlluminationObject& object : scene.objects) {
        digest.add(object.node)
            .add(static_cast<u64>(object.mesh))
            .add(static_cast<u64>(object.material));
        digest.add(object.transform).add(static_cast<u64>(object.movable ? 1U : 0U));
    }
    for (const gi::GiLight& light : scene.lights) {
        digest.add(light.position).add(light.direction).add(light.colour).add(light.intensity);
        digest.add(light.range).add(static_cast<u64>(light.directional ? 1U : 0U)).add(light.id);
    }
    // NOT THE SKY: it is applied in place (`apply`), as the settings are. A viewport that lights
    // its frame with the GI sets the sky to its own ambient, which moves with the frame's sun, and
    // a rebuild for each move would converge the whole GI again for a change the caches absorb.
    return digest.value();
}

/// The largest of a transform's axis scales; one for a rigid one.
[[nodiscard]] f32 largest_scale(const Mat4& transform) noexcept {
    f32 largest = 0.0F;
    for (u32 axis = 0; axis < 3; ++axis) {
        const Vec4 column = transform.columns[axis];
        largest = std::max(largest, length(Vec3{column.x, column.y, column.z}));
    }
    return largest > 1.0e-6F ? largest : 1.0F;
}

/// A GI object id from a node identity: the top bit is the GI's own cell tag.
[[nodiscard]] u64 object_id(u64 node) noexcept {
    return illumination_object_id(node);
}

[[nodiscard]] Aabb mesh_bounds(const IlluminationMesh& mesh) noexcept {
    if (mesh.positions.empty()) {
        return Aabb{};
    }
    Aabb bounds = Aabb::from_min_max(mesh.positions[0], mesh.positions[0]);
    for (const Vec3 position : mesh.positions) {
        bounds =
            Aabb::from_min_max(cwise_min(bounds.min, position), cwise_max(bounds.max, position));
    }
    return bounds;
}

/// How far the light of a world of `bounds` is followed, in metres.
[[nodiscard]] f32 reach_over(const Aabb& bounds) noexcept {
    const Vec3 size = bounds.size();
    return std::max({size.x, size.y, size.z, kMinimumExtent}) * 1.25F;
}

/// The settings a world of `bounds` is lit with: one field level over it, probes a sixteenth of
/// it apart, the cards' own bounce as the frame's resolve uses.
[[nodiscard]] gi::IlluminationSettings settings_for(const Aabb& bounds, const gi::SkyTerm& sky,
                                                    bool hardware) noexcept {
    const f32 extent = reach_over(bounds);
    gi::IlluminationSettings settings;
    settings.field.levels = 2;
    settings.field.resolution = kFieldResolution;
    settings.field.base_extent_metres = extent;
    settings.probes.levels = 2;
    settings.probes.base_spacing_metres = std::max(extent / 16.0F, 0.5F);
    settings.probes.half_extent_probes = kProbeHalfExtent;
    settings.rays_per_probe = 16;
    settings.max_ray_distance_metres = extent;
    settings.surface_bounce = gi::SurfaceBounce::Cards;
    settings.card_gather.max_distance_metres = extent;
    settings.sky = sky;
    settings.ray_tracing.device_supports_ray_tracing = hardware;
    return settings;
}

/// The world-space bounds of every object.
[[nodiscard]] Aabb scene_bounds(const IlluminationScene& scene) noexcept {
    bool any = false;
    Aabb bounds{};
    for (const IlluminationObject& object : scene.objects) {
        if (object.mesh >= scene.meshes.size()) {
            continue;
        }
        const Aabb placed = transformed(mesh_bounds(scene.meshes[object.mesh]), object.transform);
        bounds = any ? Aabb::from_min_max(cwise_min(bounds.min, placed.min),
                                          cwise_max(bounds.max, placed.max))
                     : placed;
        any = true;
    }
    return any ? bounds : Aabb::from_center_extents(Vec3{}, Vec3{1.0F, 1.0F, 1.0F});
}

[[nodiscard]] bool same(Vec3 a, Vec3 b) noexcept {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

[[nodiscard]] bool same(const Mat4& a, const Mat4& b) noexcept {
    for (u32 column = 0; column < 4; ++column) {
        const Vec4& left = a.columns[column];
        const Vec4& right = b.columns[column];
        if (left.x != right.x || left.y != right.y || left.z != right.z || left.w != right.w) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool same(const gi::GiRuntimeSettings& a, const gi::GiRuntimeSettings& b) noexcept {
    return a.mode == b.mode && a.quality == b.quality && a.tier == b.tier &&
           a.hardware_ray_tracing == b.hardware_ray_tracing &&
           a.half_resolution == b.half_resolution && a.budget_ms == b.budget_ms;
}

[[nodiscard]] bool same(Span<const gi::EmitterRule> a, Span<const gi::EmitterRule> b) noexcept {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(),
                      [](const gi::EmitterRule& left, const gi::EmitterRule& right) {
                          return left.instance_id == right.instance_id &&
                                 left.material_id == right.material_id && left.mode == right.mode;
                      });
}

/// Whether two lights throw the same light from about the same place: what a lamp in a walking
/// hand does from one frame to the next, and the caches take in as they go round.
[[nodiscard]] bool goes_on(const gi::GiLight& before, const gi::GiLight& now) noexcept {
    constexpr f32 kStep = 0.05F;
    const f32 room = std::max(now.range, 1.0F) * kStep;
    return before.directional == now.directional && same(before.colour, now.colour) &&
           std::fabs(before.intensity - now.intensity) <= kStep * std::fabs(before.intensity) &&
           before.range == now.range && length(before.position - now.position) <= room &&
           dot(before.direction, now.direction) >= 1.0F - kStep;
}

[[nodiscard]] bool same(const gi::GiLight& a, const gi::GiLight& b) noexcept {
    return a.id == b.id && a.directional == b.directional && same(a.position, b.position) &&
           same(a.direction, b.direction) && same(a.colour, b.colour) &&
           a.intensity == b.intensity && a.range == b.range && a.emitter_area == b.emitter_area &&
           same(a.emitter_normal, b.emitter_normal);
}

/// Where a light that came, went or jumped is to be gathered again.
[[nodiscard]] Aabb reach_of(const gi::GiLight& light, const Aabb& everywhere) noexcept {
    if (light.directional) {
        return everywhere;
    }
    const f32 reach =
        light.range > 0.0F
            ? light.range
            : gi::emitter_influence_radius(light, gi::EmissiveSettings{}.invalidation_irradiance);
    return Aabb::from_center_extents(light.position, Vec3{reach, reach, reach});
}

/// `numbers` are the GI's of the scene's materials, 0 for one that nothing is made of.
[[nodiscard]] Status emitter_rules(const IlluminationScene& scene, const std::vector<u32>& numbers,
                                   std::vector<gi::EmitterRule>& out) noexcept {
    out.clear();
    for (const IlluminationEmission& entry : scene.emission) {
        if (entry.material >= scene.materials.size()) {
            return fail(ErrorCode::InvalidArgument,
                        "an emitter rule names a material the scene does not have");
        }
        if (entry.mode == gi::EmitterOverride::Automatic || entry.material >= numbers.size() ||
            numbers[entry.material] == 0U) {
            continue;
        }
        // Materials are numbered from one on the cards: zero is "no material".
        out.push_back(gi::EmitterRule{gi::kAnyEmitter, numbers[entry.material], entry.mode});
    }
    return ok();
}

}  // namespace

/// One distance grid per mesh, built once and kept across rebuilds while its key is unchanged.
struct IlluminationWorld::Fields {
    std::map<std::string, std::unique_ptr<gi::MeshDistanceField>> by_key;
    /// Each mesh's cards at a spacing, in the mesh's space. What an object is made of is written
    /// over them each time that one is made.
    std::map<std::pair<std::string, f32>, std::vector<gi::Surfel>> cards;
};

IlluminationWorld::IlluminationWorld(Allocator& allocator) noexcept
    : allocator_(&allocator),
      system_(std::make_unique<gi::IlluminationSystem>()),
      fields_(std::make_unique<Fields>()) {}

IlluminationWorld::~IlluminationWorld() = default;

Status IlluminationWorld::rebuilding(const IlluminationScene& /*scene*/) noexcept {
    return ok();
}

Status IlluminationWorld::check(const IlluminationScene& scene) noexcept {
    const bool named = std::ranges::all_of(scene.objects, [&](const IlluminationObject& object) {
        return object.mesh < scene.meshes.size() && object.material < scene.materials.size();
    });
    return named ? ok()
                 : fail(ErrorCode::InvalidArgument,
                        "an object names a mesh or material the scene does not have");
}

Status IlluminationWorld::sync(const IlluminationScene& scene) noexcept {
    if (Status valid = check(scene); !valid) {
        return valid;
    }
    const u64 digest = geometry_digest(scene);
    if (ready_ && digest == geometry_digest_) {
        // As it was built, or as it was before it was followed.
        applications_ += 1;
        const Status followed = follow_scene(scene);
        return followed ? apply(scene) : followed;
    }
    return rebuild(scene, scene_bounds(scene), digest);
}

Status IlluminationWorld::follow(const IlluminationScene& scene) noexcept {
    if (!ready_) {
        return sync(scene);
    }
    if (Status valid = check(scene); !valid) {
        return valid;
    }
    if (Status followed = follow_scene(scene); !followed) {
        return followed;
    }
    if (reach_over(bounds_) > kOutgrown * system_->settings().field.base_extent_metres) {
        return grow(scene);
    }
    return apply_changes(scene);
}

Status IlluminationWorld::grow(const IlluminationScene& scene) noexcept {
    // Rays, probes and the field were laid out for less than there is to light by now. All there
    // has been counts, not what is there at the moment: two things that take turns at being seen
    // would have it built each time.
    const gi::GiRuntimeSettings tuned = system_->runtime_settings();
    if (Status rebuilt =
            rebuild(scene, merge(bounds_, scene_bounds(scene)), geometry_digest(scene));
        !rebuilt) {
        return rebuilt;
    }
    return system_->set_runtime_settings(tuned);
}

Status IlluminationWorld::follow_scene(const IlluminationScene& scene) noexcept {
    follows_ += 1;
    moved_ = 0;
    for (const IlluminationObject& object : scene.objects) {
        if (Status followed = follow_object(scene, object); !followed) {
            return followed;
        }
    }
    std::erase_if(standing_, [this](u32 slot) {
        const bool gone = placed_[slot].seen != follows_;
        if (gone) {
            remove_object(slot);
        }
        return gone;
    });
    follow_lights(scene.lights);
    return ok();
}

Status IlluminationWorld::follow_object(const IlluminationScene& scene,
                                        const IlluminationObject& object) noexcept {
    const auto found = slot_of_.find(object.node);
    if (found == slot_of_.end()) {
        return add_object(scene, object);
    }
    Placed& placed = placed_[found->second];
    if (placed.mesh != object.mesh || placed.material != object.material) {
        // Another thing under the same name, at a slot of its own.
        std::erase(standing_, found->second);
        remove_object(found->second);
        return add_object(scene, object);
    }
    placed.seen = follows_;
    if (Status classed = follow_class(placed, object); !classed) {
        return classed;
    }
    if (same(placed.transform, object.transform)) {
        return ok();
    }
    const u64 id = object_id(object.node);
    if (!placed.movable) {
        placed.movable = true;
        if (Status set = system_->set_object_mobility(id, gi::ObjectMobility::Movable, frame_);
            !set) {
            return set;
        }
    }
    placed.transform = object.transform;
    moved_ += 1;
    return system_->move_object(id, object.transform, frame_);
}

Status IlluminationWorld::follow_class(Placed& placed, const IlluminationObject& object) noexcept {
    if (placed.has_class == object.has_class &&
        (!object.has_class || placed.klass == object.klass)) {
        return ok();  // The world says what it said. A game may have said otherwise since.
    }
    placed.has_class = object.has_class;
    placed.klass = object.klass;
    return system_->set_object_class(object_id(object.node), object.has_class, object.klass,
                                     ++frame_);
}

void IlluminationWorld::follow_lights(Span<const gi::GiLight> lights) noexcept {
    if (lights.size() == lights_.size() &&
        std::equal(lights.begin(), lights.end(), lights_.begin(),
                   [](const gi::GiLight& a, const gi::GiLight& b) { return same(a, b); })) {
        return;
    }
    // One light may be several emitters of one id, which are told apart by their order.
    const auto same_one = [](Span<const gi::GiLight> list, Span<const gi::GiLight> from,
                             usize at) -> const gi::GiLight* {
        const auto kin = [&](const gi::GiLight& other) {
            return other.id == from[at].id && other.directional == from[at].directional;
        };
        auto before = std::ranges::count_if(from.subspan(0, at), kin);
        for (const gi::GiLight& other : list) {
            if (kin(other) && before-- == 0) {
                return &other;
            }
        }
        return nullptr;
    };
    const Span<const gi::GiLight> held{lights_.data(), lights_.size()};
    constexpr auto kCause = gi::InvalidationCause::LightChanged;
    for (usize at = 0; at < held.size(); ++at) {
        const gi::GiLight* const now = same_one(lights, held, at);
        if (now == nullptr || !goes_on(held[at], *now)) {
            system_->depart(reach_of(held[at], bounds_), kCause, held[at].id, frame_);
        }
    }
    for (usize at = 0; at < lights.size(); ++at) {
        const gi::GiLight* const before = same_one(held, lights, at);
        if (before == nullptr || !goes_on(*before, lights[at])) {
            system_->scene().invalidate(reach_of(lights[at], bounds_), kCause, lights[at].id,
                                        frame_);
        }
    }
    lights_.assign(lights.begin(), lights.end());
}

Expected<gi::MeshDistanceField*, Error> IlluminationWorld::field_of(
    const IlluminationMesh& mesh) noexcept {
    std::unique_ptr<gi::MeshDistanceField>& field = fields_->by_key[mesh.key];
    if (field == nullptr) {
        field = std::make_unique<gi::MeshDistanceField>();
        gi::MeshFieldSettings settings;
        settings.dimension = kMeshFieldDimension;
        settings.margin_metres = kMeshFieldMargin;
        if (Status built = field->build(mesh.positions, mesh.indices, settings); !built) {
            field.reset();
            return make_unexpected(built.error());
        }
    }
    return field.get();
}

Expected<std::vector<gi::Surfel>*, Error> IlluminationWorld::cards_of(const IlluminationMesh& mesh,
                                                                      f32 spacing) noexcept {
    const auto [entry, fresh] = fields_->cards.try_emplace({mesh.key, spacing});
    if (fresh) {
        gi::MeshCardSettings settings;
        settings.spacing_metres = spacing;
        Array<gi::Surfel> cards(*allocator_);
        if (Status carded = gi::append_mesh_cards(mesh.positions, mesh.indices, Mat4::identity(),
                                                  settings, cards);
            !carded) {
            fields_->cards.erase(entry);
            return make_unexpected(carded.error());
        }
        entry->second.assign(cards.begin(), cards.end());
    }
    return &entry->second;
}

Status IlluminationWorld::prepare(const IlluminationScene& scene) noexcept {
    for (const IlluminationMesh& mesh : scene.meshes) {
        if (auto field = field_of(mesh); !field) {
            return make_unexpected(field.error());
        }
    }
    return ok();
}

Expected<u32, Error> IlluminationWorld::geometry_of(const IlluminationScene& scene,
                                                    u32 mesh) noexcept {
    geometries_.resize(std::max(geometries_.size(), scene.meshes.size()), 0U);
    if (geometries_[mesh] == 0U) {
        // The hardware tier traces the same triangles here, on the processor: the editor has no
        // device for it, and the service is the oracle the device tier is held to.
        rt::TriangleGeometry triangles;
        triangles.positions = scene.meshes[mesh].positions;
        triangles.indices = scene.meshes[mesh].indices;
        if (Status declared = system_->acceleration().declare_geometry(
                geometry_count_ + 1U, rt::adapt_static_mesh(triangles, 0));
            !declared) {
            return make_unexpected(declared.error());
        }
        geometries_[mesh] = ++geometry_count_;
    }
    return geometries_[mesh];
}

u32 IlluminationWorld::material_of(const IlluminationScene& scene, u32 material) noexcept {
    materials_.resize(std::max(materials_.size(), scene.materials.size()), 0U);
    if (materials_[material] == 0U) {
        material_names_.push_back(scene.materials[material].name);
        materials_[material] = static_cast<u32>(material_names_.size());
    }
    return materials_[material];
}

Status IlluminationWorld::add_object(const IlluminationScene& scene,
                                     const IlluminationObject& object) noexcept {
    const IlluminationMesh& mesh = scene.meshes[object.mesh];
    const IlluminationMaterial& material = scene.materials[object.material];
    const Expected<gi::MeshDistanceField*, Error> field = field_of(mesh);
    if (!field) {
        return make_unexpected(field.error());
    }
    const Expected<u32, Error> geometry = geometry_of(scene, object.mesh);
    if (!geometry) {
        return make_unexpected(geometry.error());
    }
    // A slot is one object's for good: a game's emission rule may still name one that went.
    const auto slot = static_cast<u32>(placed_.size());
    rt::InstanceDescriptor traced;
    traced.geometry = *geometry;
    traced.instance_id = slot + 1U;
    traced.material_id = material_of(scene, object.material);
    // In the world, not the mesh: a unit plane scaled to an 8 m floor is carded every half
    // metre of the floor, not every half metre of the unit square.
    const f32 spacing = kCardSpacing / largest_scale(object.transform);
    const Expected<std::vector<gi::Surfel>*, Error> kept = cards_of(mesh, spacing);
    if (!kept) {
        return make_unexpected(kept.error());
    }
    std::vector<gi::Surfel>& surfels = **kept;
    for (gi::Surfel& card : surfels) {
        card.albedo = material.albedo;
        card.emission = material.emission;
        card.roughness = material.roughness;
        card.instance_id = traced.instance_id;
        card.material_id = traced.material_id;
    }
    const gi::AssetDistanceField asset = (*field)->asset();
    gi::GiObjectDesc desc;
    desc.id = object_id(object.node);
    desc.mobility = object.movable ? gi::ObjectMobility::Movable : gi::ObjectMobility::Static;
    desc.local_bounds = mesh_bounds(mesh);
    desc.transform = object.transform;
    desc.has_class_override = object.has_class;
    desc.class_override = object.klass;
    desc.proxy_albedo = material.albedo;
    desc.surfels = {surfels.data(), surfels.size()};
    desc.field = &asset;
    desc.traced = &traced;
    if (Status added = system_->add_object(desc, frame_); !added) {
        return added;
    }
    object_nodes_.push_back(object.node);
    placed_.push_back({.transform = object.transform,
                       .mesh = object.mesh,
                       .material = object.material,
                       .movable = object.movable,
                       .has_class = object.has_class,
                       .klass = object.klass,
                       .seen = follows_});
    standing_.push_back(slot);
    slot_of_[object.node] = slot;
    bounds_ = merge(bounds_, transformed(desc.local_bounds, object.transform));
    roster_ += 1;
    return ok();
}

void IlluminationWorld::remove_object(u32 slot) noexcept {
    system_->remove_object(object_id(object_nodes_[slot]), frame_);
    slot_of_.erase(object_nodes_[slot]);
    object_nodes_[slot] = 0;
    roster_ += 1;
}

u32 IlluminationWorld::instance_of(u64 node) const noexcept {
    const auto found = slot_of_.find(node);
    return found != slot_of_.end() ? found->second + 1U : 0U;
}

Status IlluminationWorld::rebuild(const IlluminationScene& scene, const Aabb& bounds,
                                  u64 digest) noexcept {
    ready_ = false;
    if (Status built = build(scene, bounds); !built) {
        return built;
    }
    geometry_digest_ = digest;
    ready_ = true;
    rebuilds_ += 1;
    return ok();
}

Status IlluminationWorld::build(const IlluminationScene& scene, const Aabb& bounds) noexcept {
    if (scene.objects.empty()) {
        return fail(ErrorCode::InvalidArgument, "the world has no mesh for the GI to light");
    }
    if (Status told = rebuilding(scene); !told) {
        return told;
    }
    system_ = std::make_unique<gi::IlluminationSystem>();
    object_nodes_.clear();
    placed_.clear();
    standing_.clear();
    slot_of_.clear();
    geometries_.clear();
    materials_.clear();
    material_names_.clear();
    geometry_count_ = 0;
    bounds_ = bounds;
    if (Status configured = system_->configure(settings_for(bounds, scene.sky, true));
        !configured) {
        return configured;
    }
    lights_.assign(scene.lights.begin(), scene.lights.end());
    frame_ += 1;
    for (const IlluminationObject& object : scene.objects) {
        if (Status added = add_object(scene, object); !added) {
            return added;
        }
    }
    system_->surfaces().set_lookup_radius(kCardSpacing * 1.5F);
    if (Status applied = apply(scene); !applied) {
        return applied;
    }
    gi::FrameContext context;
    context.camera = bounds.center();
    context.lights = {lights_.data(), lights_.size()};
    context.frame = ++frame_;
    frame_ += system_->advance_to_convergence(context, kConvergedThreshold, kConvergeFrames);
    return ok();
}

Status IlluminationWorld::apply_surroundings(const IlluminationScene& scene) noexcept {
    const gi::SkyTerm& sky = system_->sky_term();
    if (!same(sky.zenith, scene.sky.zenith) || !same(sky.horizon, scene.sky.horizon) ||
        !same(sky.ground, scene.sky.ground) || sky.intensity != scene.sky.intensity) {
        system_->set_sky_term(scene.sky);
    }
    return system_->set_volumes(scene.volumes);
}

Status IlluminationWorld::apply_rules(const IlluminationScene& scene, bool over_the_game) noexcept {
    std::vector<gi::EmitterRule> rules;
    if (Status built = emitter_rules(scene, materials_, rules); !built) {
        return built;
    }
    const Span<const gi::EmitterRule> next{rules.data(), rules.size()};
    const Span<const gi::EmitterRule> told{rules_.data(), rules_.size()};
    // A game's rules take the place of the world's.
    const bool ours = over_the_game || same(system_->emitter_rules(), told);
    const bool wanted = ours && !same(system_->emitter_rules(), next);
    const Status ruled = wanted ? system_->set_emitter_rules(next, ++frame_) : ok();
    if (ruled) {
        rules_ = std::move(rules);
    }
    return ruled;
}

Status IlluminationWorld::apply_changes(const IlluminationScene& scene) noexcept {
    if (!same(settings_, scene.settings)) {
        if (Status set = system_->set_runtime_settings(scene.settings); !set) {
            return set;
        }
        settings_ = scene.settings;
    }
    if (Status applied = apply_surroundings(scene); !applied) {
        return applied;
    }
    return apply_rules(scene, false);
}

Status IlluminationWorld::apply(const IlluminationScene& scene) noexcept {
    if (Status set = system_->set_runtime_settings(scene.settings); !set) {
        return set;
    }
    settings_ = scene.settings;
    if (Status applied = apply_surroundings(scene); !applied) {
        return applied;
    }
    if (Status ruled = apply_rules(scene, true); !ruled) {
        return ruled;
    }
    for (const IlluminationObject& object : scene.objects) {
        const gi::GiObject* registered = system_->object(object_id(object.node));
        if (registered == nullptr) {
            continue;
        }
        const bool same = registered->has_class_override == object.has_class &&
                          (!object.has_class || registered->class_override == object.klass);
        if (!same) {
            if (Status classed = system_->set_object_class(object_id(object.node), object.has_class,
                                                           object.klass, ++frame_);
                !classed) {
                return classed;
            }
        }
    }
    return ok();
}

void IlluminationWorld::update(Vec3 eye, u32 frames) noexcept {
    if (!ready_) {
        return;
    }
    for (u32 index = 0; index < frames; ++index) {
        gi::FrameContext context;
        context.camera = eye;
        context.lights = {lights_.data(), lights_.size()};
        context.frame = ++frame_;
        (void)system_->update(context);
    }
}

}  // namespace cy::rendering::gi_world
