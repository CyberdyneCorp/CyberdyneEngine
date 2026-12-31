// SPDX-License-Identifier: MIT
// An authored world lit by CyberGI. See authored_gi_world.h.

#include "authored_gi_world.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/core/math/matrix.h>
#include <cy/core/memory/hash.h>
#include <cy/import/model.h>
#include <cy/rendering/gi/resolve.h>
#include <cy/rendering/gi_gpu/frame_lights.h>
#include <cy/servers/render/types.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string_view>
#include <utility>

#include "authored_components.h"

namespace cy::sample::editor_window {

namespace gi = rendering::gi;
namespace gi_world = rendering::gi_world;

namespace {

constexpr std::string_view kMeshType = "MeshRenderer";
constexpr std::string_view kSlotsType = "ImportedMaterialSlots";
constexpr std::string_view kLightType = "LightSource";
constexpr std::string_view kSettingsType = "GiSettings";
constexpr std::string_view kVolumeType = "GiVolume";
constexpr std::string_view kObjectType = "GiObject";
constexpr std::string_view kEmissionType = "GiEmission";
/// The name the frame's default surface goes by in the report and in an emitter rule.
constexpr std::string_view kDefaultMaterial = "default";
/// The frame's default grey, `apply_standard_defaults`'.
constexpr Vec3 kDefaultAlbedo{0.5F, 0.5F, 0.5F};

[[nodiscard]] std::string lower(std::string_view text) {
    std::string out(text);
    std::ranges::transform(out, out.begin(), [](unsigned char c) {
        return static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    });
    return out;
}

/// The enumerator of `count` whose engine name, lower-cased with `-` for a word break, is
/// `keyword`; `fallback` for anything else.
template <class Enum, class Namer>
[[nodiscard]] Enum keyword_of(const std::string& keyword, Enum count, Namer name,
                              Enum fallback) noexcept {
    for (u32 index = 0; index < static_cast<u32>(count); ++index) {
        const auto value = static_cast<Enum>(index);
        std::string spelled;
        for (const char c : std::string_view(name(value))) {
            if (c >= 'A' && c <= 'Z' && !spelled.empty()) {
                spelled.push_back('-');
            }
            spelled.push_back(c);
        }
        if (lower(spelled) == keyword) {
            return value;
        }
    }
    return fallback;
}

[[nodiscard]] gi::IlluminationClass class_keyword(const std::string& keyword, bool& has) noexcept {
    // `transient` is the editor's word for TransientIgnored.
    if (keyword == "transient") {
        has = true;
        return gi::IlluminationClass::TransientIgnored;
    }
    const gi::IlluminationClass found =
        keyword_of(keyword, gi::IlluminationClass::Count, gi::illumination_class_name,
                   gi::IlluminationClass::Count);
    has = found != gi::IlluminationClass::Count;
    return has ? found : gi::IlluminationClass::Static;
}

[[nodiscard]] gi::GiRuntimeSettings read_settings(const ComponentReader& reader) {
    gi::GiRuntimeSettings settings;
    settings.mode =
        keyword_of(reader.text("mode"), gi::GiMode::Count, gi::gi_mode_name, settings.mode);
    settings.quality = keyword_of(reader.text("quality"), gi::GiQuality::Count, gi::gi_quality_name,
                                  settings.quality);
    settings.tier = keyword_of(reader.text("tier"), gi::GiTierPreference::Count,
                               gi::gi_tier_preference_name, settings.tier);
    settings.hardware_ray_tracing = reader.flag("hardware_ray_tracing", true);
    settings.half_resolution = reader.flag("half_resolution", false);
    const f32 budget = reader.real("budget_ms", settings.budget_ms);
    settings.budget_ms = std::isfinite(budget) && budget > 0.0F ? budget : settings.budget_ms;
    return settings;
}

[[nodiscard]] gi::GiVolume read_volume(const ComponentReader& reader, const Mat4& matrix,
                                       u64 node) {
    gi::GiVolume volume;
    volume.bounds = transformed(Aabb::from_center_extents(Vec3{}, Vec3{0.5F, 0.5F, 0.5F}), matrix);
    volume.priority = static_cast<i32>(reader.integer("priority", 0));
    volume.blend_distance_metres = reader.real("blend_distance", 1.0F);
    volume.weight = reader.real("weight", 1.0F);
    volume.sets = static_cast<u32>(reader.integer("sets", 0)) &
                  ((1U << static_cast<u32>(gi::GiVolumeParameter::Count)) - 1U);
    volume.quality = keyword_of(reader.text("quality"), gi::GiQuality::Count, gi::gi_quality_name,
                                volume.quality);
    volume.tier = keyword_of(reader.text("tier"), gi::GiTierPreference::Count,
                             gi::gi_tier_preference_name, volume.tier);
    volume.probe_density = reader.real("probe_density", 1.0F);
    volume.update_rate = reader.real("update_rate", 1.0F);
    volume.diffuse_intensity = reader.real("diffuse_intensity", 1.0F);
    volume.specular_intensity = reader.real("specular_intensity", 1.0F);
    volume.far_field_begins_metres = reader.real("far_field", 60.0F);
    volume.id = node;
    return volume;
}

/// A light as the GI's lights are given: in the bake's units, the frame's intensity over pi
/// (gi/bake.h: a card is shaded `albedo * direct`).
[[nodiscard]] bool light_of(const ComponentReader& reader, const Mat4& matrix, u64 id,
                            gi::GiLight& out) noexcept {
    const ser::WorldValue* kind = reader.value("kind");
    if (kind == nullptr || kind->kind != ser::WorldValueKind::Int ||
        !reader.flag("enabled", true)) {
        return false;
    }
    const Vec3 origin = transform_point(matrix, Vec3{});
    out.position = origin;
    out.direction = normalized_or(transform_point(matrix, Vec3{0.0F, 0.0F, -1.0F}) - origin,
                                  Vec3{0.0F, -1.0F, 0.0F});
    out.directional = kind->integer == static_cast<i64>(render::LightKind::Directional);
    out.colour = Vec3{reader.real("color.r", 1.0F), reader.real("color.g", 1.0F),
                      reader.real("color.b", 1.0F)};
    out.intensity = reader.real("intensity", 1000.0F) / std::numbers::pi_v<f32>;
    out.range = out.directional ? 0.0F : reader.real("range", 10.0F);
    out.id = id;
    return true;
}

/// An area light (rect, disc, sphere, tube) as the GI's lights are given: the emitter squares that
/// cover its surface (`gi_gpu::append_gi_lights`), so its flux reaches the bounce rather than a
/// point of nits it never radiated. False when the reader is not an enabled area light.
[[nodiscard]] bool append_area_light(const ComponentReader& reader, const Mat4& matrix, u64 id,
                                     std::vector<gi::GiLight>& out, Allocator& allocator) {
    const ser::WorldValue* kind = reader.value("kind");
    if (kind == nullptr || kind->kind != ser::WorldValueKind::Int ||
        kind->integer < static_cast<i64>(render::LightKind::Rect) ||
        kind->integer >= static_cast<i64>(render::LightKind::Count)) {
        return false;
    }
    if (!reader.flag("enabled", true)) {
        return true;
    }
    render::LightDescription light;
    light.kind = static_cast<render::LightKind>(kind->integer);
    light.transform.translation = transform_point(matrix, Vec3{});
    const Vec3 forward = normalized_or(
        transform_point(matrix, Vec3{0.0F, 0.0F, -1.0F}) - light.transform.translation,
        Vec3{0.0F, -1.0F, 0.0F});
    const Vec3 up =
        normalized_or(transform_point(matrix, Vec3{0.0F, 1.0F, 0.0F}) - light.transform.translation,
                      Vec3{0.0F, 0.0F, -1.0F});
    light.transform.rotation = Quat::look_rotation(forward, up);
    light.color[0] = reader.real("color.r", 1.0F);
    light.color[1] = reader.real("color.g", 1.0F);
    light.color[2] = reader.real("color.b", 1.0F);
    light.intensity = reader.real("intensity", 1000.0F);
    light.range = reader.real("range", 0.0F);
    light.source_width = reader.real("source_width", 0.0F);
    light.source_height = reader.real("source_height", 0.0F);
    light.two_sided = reader.flag("two_sided", false);
    light.stable_id = id;
    Array<gi::GiLight> squares(allocator);
    (void)rendering::gi_gpu::append_gi_lights(light, squares);
    out.insert(out.end(), squares.begin(), squares.end());
    return true;
}

[[nodiscard]] bool movable(const ser::World& world, const ser::WorldNode& node) noexcept {
    return ComponentReader(world, node, "RigidBody").present() ||
           ComponentReader(world, node, "KinematicBody").present();
}

/// Whether the bounced light goes on as if the material were not there: glass, and what is blended
/// thinner than half.
[[nodiscard]] bool light_goes_by(const import::StandardMaterial& material) noexcept {
    constexpr f32 kHalf = 0.5F;
    return material.see_through && (material.transmission > kHalf ||
                                    (material.alpha_mode == 2U && material.base_colour[3] < kHalf));
}

}  // namespace

bool names_global_illumination(const ser::World& world) noexcept {
    return std::ranges::any_of(world.nodes(), [&](const ser::WorldNode& node) {
        return node.shown() && ComponentReader(world, node, kSettingsType).present();
    });
}

AuthoredGiWorld::AuthoredGiWorld(Allocator& allocator, std::string project) noexcept
    : AuthoredGiWorld(allocator, std::move(project),
                      std::make_unique<gi_world::IlluminationWorld>(allocator)) {}

AuthoredGiWorld::AuthoredGiWorld(Allocator& allocator, std::string project,
                                 std::unique_ptr<gi_world::IlluminationWorld> gi) noexcept
    : allocator_(&allocator), project_(std::move(project)), gi_(std::move(gi)) {}

AuthoredGiWorld::~AuthoredGiWorld() = default;

void AuthoredGiWorld::bind(const ser::World* world) noexcept {
    world_ = world;
    stale_ = true;
}

AuthoredGiWorld::LoadedMesh* AuthoredGiWorld::mesh(const std::string& reference) noexcept {
    const auto found = meshes_.find(reference);
    if (found != meshes_.end()) {
        return found->second.get();
    }
    auto loaded = std::make_unique<LoadedMesh>();
    if (Status read = read_mesh_reference(project_, reference, *allocator_, loaded->data); !read) {
        mesh_failures_ += 1;
        std::fprintf(stderr, "gi source mesh '%s': %s\n", reference.c_str(), read.error().message);
        return nullptr;
    }
    return meshes_.emplace(reference, std::move(loaded)).first->second.get();
}

const import::StandardMaterial* AuthoredGiWorld::cooked(const std::string& reference) noexcept {
    const auto [entry, added] = cooked_.try_emplace(reference);
    std::optional<import::StandardMaterial>& kept = entry->second;
    if (added && !reference.empty() && !reference.ends_with(".cygraph")) {
        Array<u8> bytes(*allocator_);
        const std::string path = project_ + "/.cy/cooked/" + reference + ".cyasset";
        import::StandardMaterial material;
        if (assets::fs::read_whole(path.c_str(), bytes)) {
            const Expected<Span<const u8>, Error> payload =
                assets::read_cooked_payload(bytes.data(), bytes.size(), true);
            if (payload && import::read_cooked_material(*payload, material)) {
                kept = std::move(material);
            }
        }
    }
    return kept ? &*kept : nullptr;
}

bool AuthoredGiWorld::lets_light_by(const std::string& reference) noexcept {
    const import::StandardMaterial* const material = cooked(reference);
    return material != nullptr && light_goes_by(*material);
}

u32 AuthoredGiWorld::material(const std::string& reference) noexcept {
    const std::string name = reference.empty() ? std::string(kDefaultMaterial) : reference;
    const auto found = material_index_.find(name);
    if (found != material_index_.end()) {
        return found->second;
    }
    gi_world::IlluminationMaterial entry;
    entry.name = name;
    entry.albedo = kDefaultAlbedo;
    // A cooked standard material: its base colour and its emission, as the frame draws them.
    if (const import::StandardMaterial* const read = cooked(reference)) {
        const import::StandardMaterial& standard = *read;
        entry.albedo =
            Vec3{standard.base_colour[0], standard.base_colour[1], standard.base_colour[2]} *
            (1.0F - std::clamp(standard.metallic, 0.0F, 1.0F));
        entry.emission = Vec3{standard.emissive[0], standard.emissive[1], standard.emissive[2]};
        entry.roughness = standard.roughness;
    }
    const auto index = static_cast<u32>(scene_materials_.size());
    scene_materials_.push_back(std::move(entry));
    material_index_.emplace(name, index);
    return index;
}

std::optional<AuthoredGiWorld::Solid> AuthoredGiWorld::solid_part(
    const ser::WorldNode& node, const std::string& reference, const std::string& primary) noexcept {
    LoadedMesh* const loaded = reference.empty() ? nullptr : mesh(reference);
    if (loaded == nullptr) {
        return std::nullopt;
    }
    const ComponentReader slots(*world_, node, kSlotsType);
    const auto material_of = [&](u32 slot) {
        const std::string named = slots.text("slot_" + std::to_string(slot));
        return named.empty() ? primary : named;
    };
    // One material an object, the first that is not see-through.
    std::string worn = material_of(0);
    bool found = !lets_light_by(worn);
    const auto& sections = loaded->data.sections;
    u64 through = 0;
    for (usize section = 0; section < sections.size() && section < 64U; ++section) {
        const std::string named = material_of(sections[section].material);
        if (lets_light_by(named)) {
            through |= u64{1} << section;
        } else if (!found) {
            worn = named;
            found = true;
        }
    }
    if (!found) {
        return std::nullopt;
    }
    const std::string name =
        through == 0 ? reference : reference + "/solid" + std::to_string(through);
    const auto [entry, added] = mesh_index_.emplace(name, static_cast<u32>(scene_meshes_.size()));
    const Solid solid{entry->second, material(worn)};
    if (!added) {
        return solid;
    }
    Span<const u32> indices = loaded->data.indices.span();
    if (through != 0) {
        const auto [kept, unread] = loaded->solid.try_emplace(through);
        for (usize section = 0; unread && section < sections.size(); ++section) {
            if (section < 64U && ((through >> section) & 1U) != 0U) {
                continue;
            }
            const Span<const u32> part =
                indices.subspan(sections[section].first_index, sections[section].index_count);
            kept->second.insert(kept->second.end(), part.begin(), part.end());
        }
        indices = {kept->second.data(), kept->second.size()};
    }
    scene_meshes_.push_back(
        gi_world::IlluminationMesh{name, loaded->data.positions.span(), indices});
    const auto box = loaded->data.bounds();
    mesh_boxes_.push_back(Aabb::from_min_max(box.min, box.max));
    return solid;
}

void AuthoredGiWorld::read_row(const ser::WorldNode& node, Row& out) noexcept {
    out = Row{};
    out.node = node.identity;
    out.light = ComponentReader(*world_, node, kLightType).present();
    out.rules = ComponentReader(*world_, node, kSettingsType).present() ||
                ComponentReader(*world_, node, kVolumeType).present() ||
                ComponentReader(*world_, node, kEmissionType).present();
    const ComponentReader renderer(*world_, node, kMeshType);
    const std::string reference = renderer.text("mesh");
    out.solid = solid_part(node, reference, renderer.text("material"));
    if (!out.solid) {
        return;
    }
    out.movable = movable(*world_, node) || !mesh(reference)->data.skin.empty();
    if (const ComponentReader klass(*world_, node, kObjectType); klass.present()) {
        out.klass = class_keyword(klass.text("class"), out.has_class);
    }
}

void AuthoredGiWorld::gather() noexcept {
    scene_meshes_.clear();
    mesh_boxes_.clear();
    scene_materials_.clear();
    cooked_.clear();
    mesh_index_.clear();
    material_index_.clear();
    rows_.assign(world_->nodes().size(), Row{});
    for (usize row = 0; row < rows_.size(); ++row) {
        // One that is not shown may come to be, and is read before it does.
        if (world_->nodes()[row].live) {
            read_row(world_->nodes()[row], rows_[row]);
        }
    }
}

void AuthoredGiWorld::arrange_light(const ser::WorldNode& node, const Mat4& matrix) noexcept {
    const ComponentReader light(*world_, node, kLightType);
    // An area light's squares are appended; it is not also a point.
    gi::GiLight entry;
    if (!append_area_light(light, matrix, node.identity, scene_lights_, *allocator_) &&
        light_of(light, matrix, node.identity, entry)) {
        scene_lights_.push_back(entry);
    }
}

void AuthoredGiWorld::arrange_rules(const ser::WorldNode& node, const Mat4& matrix) noexcept {
    if (const ComponentReader settings(*world_, node, kSettingsType); settings.present()) {
        scene_.settings = read_settings(settings);
        has_settings_ = true;
    }
    if (const ComponentReader volume(*world_, node, kVolumeType); volume.present()) {
        scene_volumes_.push_back(read_volume(volume, matrix, node.identity));
    }
    if (const ComponentReader rule(*world_, node, kEmissionType); rule.present()) {
        const gi::EmitterOverride mode =
            keyword_of(rule.text("mode"), gi::EmitterOverride::Count, gi::emitter_override_name,
                       gi::EmitterOverride::Automatic);
        named_emission_.emplace_back(rule.text("material"), mode);
    }
}

Status AuthoredGiWorld::arrange() noexcept {
    scene_objects_.clear();
    scene_lights_.clear();
    scene_volumes_.clear();
    scene_emission_.clear();
    named_emission_.clear();
    scene_ = gi_world::IlluminationScene{};
    scene_.sky = sky_;
    has_settings_ = false;
    Array<Transform> stands(*allocator_);
    if (Status built = ser::world_transforms(*world_, stands); !built) {
        return built;
    }
    u64 standing = 0;
    const Span<const ser::WorldNode> nodes = world_->nodes().span();
    // Play makes copies of what there is, in rows of their own or in those of copies that went.
    rows_.resize(nodes.size());
    for (usize row = 0; row < nodes.size(); ++row) {
        const ser::WorldNode& node = nodes[row];
        if (!node.shown()) {
            continue;
        }
        Row& known = rows_[row];
        if (known.node != node.identity) {
            read_row(node, known);
        }
        if (known.solid) {
            standing = hash_combine(standing, node.identity);
        }
        if (std::ranges::binary_search(hidden_, node.identity)) {
            continue;
        }
        if (!known.solid && !known.light && !known.rules) {
            continue;
        }
        const Mat4 matrix = stands[row].to_matrix();
        if (known.rules) {
            arrange_rules(node, matrix);
        }
        if (known.light) {
            arrange_light(node, matrix);
        }
        if (known.solid) {
            scene_objects_.push_back({.node = node.identity,
                                      .mesh = known.solid->mesh,
                                      .material = known.solid->material,
                                      .transform = matrix,
                                      .movable = known.movable,
                                      .has_class = known.has_class,
                                      .klass = known.klass});
        }
    }
    arrivals_ += standing != standing_ ? 1U : 0U;
    standing_ = standing;
    for (const auto& [name, mode] : named_emission_) {
        const auto found =
            material_index_.find(name.empty() ? std::string(kDefaultMaterial) : name);
        if (found != material_index_.end()) {
            scene_emission_.push_back(gi_world::IlluminationEmission{found->second, mode});
        }
    }
    scene_.meshes = {scene_meshes_.data(), scene_meshes_.size()};
    scene_.materials = {scene_materials_.data(), scene_materials_.size()};
    scene_.objects = {scene_objects_.data(), scene_objects_.size()};
    scene_.lights = {scene_lights_.data(), scene_lights_.size()};
    scene_.volumes = {scene_volumes_.data(), scene_volumes_.size()};
    scene_.emission = {scene_emission_.data(), scene_emission_.size()};
    return ok();
}

void AuthoredGiWorld::prepare() noexcept {
    if (world_ == nullptr) {
        return;
    }
    gather();
    gi_world::IlluminationScene all;
    all.meshes = {scene_meshes_.data(), scene_meshes_.size()};
    if (Status prepared = gi_->prepare(all); !prepared) {
        std::fprintf(stderr, "gi: %s\n", prepared.error().message);
    }
}

gi_world::IlluminationWorld* AuthoredGiWorld::lit() noexcept {
    if (world_ == nullptr) {
        return nullptr;
    }
    if (stale_) {
        gather();
        if (Status arranged = arrange(); !arranged) {
            std::fprintf(stderr, "gi: %s\n", arranged.error().message);
            return nullptr;
        }
        if (scene_objects_.empty()) {
            return nullptr;
        }
        if (Status synced = gi_->sync(scene_); !synced) {
            std::fprintf(stderr, "gi: %s\n", synced.error().message);
            return nullptr;
        }
        stale_ = false;
    }
    return gi_->ready() ? gi_.get() : nullptr;
}

u32 AuthoredGiWorld::follow(Span<const u64> hidden) noexcept {
    hidden_.assign(hidden.begin(), hidden.end());
    if (stale_ || lit() == nullptr) {
        return 0;  // The next `lit` reads the world, without what is hidden.
    }
    Status followed = arrange();
    followed = followed ? gi_->follow(scene_) : followed;
    if (!followed) {
        std::fprintf(stderr, "gi: %s\n", followed.error().message);
        return 0;
    }
    return gi_->moved();
}

bool AuthoredGiWorld::lights_frame() noexcept {
    if (lit() == nullptr || !has_settings_) {
        return false;
    }
    // `exclusion_for()`'s answer, as the frame's composite reads it (`gi_gpu::gi_admission`): a
    // mode that keeps the dynamic sources out of every kind of surface lights nothing.
    const gi::GiMode mode = gi_->system().runtime_settings().mode;
    const u32 dynamic = gi::source_bit(gi::RadianceSource::RadianceCache);
    return (gi::exclusion_for(mode, false, false) & dynamic) == 0 ||
           (gi::exclusion_for(mode, true, false) & dynamic) == 0 ||
           (gi::exclusion_for(mode, false, true) & dynamic) == 0;
}

void AuthoredGiWorld::set_sky_radiance(Vec3 radiance) noexcept {
    gi::SkyTerm sky;
    sky.zenith = radiance;
    sky.horizon = radiance;
    sky.ground = radiance;
    sky.intensity = 1.0F;
    const auto same = [](Vec3 a, Vec3 b) noexcept {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    };
    if (same(sky.zenith, sky_.zenith) && same(sky.horizon, sky_.horizon) &&
        same(sky.ground, sky_.ground) && sky.intensity == sky_.intensity) {
        return;
    }
    sky_ = sky;
    scene_.sky = sky;
    if (gi_->ready()) {
        gi_->system().set_sky_term(sky);
    }
}

bool AuthoredGiWorld::advance(Vec3 eye, AuthoredGi& out) noexcept {
    gi_world::IlluminationWorld* found = lit();
    if (found == nullptr) {
        return false;
    }
    found->update(eye, 1);
    return current(out);
}

void AuthoredGiWorld::end_play() noexcept {
    if (gi_->ready()) {
        // The game's volumes end with it; the document's are the author's and stay.
        (void)gi_->system().set_volumes(gi::GiVolumeOwner::Game, {});
    }
    (void)follow({});
}

bool AuthoredGiWorld::current(AuthoredGi& out) noexcept {
    gi_world::IlluminationWorld* found = lit();
    if (found == nullptr) {
        return false;
    }
    out.system = &found->system();
    out.generation = found->rebuilds();
    out.roster = found->roster() + arrivals_;
    out.frame = found->frame();
    out.field_slice_height = found->bounds().center().y;
    out.bounds = found->bounds();
    return true;
}

gi::IlluminationClass AuthoredGiWorld::class_of(const Row& row, const Mat4& matrix) const noexcept {
    if (row.has_class) {
        return row.klass;
    }
    if (!row.movable || !row.solid) {
        return gi::IlluminationClass::Static;
    }
    return gi::classify_illumination(gi::ObjectMobility::Movable,
                                     gi::object_size_metres(mesh_boxes_[row.solid->mesh], matrix),
                                     gi_->system().settings().classification);
}

std::vector<NamedObject> AuthoredGiWorld::named_objects() const {
    std::vector<NamedObject> out;
    Array<Transform> stands(*allocator_);
    if (world_ == nullptr || !ser::world_transforms(*world_, stands)) {
        return out;
    }
    const Span<const ser::WorldNode> nodes = world_->nodes().span();
    for (u32 row = 0; row < rows_.size() && row < nodes.size(); ++row) {
        const Row& known = rows_[row];
        if (!nodes[row].shown() || !known.solid || known.node != nodes[row].identity) {
            continue;
        }
        NamedObject object{
            .row = row, .node = known.node, .instance = gi_->instance_of(known.node)};
        if (object.instance == 0U) {
            object.klass = class_of(known, stands[row].to_matrix());
        }
        out.push_back(object);
    }
    return out;
}

Status AuthoredGiWorld::volumes(std::vector<GiVolumeBox>& out) const noexcept {
    out.clear();
    if (world_ == nullptr) {
        return ok();
    }
    Array<Transform> stands(*allocator_);
    if (Status built = ser::world_transforms(*world_, stands); !built) {
        return built;
    }
    const Span<const ser::WorldNode> nodes = world_->nodes().span();
    for (usize row = 0; row < nodes.size(); ++row) {
        const ComponentReader volume(*world_, nodes[row], kVolumeType);
        if (nodes[row].shown() && volume.present()) {
            out.push_back(GiVolumeBox{nodes[row].identity,
                                      read_volume(volume, stands[row].to_matrix(), 0).bounds});
        }
    }
    return ok();
}

}  // namespace cy::sample::editor_window
