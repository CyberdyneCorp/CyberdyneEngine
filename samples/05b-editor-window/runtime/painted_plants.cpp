// SPDX-License-Identifier: MIT
#include "painted_plants.h"

#include <cy/core/math/scalar.h>
#include <cy/foliage/wind.h>
#include <cy/rendering/culling/lod.h>
#include <cy/rendering/foliage_surface/coverage_mips.h>
#include <cy/rendering/foliage_surface/level_fade.h>
#include <cy/rendering/material/standard.h>
#include <plant_images.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <utility>

namespace cy::sample::editor_window {
namespace {

namespace plants = ::sample::plants;
namespace surface = rendering::foliage;
using rendering::pipeline::InstanceTransform;

/// The scene's meshes are numbered from one, and there are never this many.
constexpr u32 kFirstIdentity = 0x4000U;
/// A plant is left out past this many of its own radii: it is then a few pixels high.
constexpr f32 kReachRadii = 400.0F;
/// Room for its sway.
constexpr Vec3 kSway{0.5F, 0.5F, 0.5F};
/// The wind of the third-person sample's hillside, at rest between gusts.
constexpr Vec3 kBreeze{2.6F, 0.0F, 1.5F};

/// `vegetation.cyplants`: where the variable says, beside this program, or in the build it came
/// from.
[[nodiscard]] std::string plants_file() {
    if (const char* named = std::getenv("CY_EDITOR_PLANTS"); named != nullptr) {
        return named;
    }
    std::error_code none;
    const std::filesystem::path program = std::filesystem::read_symlink("/proc/self/exe", none);
    const std::filesystem::path beside = program.parent_path() / "vegetation.cyplants";
    return std::filesystem::exists(beside, none) ? beside.string() : CY_COOKED_PLANTS;
}

[[nodiscard]] Vec3 at(const Mat4& matrix, Vec3 model) noexcept {
    return (matrix * Vec4{model.x, model.y, model.z, 1.0F}).xyz();
}

[[nodiscard]] Aabb placed_bounds(const Aabb& model, const Mat4& world) noexcept {
    Aabb out = Aabb::empty();
    for (u32 corner = 0; corner < 8U; ++corner) {
        const Vec3 from{(corner & 1U) != 0U ? model.max.x : model.min.x,
                        (corner & 2U) != 0U ? model.max.y : model.min.y,
                        (corner & 4U) != 0U ? model.max.z : model.min.z};
        const Vec3 to = at(world, from);
        out.min = cwise_min(out.min, to);
        out.max = cwise_max(out.max, to);
    }
    return out;
}

[[nodiscard]] InstanceTransform row_of(const Mat4& world, Vec3 eye, f32 wind_phase) noexcept {
    InstanceTransform row{};
    for (u32 column = 0; column < 4U; ++column) {
        row.row0[column] = world.at(0, column);
        row.row1[column] = world.at(1, column);
        row.row2[column] = world.at(2, column);
    }
    row.row0[3] -= eye.x;
    row.row1[3] -= eye.y;
    row.row2[3] -= eye.z;
    row.tint[0] = 1.0F;
    row.tint[1] = 1.0F;
    row.tint[2] = 1.0F;
    row.tint[3] = wind_phase;
    return row;
}

/// Whether `matrix` moves and does nothing else, which is all that grass can follow.
[[nodiscard]] bool only_moves(const Mat4& matrix) noexcept {
    for (u32 row = 0; row < 3U; ++row) {
        for (u32 column = 0; column < 3U; ++column) {
            if (std::fabs(matrix.at(row, column) - (row == column ? 1.0F : 0.0F)) > 1e-5F) {
                return false;
            }
        }
    }
    return true;
}

template <class T>
[[nodiscard]] Status push(Array<T>& out, std::initializer_list<T> values) noexcept {
    return out.append(Span<const T>(values.begin(), values.size()));
}

}  // namespace

PaintedPlants::PaintedPlants(Allocator& allocator, rhi::Device& device,
                             const PlantTables& tables) noexcept
    : allocator_(&allocator), device_(&device), tables_(tables), grass_(allocator) {}

PaintedPlants::~PaintedPlants() {
    surface_.destroy();
    grass_.destroy();
    for (const render::TextureHandle texture : textures_) {
        (void)tables_.textures->release(*tables_.server, texture);
        tables_.server->destroy_texture(texture);
    }
}

void PaintedPlants::report(const char* what, const char* why) noexcept {
    std::string line = std::string(what) + why;
    if (std::ranges::find(reported_, line) == reported_.end()) {
        std::fprintf(stderr, "editor foliage: %s\n", line.c_str());
        reported_.push_back(std::move(line));
    }
}

bool PaintedPlants::set(const foliage::PaintedFoliage* painted,
                        Span<const std::string> keys) noexcept {
    painted_ = painted;
    keys_.assign(keys.begin(), keys.end());
    revision_ = painted != nullptr ? painted->revision() : 0;
    if (painted == nullptr || painted->plant_count() == 0 || loaded() || refused_) {
        return false;
    }
    if (Status read = load(); !read) {
        refused_ = true;
        report("painted plants are not drawn: ", read.error().message);
        return false;
    }
    return true;
}

// --- Loading ------------------------------------------------------------------------------------

Status PaintedPlants::load() noexcept {
    if (device_->capabilities().native_shader_format() != rhi::ShaderFormat::Spirv) {
        return fail(ErrorCode::Unsupported, "the plants' shaders are compiled for Vulkan only");
    }
    if (Status read = plants::load_plant_set(file_.empty() ? plants_file() : file_, set_); !read) {
        return read;
    }
    if (!plants::samples_plant_blocks(device_->capabilities())) {
        if (Status decoded = plants::uncompress_images(set_); !decoded) {
            return decoded;
        }
    }
    std::vector<u32> slots;
    if (Status sent = load_textures(slots); !sent) {
        return sent;
    }
    if (Status made = load_materials({slots.data(), slots.size()}); !made) {
        return made;
    }
    build_models();
    return ok();
}

Status PaintedPlants::load_textures(std::vector<u32>& slots) noexcept {
    for (const plants::Image& image : set_.images) {
        render::TextureRecord record;
        record.name = Name::intern("painted plant");
        record.format = plants::texture_format(image);
        record.usage_class = render::TextureUsageClass::Color;
        record.width = image.width;
        record.height = image.height;
        record.mip_levels = static_cast<u8>(surface::mip_count(image.width, image.height));
        Expected<render::TextureHandle, Error> handle = tables_.server->create_texture(record);
        if (!handle) {
            return make_unexpected(handle.error());
        }
        textures_.push_back(*handle);
        const rendering::pipeline::TextureUpload sending{*handle,
                                                         {image.mips.data(), image.mips.size()}};
        if (Status sent = tables_.textures->upload(*tables_.server, {&sending, 1}); !sent) {
            return sent;
        }
        slots.push_back(tables_.textures->slot_of(*handle));
        if (slots.back() >= tables_.texture_limit) {
            return fail(ErrorCode::OutOfRange, "the frame's texture table has no room for them");
        }
    }
    return ok();
}

Status PaintedPlants::set_material(u32 slot, const plants::PlantLook& look,
                                   const plants::Material& material,
                                   Span<const u32> textures) const noexcept {
    const rendering::StandardParameters ids;
    const rendering::MaterialProgram& program = *tables_.program;
    rendering::MaterialTable& table = *tables_.materials;
    const Vec3 colour = material.leaf ? look.leaf_colour : Vec3{1.0F, 1.0F, 1.0F};
    Status set = table.set_color(program, slot, ids.base_color_factor,
                                 Vec4{colour.x, colour.y, colour.z, 1.0F});
    if (set) {
        set = table.set_float(program, slot, ids.roughness_factor,
                              material.leaf ? plants::kLeafRoughness : plants::kWoodRoughness);
    }
    if (set) {
        set = table.set_float(program, slot, ids.metallic_factor, 0.0F);
    }
    if (set && material.colour < textures.size()) {
        set = table.set_texture(program, slot, ids.base_color_texture, textures[material.colour]);
    }
    if (!set || !material.leaf) {
        return set;
    }
    const Vec3 through = look.transmission;
    set = table.set_float(program, slot, ids.alpha_cutoff, plants::kLeafCutoff);
    if (set) {
        set = table.set_color(program, slot, ids.subsurface_color,
                              Vec4{through.x, through.y, through.z, 1.0F});
    }
    if (set && material.normal < textures.size()) {
        set = table.set_texture(program, slot, ids.normal_texture, textures[material.normal]);
    }
    if (set && material.openness < textures.size()) {
        set = table.set_texture(program, slot, ids.detail_texture, textures[material.openness]);
    }
    return set;
}

Status PaintedPlants::load_materials(Span<const u32> textures) noexcept {
    std::vector<surface::WindResponse> responses(tables_.materials->capacity());
    u32 taken = 0;
    for (const plants::Species& species : set_.species) {
        const plants::PlantLook* look = plants::look_of(species.name);
        first_material_.push_back(tables_.first_material + taken);
        if (look == nullptr) {
            continue;
        }
        if (taken + species.materials.size() > tables_.material_count) {
            return fail(ErrorCode::OutOfRange, "the frame's material table has no room for them");
        }
        for (const plants::Material& material : species.materials) {
            const u32 slot = tables_.first_material + taken++;
            responses[slot] = look->wind;
            if (Status set = set_material(slot, *look, material, textures); !set) {
                return set;
            }
        }
    }
    const rendering::StandardParameters ids;
    const rendering::MaterialParameter* cutoff = tables_.program->find(ids.alpha_cutoff);
    const rendering::MaterialParameter* through = tables_.program->find(ids.subsurface_color);
    const rendering::MaterialParameter* normal = tables_.program->find(ids.normal_texture);
    const rendering::MaterialParameter* openness = tables_.program->find(ids.detail_texture);
    if (cutoff == nullptr || through == nullptr || normal == nullptr || openness == nullptr) {
        return fail(ErrorCode::NotFound, "the standard material lacks what a plant reads");
    }
    const surface::MaterialWords words{cutoff->offset / 4U, through->offset / 4U,
                                       normal->offset / 4U, openness->offset / 4U};
    return surface_.create(*device_, *tables_.pipelines, words,
                           {responses.data(), responses.size()});
}

void PaintedPlants::build_models() noexcept {
    u32 identity = kFirstIdentity;
    u32 first_index = 0;
    for (u32 which = 0; which < set_.species.size(); ++which) {
        const plants::Species& species = set_.species[which];
        for (const plants::Shape& shape : species.shapes) {
            Model model;
            model.species = which;
            model.first_identity = identity;
            model.bounds = Aabb::empty();
            for (usize level = 0; level < shape.levels.size(); ++level) {
                const plants::Level& from = shape.levels[level];
                render::MeshLod lod;
                lod.first_surface = static_cast<u32>(model.parts.size());
                lod.surface_count = static_cast<u32>(from.parts.size());
                lod.screen_coverage_threshold = plants::level_coverage(level, shape.levels.size());
                lod.triangle_count = from.triangles();
                model.level_parts.push_back(lod.first_surface);
                model.chain.push_back(lod);
                for (const plants::Part& part : from.parts) {
                    model.parts.push_back({first_material_[which] + part.material,
                                           first_index + part.first_index, part.index_count,
                                           species.materials[part.material].leaf});
                    for (u32 corner = 0; corner < part.index_count; ++corner) {
                        const Vec3 vertex =
                            species.vertices[species.indices[part.first_index + corner]].position;
                        model.bounds.min = cwise_min(model.bounds.min, vertex);
                        model.bounds.max = cwise_max(model.bounds.max, vertex);
                    }
                }
            }
            model.level_parts.push_back(static_cast<u32>(model.parts.size()));
            identity += 2U * static_cast<u32>(model.parts.size());
            models_.push_back(std::move(model));
        }
        first_index += static_cast<u32>(species.indices.size());
    }
}

Status PaintedPlants::append(const PlantStreams& streams) noexcept {
    const auto base_index = static_cast<u32>(streams.indices->size());
    const u32 shifted = base_index - appended_at_;
    appended_at_ = base_index;
    for (Model& model : models_) {
        for (Part& part : model.parts) {
            part.first_index += shifted;
        }
    }
    for (u32 which = 0; which < set_.species.size(); ++which) {
        const plants::Species& species = set_.species[which];
        const auto offset = static_cast<i32>(streams.positions->size() / 3U);
        for (Model& model : models_) {
            model.vertex_offset = model.species == which ? offset : model.vertex_offset;
        }
        for (const plants::Vertex& vertex : species.vertices) {
            u16 normal[4];
            Vec2 place;
            surface::pack_place(vertex.normal, vertex.place, normal, place);
            Status kept =
                push(*streams.positions, {vertex.position.x, vertex.position.y, vertex.position.z});
            kept = kept ? streams.normals->append(Span<const u16>(normal, 4)) : kept;
            kept = kept ? push(*streams.uvs, {vertex.uv.x, vertex.uv.y}) : kept;
            kept = kept ? push(*streams.places, {place.x, place.y}) : kept;
            if (!kept) {
                return kept;
            }
        }
        if (Status kept = streams.indices->append({species.indices.data(), species.indices.size()});
            !kept) {
            return kept;
        }
    }
    return ok();
}

// --- Placing ------------------------------------------------------------------------------------

void PaintedPlants::stand_cluster(const foliage::PaintedFoliage::Cluster& cluster,
                                  const std::vector<u32>& first_model,
                                  const Mat4& terrain) noexcept {
    const Span<const foliage::PaintSpecies> species = painted_->species();
    for (const foliage::FoliageInstance& plant : cluster.plants.instances()) {
        const foliage::SpeciesId id = cluster.plants.species_at(plant.species_slot);
        const auto found = std::ranges::find_if(
            species, [id](const foliage::PaintSpecies& known) { return known.id == id; });
        const auto which = static_cast<usize>(found - species.begin());
        if (found == species.end() || first_model[which] >= models_.size()) {
            continue;
        }
        const u32 first = first_model[which];
        const auto shapes = static_cast<u32>(set_.species[models_[first].species].shapes.size());
        const world::WorldVec3d stands = cluster.plants.bounds().decode(plant);
        const f32 yaw = foliage::yaw_radians(plant);
        const f32 scale = foliage::PaintedFoliage::scale_of(*found, plant);
        Standing out;
        out.model = first + (plant.variation % shapes);
        out.world = terrain * plants::plant_placement(
                                  Vec3{static_cast<f32>(stands.x), static_cast<f32>(stands.y),
                                       static_cast<f32>(stands.z)},
                                  foliage::tilt_x_radians(plant), foliage::tilt_z_radians(plant),
                                  yaw, scale);
        out.bounds = placed_bounds(models_[out.model].bounds, out.world);
        out.radius = length(out.bounds.max - out.bounds.min) * 0.5F;
        out.wind_phase = surface::instance_phase(yaw);
        bounds_.min = cwise_min(bounds_.min, out.bounds.min);
        bounds_.max = cwise_max(bounds_.max, out.bounds.max);
        standing_.push_back(out);
    }
}

void PaintedPlants::stand(const Mat4& terrain) noexcept {
    if (stood_revision_ == revision_ && stood_on_ == terrain) {
        return;
    }
    stood_revision_ = revision_;
    stood_on_ = terrain;
    standing_.clear();
    bounds_ = Aabb::empty();
    std::vector<u32> first_model(keys_.size(), ~u32{0});
    for (usize key = 0; key < keys_.size(); ++key) {
        const plants::Species* species = set_.find(keys_[key].c_str());
        const auto found = std::ranges::find_if(
            models_, [&](const Model& model) { return species == &set_.species[model.species]; });
        if (species != nullptr && found != models_.end()) {
            first_model[key] = static_cast<u32>(found - models_.begin());
        } else if (!painted_->species()[key].grass && painted_->counts()[key].grown != 0) {
            report("this build has no plant called ", keys_[key].c_str());
        }
    }
    for (const foliage::PaintedFoliage::Cluster& cluster : painted_->clusters()) {
        stand_cluster(cluster, first_model, terrain);
    }
}

void PaintedPlants::choose(Vec3 eye) noexcept {
    placed_.clear();
    const auto away = [this, eye](u32 plant) noexcept {
        return length_squared(standing_[plant].bounds.center() - eye);
    };
    for (u32 plant = 0; plant < standing_.size(); ++plant) {
        const f32 reach = standing_[plant].radius * kReachRadii;
        if (away(plant) <= reach * reach) {
            placed_.push_back(plant);
        }
    }
    drawn_.over_capacity = 0;
    if (placed_.size() > kCapacity) {
        drawn_.over_capacity = static_cast<u32>(placed_.size()) - kCapacity;
        std::ranges::nth_element(placed_, placed_.begin() + kCapacity, {}, away);
        placed_.resize(kCapacity);
        std::ranges::sort(placed_);
        report("more plants are painted in view than one frame draws; ",
               "the farthest are left out");
    }
}

Status PaintedPlants::place(const FoliageView& view, const Mat4& terrain, u32 first_row,
                            rendering::SpatialIndex& index, Array<InstanceTransform>& rows,
                            Array<u64>& identities) noexcept {
    view_ = view;
    first_row_ = first_row;
    placed_.clear();
    drawn_ = {};
    if (painted_ == nullptr || !loaded()) {
        return ok();
    }
    stand(terrain);
    choose(view.eye);
    drawn_.plants = static_cast<u32>(standing_.size());
    drawn_.placed = static_cast<u32>(placed_.size());
    for (u32 slot = 0; slot < placed_.size(); ++slot) {
        const Standing& plant = standing_[placed_[slot]];
        rendering::SpatialEntry entry;
        entry.bounds = plant.bounds;
        entry.stable_id = (u64{1} << 62U) + placed_[slot];
        entry.gpu_slot = first_row + slot;
        entry.radius = plant.radius;
        if (Expected<u32, Error> held = index.insert(entry); !held) {
            return make_unexpected(held.error());
        }
        if (Status kept = rows.push_back(row_of(plant.world, view.eye, plant.wind_phase)); !kept) {
            return kept;
        }
        if (Status named = identities.push_back(entry.stable_id); !named) {
            return named;
        }
    }
    return ok();
}

// --- A frame ------------------------------------------------------------------------------------

Status PaintedPlants::prepare(u32 slot, const FoliageView& view, const Mat4& terrain,
                              rendering::pipeline::FrameRecorder& recorder) noexcept {
    const f32 seconds = std::fmod(view.seconds, foliage::kWindPeriodSeconds);
    if (loaded()) {
        surface_.place(slot, {.wind = kBreeze, .seconds = seconds});
    }
    grass_grows_ = false;
    if (painted_ == nullptr || painted_->grass().size() == 0 || grass_refused_) {
        return ok();
    }
    const auto refuse = [this](const char* why) noexcept {
        grass_refused_ = true;
        report("painted grass is not drawn: ", why);
        return ok();
    };
    if (!grass_.ready()) {
        const foliage::GrassChoice choice =
            foliage::choose_grass(foliage::GrassTier::High, device_->capabilities());
        if (choice.tier == foliage::GrassTier::Off) {
            return refuse(choice.reason);
        }
        grass_input_.tier = foliage::grass_tier_settings(choice.tier);
        foliage::GrassRendererDescription description;
        description.max_blades = grass_input_.tier.budget.max_blades;
        if (Status made = grass_.create(*device_, *tables_.pipelines, description); !made) {
            return refuse(made.error().message);
        }
        grass_input_.time_seconds = seconds;
    }
    if (!only_moves(terrain)) {
        report("painted grass is not drawn: ", "the terrain is turned or scaled");
        return ok();
    }
    // The field is in metres from the terrain's corner, so the eye is too.
    const Vec3 eye = view.eye - at(terrain, Vec3{0.0F, 0.0F, 0.0F});
    foliage::CullView& cull = grass_input_.view;
    cull.eye = world::WorldVec3d{static_cast<f64>(eye.x), static_cast<f64>(eye.y),
                                 static_cast<f64>(eye.z)};
    const Frustum frustum = Frustum::from_view_projection(view.relative_to_clip);
    cull.plane_count = Frustum::kCount;
    for (u32 plane = 0; plane < cull.plane_count; ++plane) {
        const Vec3 normal = frustum.planes[plane].normal;
        cull.planes[plane][0] = static_cast<f64>(normal.x);
        cull.planes[plane][1] = static_cast<f64>(normal.y);
        cull.planes[plane][2] = static_cast<f64>(normal.z);
        cull.planes[plane][3] = static_cast<f64>(frustum.planes[plane].d - dot(normal, eye));
    }
    grass_input_.field = &painted_->grass();
    grass_input_.previous_wind = kBreeze;
    grass_input_.previous_time_seconds =
        seconds >= grass_input_.time_seconds ? grass_input_.time_seconds : seconds;
    grass_input_.wind = kBreeze;
    grass_input_.time_seconds = seconds;
    grass_input_.pixel_at_one_metre =
        2.0F * std::tan(view.fov_y_radians * 0.5F) / static_cast<f32>(view.height);
    if (Status planned = grass_.prepare(slot, grass_input_); !planned) {
        return planned;
    }
    drawn_.grass_patches = grass_.planned().patches_expanded;
    grass_grows_ = true;
    return grass_.extend(recorder);
}

Status PaintedPlants::declare(rendering::RenderGraph& graph) noexcept {
    return grass_grows_ ? grass_.declare(graph) : ok();
}

Span<const rendering::FrameResourceRead> PaintedPlants::reads() const noexcept {
    return grass_grows_ ? grass_.reads() : Span<const rendering::FrameResourceRead>();
}

void PaintedPlants::add_surfaces(const Model& model, u32 level, u32 fade, bool shadow) noexcept {
    for (u32 part = model.level_parts[level]; part < model.level_parts[level + 1U]; ++part) {
        rendering::DrawSurface drawn;
        drawn.material = model.parts[part].material;
        drawn.mesh =
            model.first_identity + part + (shadow ? static_cast<u32>(model.parts.size()) : 0U);
        drawn.surface = part;
        drawn.parameter_offset = fade;
        drawn.set_flags = shadow ? u32{render::kInstanceShadowOnly} : 0U;
        drawn.clear_flags = shadow ? 0U : u32{render::kInstanceCastsShadow};
        surfaces_.push_back(drawn);
    }
}

Span<const rendering::DrawSurface> PaintedPlants::surfaces(
    const rendering::VisibleInstance& visible) noexcept {
    surfaces_.clear();
    Standing& plant = standing_[placed_[visible.gpu_slot - first_row_]];
    const Model& model = models_[plant.model];
    rendering::LodSettings settings;
    settings.cross_fade_band = plants::kLevelFadeBand;
    // By distance and not by depth, so that turning the camera changes no level.
    const f32 coverage = rendering::screen_coverage(
        plant.radius, length(plant.bounds.center() - view_.eye), view_.fov_y_radians);
    const surface::LevelChoice choice = surface::choose_levels(
        {model.chain.data(), model.chain.size()}, coverage, settings, plant.level);
    const Aabb room{plant.bounds.min - kSway, plant.bounds.max + kSway};
    const bool seen = view_.frustum.intersects(room);
    // One level coarser casts the same shadow: a texel of the map is wider than the difference.
    const u32 last = static_cast<u32>(model.chain.size()) - 1U;
    for (u32 draw = 0; draw < choice.count; ++draw) {
        const surface::LevelDraw& level = choice.draws[draw];
        if (seen) {
            add_surfaces(model, level.level, level.fade, false);
        }
        add_surfaces(model, std::min(level.level + 1U, last), level.fade, true);
    }
    return {surfaces_.data(), surfaces_.size()};
}

bool PaintedPlants::geometry(const render::DrawItem& item, rhi::BufferHandle indices,
                             rendering::pipeline::DrawGeometry& out) const noexcept {
    const Model& model = models_[standing_[placed_[item.instance_slot - first_row_]].model];
    if (item.surface >= model.parts.size()) {
        return false;
    }
    const Part& part = model.parts[item.surface];
    out.indices = indices;
    out.wide_indices = true;
    out.first_index = part.first_index;
    out.index_count = part.index_count;
    out.vertex_offset = model.vertex_offset;
    return true;
}

bool PaintedPlants::select(rendering::pipeline::FramePipelineKind kind,
                           const render::DrawItem& item,
                           rendering::pipeline::DrawPipelineSelection& out) const noexcept {
    const Model& model = models_[standing_[placed_[item.instance_slot - first_row_]].model];
    return item.surface < model.parts.size() &&
           surface_.select(kind, model.parts[item.surface].leaf, out);
}

}  // namespace cy::sample::editor_window
