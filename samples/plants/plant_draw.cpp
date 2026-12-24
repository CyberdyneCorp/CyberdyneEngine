// SPDX-License-Identifier: MIT
// plant_draw.cpp — see plant_draw.h.

#include "plant_draw.h"

#include <cy/rendering/foliage_surface/level_fade.h>
#include <cy/rendering/material/standard.h>

#include <algorithm>
#include <cmath>
#include <utility>

#include "breeze.h"

namespace sample::plants {
namespace {

namespace foliage = cy::rendering::foliage;
namespace rendering = cy::rendering;
using cy::f32;
using cy::i32;
using cy::Status;
using cy::u16;
using cy::u32;
using cy::usize;
using cy::Vec2;
using cy::Vec3;
using cy::Vec4;

constexpr Kind kKinds[] = {
    {"pine", "fir", Vec3{1.7F, 1.7F, 1.7F}, Vec3{0.30F, 0.42F, 0.12F}, {0.035F, 0.35F, 4U}},
    {"oak", "broadleaf", Vec3{1.7F, 1.7F, 1.7F}, Vec3{0.55F, 0.70F, 0.20F}, {0.030F, 0.25F, 4U}},
    {"bush", "shrub", Vec3{1.7F, 1.7F, 1.7F}, Vec3{0.50F, 0.65F, 0.20F}, {0.020F, 0.20F, 4U}},
    {"fern", "fern", Vec3{1.7F, 1.7F, 1.7F}, Vec3{0.50F, 0.70F, 0.20F}, {0.012F, 0.10F, 4U}},
};
constexpr f32 kLeafRoughness = 0.85F;
constexpr f32 kWoodRoughness = 0.90F;
/// The share of the screen's height a plant's bounding sphere covers while each level is drawn,
/// finest first; the last is whatever is smaller.
constexpr f32 kLevelCoverage[] = {0.45F, 0.11F};
/// The width of a cross-fade as a share of its threshold: a metre or two of a walk.
constexpr f32 kLevelFadeBand = 0.18F;

/// A short chain — a fern's — goes from its finest straight to its card.
[[nodiscard]] f32 level_coverage(usize level, usize levels) noexcept {
    const usize last = std::size(kLevelCoverage) - 1U;
    return kLevelCoverage[std::min(level + (std::size(kLevelCoverage) + 1U - levels), last)];
}

[[nodiscard]] const Kind* kind_for_plant(const std::string& plant) noexcept {
    const auto* found =
        std::ranges::find_if(kKinds, [&plant](const Kind& kind) { return plant == kind.plant; });
    return found == std::end(kKinds) ? nullptr : found;
}

/// The frame's table with the program that says where its parameters are.
struct MaterialWriter {
    const rendering::MaterialProgram& program;
    rendering::MaterialTable& table;

    [[nodiscard]] Status surface(u32 slot, Vec3 colour, f32 roughness, u32 texture) const noexcept {
        const rendering::StandardParameters ids;
        Status set = rendering::apply_standard_defaults(program, table, slot, ids);
        if (set) {
            set = table.set_color(program, slot, ids.base_color_factor,
                                  Vec4{colour.x, colour.y, colour.z, 1.0F});
        }
        if (set) {
            set = table.set_float(program, slot, ids.roughness_factor, roughness);
        }
        if (set) {
            set = table.set_float(program, slot, ids.metallic_factor, 0.0F);
        }
        if (set) {
            set = table.set_color(program, slot, ids.emission_color, Vec4{0.0F, 0.0F, 0.0F, 1.0F});
        }
        return set ? table.set_texture(program, slot, ids.base_color_texture, texture) : set;
    }

    [[nodiscard]] Status leaf(u32 slot, Vec3 through, u32 detail) const noexcept {
        const rendering::StandardParameters ids;
        Status set = table.set_float(program, slot, ids.alpha_cutoff, kLeafCutoff);
        if (set) {
            set = table.set_color(program, slot, ids.subsurface_color,
                                  Vec4{through.x, through.y, through.z, 1.0F});
        }
        return set ? table.set_texture(program, slot, ids.normal_texture, detail) : set;
    }
};

[[nodiscard]] Status write_material(const MaterialWriter& writer, u32 slot, const Kind& kind,
                                    const Material& material, cy::Span<const u32> images) noexcept {
    const Vec3 colour = material.leaf ? kind.leaf_colour : Vec3{1.0F, 1.0F, 1.0F};
    const f32 roughness = material.leaf ? kLeafRoughness : kWoodRoughness;
    Status set = writer.surface(slot, colour, roughness, images[material.colour]);
    return set && material.leaf ? writer.leaf(slot, kind.transmission, images[material.detail])
                                : set;
}

void add_draws(const Mesh& mesh, u32 level, u32 fade, bool caster,
               std::vector<rendering::DrawSurface>& out) {
    for (u32 part = mesh.level_parts[level]; part < mesh.level_parts[level + 1U]; ++part) {
        rendering::DrawSurface surface;
        surface.material = mesh.parts[part].material;
        surface.mesh = mesh.first_identity + part;
        surface.surface = part;
        surface.parameter_offset = fade;
        surface.blend = cy::render::BlendMode::Opaque;
        if (caster) {
            // Identities past the picture's, so that neither breaks the other's runs.
            surface.mesh += static_cast<u32>(mesh.parts.size());
            surface.set_flags = cy::render::kInstanceShadowOnly;
        } else {
            surface.clear_flags = cy::render::kInstanceCastsShadow;
        }
        out.push_back(surface);
    }
}

/// `coverage`, or what keeps a plant clear of the fade below `coarsest` where that is more.
[[nodiscard]] f32 coverage_down_to(const Mesh& mesh, f32 coverage, u32 coarsest) noexcept {
    if (coarsest + 1U >= mesh.chain.size() || coarsest == ~0U) {
        return coverage;
    }
    const f32 threshold = mesh.chain[coarsest].screen_coverage_threshold;
    return std::max(coverage, threshold * (1.0F + (2.0F * kLevelFadeBand)));
}

}  // namespace

const Kind* kind_of(const std::string& species) noexcept {
    const auto* found = std::ranges::find_if(
        kKinds, [&species](const Kind& kind) { return species == kind.species; });
    return found == std::end(kKinds) ? nullptr : found;
}

void choose_draws(const Mesh& mesh, f32 coverage, Sight sight, const Detail& detail, u32& level,
                  std::vector<rendering::DrawSurface>& out) {
    rendering::LodSettings settings;
    settings.cross_fade_band = kLevelFadeBand;
    const foliage::LevelChoice choice = foliage::choose_levels(
        cy::Span<const cy::render::MeshLod>(mesh.chain.data(), mesh.chain.size()),
        coverage_down_to(mesh, coverage * detail.coverage_scale, detail.coarsest), settings, level);
    out.clear();
    for (u32 draw = 0; sight.on_screen && draw < choice.count; ++draw) {
        add_draws(mesh, choice.draws[draw].level, choice.draws[draw].fade, false, out);
    }
    // A coarser level casts the same shadow, and fades with the level on screen.
    const u32 last = static_cast<u32>(mesh.chain.size()) - 1U;
    for (u32 draw = 0; sight.casts && draw < choice.count; ++draw) {
        add_draws(mesh, std::min(choice.draws[draw].level + detail.shadow_coarser, last),
                  choice.draws[draw].fade, true, out);
    }
}

Vec3 scale_to_fill(Vec3 low, Vec3 high, Vec3 other_low, Vec3 other_high) noexcept {
    const Vec3 size = high - low;
    const Vec3 other = other_high - other_low;
    // Both stand at y = 0: what is below it is in the ground.
    const f32 height = other_high.y / std::max(high.y, 1e-3F);
    const f32 breadth = std::sqrt((other.x * other.z) / std::max(size.x * size.z, 1e-6F));
    return Vec3{breadth, height, breadth};
}

Status PlantDraw::load(const std::string& path) {
    if (Status read = load_plant_set(path, set_); !read) {
        return read;
    }
    materials_.clear();
    for (const Species& species : set_.species) {
        materials_.emplace_back(species.materials.size(), 0U);
    }
    return cy::ok();
}

u32 PlantDraw::material_count() const noexcept {
    usize count = 0;
    for (const Species& species : set_.species) {
        count += species.materials.size();
    }
    return static_cast<u32>(count);
}

const Species* PlantDraw::drawn_as(const std::string& species) const noexcept {
    const Kind* kind = kind_of(species);
    return kind == nullptr ? nullptr : set_.find(kind->plant);
}

Status PlantDraw::create(cy::rhi::Device& device,
                         const rendering::pipeline::FramePipelines& pipelines,
                         const rendering::MaterialProgram& program, rendering::MaterialTable& table,
                         cy::Span<const u32> images) noexcept {
    if (set_.species.empty()) {
        return cy::ok();
    }
    const MaterialWriter writer{program, table};
    std::vector<foliage::WindResponse> responses(table.capacity());
    for (usize which = 0; which < set_.species.size(); ++which) {
        const Species& species = set_.species[which];
        const Kind* kind = kind_for_plant(species.name);
        if (kind == nullptr) {
            continue;
        }
        for (usize at = 0; at < species.materials.size(); ++at) {
            const cy::Expected<u32, cy::Error> slot = table.allocate();
            if (!slot) {
                return cy::make_unexpected(slot.error());
            }
            materials_[which][at] = *slot;
            responses[*slot] = kind->wind;
            if (Status set = write_material(writer, *slot, *kind, species.materials[at], images);
                !set) {
                return set;
            }
        }
    }
    const rendering::StandardParameters ids;
    const rendering::MaterialParameter* cutoff = program.find(ids.alpha_cutoff);
    const rendering::MaterialParameter* through = program.find(ids.subsurface_color);
    const rendering::MaterialParameter* detail = program.find(ids.normal_texture);
    if (cutoff == nullptr || through == nullptr || detail == nullptr) {
        return cy::fail(cy::ErrorCode::NotFound,
                        "the standard material lacks a parameter a plant reads");
    }
    const foliage::MaterialWords words{cutoff->offset / 4U, through->offset / 4U,
                                       detail->offset / 4U};
    return surface_.create(
        device, pipelines, words,
        cy::Span<const foliage::WindResponse>(responses.data(), responses.size()));
}

std::vector<Mesh> PlantDraw::append(const std::string& species, const Streams& streams) {
    std::vector<Mesh> out;
    const Species* drawn = drawn_as(species);
    if (drawn == nullptr) {
        return out;
    }
    const std::vector<u32>& slots = materials_[static_cast<usize>(drawn - set_.species.data())];
    const auto vertex_offset = static_cast<i32>(streams.positions->size());
    for (const Vertex& vertex : drawn->vertices) {
        u16 packed[4];
        Vec2 place;
        foliage::pack_place(vertex.normal, vertex.place, packed, place);
        streams.positions->push_back(vertex.position);
        streams.normals->insert(streams.normals->end(), packed, packed + 4);
        streams.uvs->push_back(vertex.uv);
        streams.places->push_back(place);
    }
    for (const Shape& shape : drawn->shapes) {
        out.push_back(make_mesh(*drawn, shape, cy::Span<const u32>(slots.data(), slots.size()),
                                vertex_offset, streams));
    }
    return out;
}

Mesh PlantDraw::make_mesh(const Species& species, const Shape& shape, cy::Span<const u32> materials,
                          i32 vertex_offset, const Streams& streams) {
    Mesh mesh;
    mesh.vertex_offset = vertex_offset;
    mesh.low = Vec3{1e9F, 1e9F, 1e9F};
    mesh.high = Vec3{-1e9F, -1e9F, -1e9F};
    for (usize level = 0; level < shape.levels.size(); ++level) {
        const Level& from = shape.levels[level];
        cy::render::MeshLod lod;
        lod.first_surface = static_cast<u32>(mesh.parts.size());
        lod.surface_count = static_cast<u32>(from.parts.size());
        lod.screen_coverage_threshold =
            level + 1U < shape.levels.size() ? level_coverage(level, shape.levels.size()) : 0.0F;
        lod.triangle_count = from.triangles();
        mesh.level_parts.push_back(lod.first_surface);
        mesh.chain.push_back(lod);
        for (const Part& part : from.parts) {
            mesh.parts.push_back(DrawPart{static_cast<u32>(streams.indices->size()),
                                          part.index_count, materials[part.material],
                                          species.materials[part.material].leaf});
            for (u32 corner = 0; corner < part.index_count; ++corner) {
                const u32 vertex = species.indices[part.first_index + corner];
                streams.indices->push_back(vertex);
                mesh.low = cy::cwise_min(mesh.low, species.vertices[vertex].position);
                mesh.high = cy::cwise_max(mesh.high, species.vertices[vertex].position);
            }
        }
    }
    mesh.level_parts.push_back(static_cast<u32>(mesh.parts.size()));
    mesh.first_identity = next_identity_;
    next_identity_ += 2U * static_cast<u32>(mesh.parts.size());
    return mesh;
}

void PlantDraw::place_wind(u32 slot, cy::u64 frame) noexcept {
    if (!surface_.ready()) {
        return;
    }
    const Breeze breeze = breeze_at(frame);
    foliage::WindFrame wind;
    wind.seconds = breeze.seconds;
    wind.wind = breeze.wind;
    surface_.place(slot, wind);
}

}  // namespace sample::plants
