// SPDX-License-Identifier: MIT
// map_cook.cpp — the RTS test map's cook. See map_cook.h.

#include "map_cook.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/package.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/environment/field.h>
#include <cy/environment/store.h>
#include <cy/foliage/placement.h>
#include <cy/foliage/species.h>
#include <cy/terrain/region.h>
#include <cy/terrain/stack.h>
#include <cy/terrain/surface.h>
#include <cy/world/coordinates.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "map_compress.h"
#include "map_ground.h"
#include "map_meshes.h"
#include "map_source.h"

namespace sample::rts::map {
namespace {

using cy::i32;
using cy::Status;
using cy::usize;
namespace terrain = cy::terrain;
namespace foliage = cy::foliage;

/// The terrain identity the region's tiles carry, so they cannot collide with a runtime terrain's.
constexpr u32 kRegionTerrain = 0x13A1;
/// The build id the package's manifest names: the cook's own version, never a time.
constexpr const char* kBuildId = "rts-map-cook/1";
/// Foliage clusters a side: 32 m clusters over the 128 m map.
constexpr f32 kClusterMetres = 32.0F;

[[nodiscard]] f64 elapsed_ms(std::chrono::steady_clock::time_point since) noexcept {
    return std::chrono::duration<f64, std::milli>(std::chrono::steady_clock::now() - since).count();
}

// --- The terrain ---------------------------------------------------------------------------------

/// What the stack's evaluation left, kept for the bake and the foliage.
struct TerrainCook {
    explicit TerrainCook(cy::Allocator& allocator, const terrain::RegionDescription& region,
                         u64 seed)
        : layout(terrain::region_layout(region)),
          stack(allocator, layout, seed),
          store(allocator, layout),
          heights(store, nullptr),
          query(allocator) {}

    terrain::TileLayout layout;
    terrain::ModifierStack stack;
    terrain::TerrainStore store;
    terrain::HeightfieldSource heights;
    terrain::TerrainQuery query;
};

[[nodiscard]] terrain::TerrainBounds box_around(const std::vector<Vec2>& points, f32 ox,
                                                f32 oz) noexcept {
    terrain::TerrainBounds bounds{1e30, 1e30, -1e30, -1e30};
    for (const Vec2& point : points) {
        bounds.min_x = std::min(bounds.min_x, static_cast<f64>(point.x - ox));
        bounds.min_z = std::min(bounds.min_z, static_cast<f64>(point.y - oz));
        bounds.max_x = std::max(bounds.max_x, static_cast<f64>(point.x - ox));
        bounds.max_z = std::max(bounds.max_z, static_cast<f64>(point.y - oz));
    }
    return bounds;
}

/// One source step as the engine's modifier, in the region's own metres.
[[nodiscard]] Status add_modifier(const MapSource& source, const SourceModifier& step,
                                  terrain::ModifierStack& stack) {
    const f32 ox = source.origin_x;
    const f32 oz = source.origin_z;
    terrain::Modifier modifier;
    modifier.kind = step.kind;
    modifier.name = terrain::modifier_kind_name(step.kind);
    switch (step.kind) {
        case terrain::ModifierKind::Noise:
            modifier.period = step.numbers[0];
            modifier.amplitude = step.numbers[1];
            modifier.iterations = static_cast<u32>(step.numbers[2]);
            modifier.bounds = terrain::TerrainBounds{0.0, 0.0, static_cast<f64>(source.size),
                                                     static_cast<f64>(source.size)};
            break;
        case terrain::ModifierKind::Crater: {
            const f64 cx = static_cast<f64>(step.numbers[0] - ox);
            const f64 cz = static_cast<f64>(step.numbers[1] - oz);
            const auto r = static_cast<f64>(step.numbers[2]);
            modifier.bounds = terrain::TerrainBounds{cx - r, cz - r, cx + r, cz + r};
            modifier.amplitude = step.numbers[3];
            break;
        }
        case terrain::ModifierKind::Flatten:
            modifier.bounds = terrain::TerrainBounds{
                static_cast<f64>(step.numbers[0] - ox), static_cast<f64>(step.numbers[1] - oz),
                static_cast<f64>(step.numbers[2] - ox), static_cast<f64>(step.numbers[3] - oz)};
            modifier.height = step.numbers[4];
            break;
        case terrain::ModifierKind::RoadSpline:
            modifier.period = step.numbers[0];
            modifier.height = 0.0F;
            modifier.layer = step.layer;
            modifier.suppresses_foliage = true;
            modifier.bounds = box_around(step.points, ox, oz);
            modifier.radius = step.numbers[0];
            break;
        case terrain::ModifierKind::Brush:
            modifier.brush = step.brush;
            modifier.name = terrain::brush_op_name(step.brush);
            modifier.radius = step.numbers[0];
            modifier.amplitude = step.numbers[1];
            modifier.falloff = step.numbers[2];
            modifier.iterations = step.brush == terrain::BrushOp::Smooth
                                      ? static_cast<u32>(step.numbers[3])
                                      : terrain::kBrushSmoothPasses;
            modifier.height = step.brush == terrain::BrushOp::Flatten ? step.numbers[3] : 0.0F;
            modifier.layer = step.layer;
            break;
        default:
            return cy::fail(cy::ErrorCode::Unsupported, "a map modifier the cook does not convert");
    }
    cy::Expected<u32, cy::Error> added = stack.add(modifier);
    if (!added) {
        return cy::make_unexpected(added.error());
    }
    if (step.kind == terrain::ModifierKind::RoadSpline) {
        std::vector<terrain::TerrainPoint> points;
        points.reserve(step.points.size());
        for (const Vec2& point : step.points) {
            points.push_back(terrain::TerrainPoint{static_cast<f64>(point.x - ox),
                                                   static_cast<f64>(point.y - oz)});
        }
        return stack.add_spline(
            *added, cy::Span<const terrain::TerrainPoint>(points.data(), points.size()));
    }
    if (step.kind == terrain::ModifierKind::Brush) {
        std::vector<terrain::BrushPoint> dabs;
        dabs.reserve(step.points.size());
        for (const Vec2& point : step.points) {
            dabs.push_back(terrain::BrushPoint{static_cast<f64>(point.x - ox),
                                               static_cast<f64>(point.y - oz), 1.0F});
        }
        // A stroke's dabs a third of a radius apart, as the editor's stroke recorder spaces them:
        // the source lists the corners of a stroke, the brush paints the path between them.
        std::vector<terrain::BrushPoint> path;
        const f64 step_metres = std::max(0.5, static_cast<f64>(modifier.radius) / 3.0);
        for (usize index = 0; index < dabs.size(); ++index) {
            path.push_back(dabs[index]);
            if (index + 1 == dabs.size()) {
                break;
            }
            const f64 dx = dabs[index + 1].x - dabs[index].x;
            const f64 dz = dabs[index + 1].z - dabs[index].z;
            const f64 length = std::sqrt((dx * dx) + (dz * dz));
            const auto steps = static_cast<u32>(length / step_metres);
            for (u32 at = 1; at < steps; ++at) {
                const f64 t = static_cast<f64>(at) / static_cast<f64>(steps);
                path.push_back(
                    terrain::BrushPoint{dabs[index].x + (dx * t), dabs[index].z + (dz * t), 1.0F});
            }
        }
        return stack.add_brush(*added,
                               cy::Span<const terrain::BrushPoint>(path.data(), path.size()));
    }
    return cy::ok();
}

[[nodiscard]] Status cook_terrain(cy::Allocator& allocator, const MapSource& source,
                                  TerrainCook& cooked, MapContent& out, CookReport& report) {
    cooked.stack.set_generator(source.generator);
    for (const SourceModifier& step : source.stack) {
        if (step.kind == terrain::ModifierKind::RoadSpline) {
            if (Status declared = cooked.stack.declare_decoration(step.layer, true); !declared) {
                return declared;
            }
        }
        if (Status added = add_modifier(source, step, cooked.stack); !added) {
            return added;
        }
    }
    report.modifiers = static_cast<u32>(cooked.stack.size());

    terrain::RegionDescription region;
    region.terrain = kRegionTerrain;
    region.tiles = source.tiles;
    region.extent = source.size;
    cy::Expected<terrain::RegionSnapshot, cy::Error> snapshot =
        terrain::evaluate_region(allocator, cooked.stack, region);
    if (!snapshot) {
        return cy::make_unexpected(snapshot.error());
    }
    // The same tiles into a store, for the query foliage places against.
    const auto last = static_cast<i32>(source.tiles) - 1;
    if (Status flattened = cooked.stack.flatten(cooked.store, 0, 0, last, last, 0); !flattened) {
        return flattened;
    }
    if (Status added = cooked.query.add_source(cooked.heights); !added) {
        return added;
    }

    TerrainData& data = out.terrain;
    data.edge = snapshot->edge;
    data.origin_x = source.origin_x;
    data.origin_z = source.origin_z;
    data.spacing = source.size / static_cast<f32>(snapshot->edge - 1U);
    data.height_min = cooked.layout.height_min;
    data.height_max = cooked.layout.height_max;
    data.heights.assign(snapshot->heights.begin(), snapshot->heights.end());
    for (const terrain::MaterialTexel& texel : snapshot->texels.span()) {
        for (u32 slot = 0; slot < terrain::kMaxTexelLayers; ++slot) {
            data.texel_layers.push_back(texel.layer[slot]);
            data.texel_weights.push_back(texel.weight[slot]);
        }
    }
    report.terrain_edge = data.edge;

    // The ground: what `mesh_tile()` emitted, in world metres, its texture coordinate the baked
    // albedo's — the map's square, once.
    MeshLibrary& ground = out.ground;
    ground = MeshLibrary{};
    for (usize index = 0; index < snapshot->positions.size(); ++index) {
        const Vec3 p = snapshot->positions[index];
        const Vec3 world{p.x + source.origin_x, p.y, p.z + source.origin_z};
        ground.positions.push_back(world);
        ground.normals.push_back(snapshot->normals[index]);
        ground.uvs.push_back(Vec2{p.x / source.size, p.z / source.size});
    }
    ground.indices.assign(snapshot->indices.begin(), snapshot->indices.end());
    MeshPart part;
    part.first_index = 0;
    part.index_count = static_cast<u32>(ground.indices.size());
    part.material = out.layout.material("terrain");
    if (part.material == kNoMaterial) {
        return cy::fail(cy::ErrorCode::NotFound, "the map declares no 'terrain' material");
    }
    ground.parts.push_back(part);
    MeshRange mesh;
    mesh.name = "terrain";
    mesh.vertex_count = static_cast<u32>(ground.positions.size());
    mesh.part_count = 1;
    mesh.min = Vec3{source.origin_x, data.height_max, source.origin_z};
    mesh.max = Vec3{source.origin_x + source.size, data.height_min, source.origin_z + source.size};
    for (const Vec3& p : ground.positions) {
        mesh.min.y = std::min(mesh.min.y, p.y);
        mesh.max.y = std::max(mesh.max.y, p.y);
    }
    ground.meshes.push_back(mesh);
    report.ground_triangles = static_cast<u32>(ground.indices.size() / 3U);
    for (const u8 weight : data.texel_weights) {
        report.painted_texels += weight != 0 && weight != 255 ? 1U : 0U;
    }
    return cy::ok();
}

// --- The bake ------------------------------------------------------------------------------------

[[nodiscard]] Status bake_albedo(const MapSource& source, const std::vector<Image>& images,
                                 u32 edge, MapContent& out) {
    const TerrainData& terrain = out.terrain;
    std::vector<LayerBake> layers;
    if (Status resolved = resolve_layers(source, images, layers); !resolved) {
        return resolved;
    }
    GroundWeights ground(source, terrain);
    const auto seed = static_cast<u32>(source.seed);
    const f32 texel_metres = source.size / static_cast<f32>(edge);
    std::vector<cy::Vec4> linear(static_cast<usize>(edge) * edge);
    for (u32 v = 0; v < edge; ++v) {
        for (u32 u = 0; u < edge; ++u) {
            const f32 x = source.origin_x + ((static_cast<f32>(u) + 0.5F) * texel_metres);
            const f32 z = source.origin_z + ((static_cast<f32>(v) + 0.5F) * texel_metres);
            const std::vector<f32>& weights = ground.at(x, z);
            Vec3 colour{};
            for (usize layer = 0; layer < layers.size(); ++layer) {
                if (weights[layer] <= 1e-4F) {
                    continue;
                }
                const Vec3 c = layer_colour(layers[layer], static_cast<u32>(layer), x, z, seed);
                colour = Vec3{colour.x + (c.x * weights[layer]), colour.y + (c.y * weights[layer]),
                              colour.z + (c.z * weights[layer])};
            }
            // The broad variation a field has across tens of metres, and a darker lake bed.
            const f32 broad = 0.9F + (0.2F * value_noise(x, z, 24.0F, seed + 7U));
            const f32 h = terrain.height_at(x, z);
            const f32 wet = h < source.water_level ? 0.6F : 1.0F;
            linear[(static_cast<usize>(v) * edge) + u] = cy::Vec4{
                colour.x * broad * wet, colour.y * broad * wet, colour.z * broad * wet, 1.0F};
        }
    }
    out.albedo = encode_mips(edge, edge, linear, true);
    return cy::ok();
}

// --- Foliage -------------------------------------------------------------------------------------

[[nodiscard]] foliage::SpeciesClass species_class(const std::string& klass) noexcept {
    if (klass == "understory") {
        return foliage::SpeciesClass::Understory;
    }
    return klass == "scatter" ? foliage::SpeciesClass::Scatter : foliage::SpeciesClass::Canopy;
}

[[nodiscard]] foliage::RuleInput rule_input(const std::string& input) noexcept {
    if (input == "altitude") {
        return foliage::RuleInput::Altitude;
    }
    return input == "noise" ? foliage::RuleInput::Noise : foliage::RuleInput::Slope;
}

[[nodiscard]] Status cook_foliage(cy::Allocator& allocator, const MapSource& source,
                                  const TerrainCook& cooked, MapContent& out,
                                  std::vector<CookedCluster>& clusters, CookReport& report) {
    foliage::SpeciesLibrary library(allocator);
    std::vector<FoliageSpecies> species;
    for (const SourceSpecies& kind : source.species) {
        foliage::SpeciesDeclaration declaration;
        declaration.name = kind.name.c_str();
        declaration.klass = species_class(kind.klass);
        declaration.scale_min = kind.scale_min;
        declaration.scale_max = kind.scale_max;
        declaration.variations = 4;
        declaration.footprint_metres = kind.footprint;
        if (Status declared = library.declare(declaration); !declared) {
            return declared;
        }
        FoliageSpecies cooked_species;
        cooked_species.name = kind.name;
        cooked_species.mesh = out.props.find(kind.mesh.c_str());
        if (cooked_species.mesh == kNoMesh) {
            return cy::fail(cy::ErrorCode::NotFound, "a species names a mesh the kit has not");
        }
        cooked_species.scale_min = kind.scale_min;
        cooked_species.scale_max = kind.scale_max;
        cooked_species.tint_a = kind.tint_a;
        cooked_species.tint_b = kind.tint_b;
        species.push_back(cooked_species);
    }

    foliage::PlacementRuleSet rules(allocator);
    rules.sun_direction = source.sun_travel;
    for (const SourceRule& rule : source.rules) {
        foliage::PlacementRule placed;
        placed.species = foliage::species_id(rule.species.c_str());
        placed.density_per_hectare = rule.density;
        placed.spacing_metres = rule.spacing;
        placed.priority = rule.priority;
        placed.noise_metres = rule.noise_metres;
        placed.orientation = foliage::OrientationMode::RandomLean;
        placed.max_tilt_degrees = 4.0F;
        for (const SourceTest& test : rule.tests) {
            if (placed.test_count >= foliage::kMaxRuleTests) {
                return cy::fail(cy::ErrorCode::InvalidArgument, "a rule has too many tests");
            }
            foliage::RuleTest& made = placed.tests[placed.test_count++];
            made.input = rule_input(test.input);
            made.outer_min = test.corners[0];
            made.inner_min = test.corners[1];
            made.inner_max = test.corners[2];
            made.outer_max = test.corners[3];
        }
        if (Status pushed = rules.rules.push_back(placed); !pushed) {
            return pushed;
        }
    }
    for (const SourceExclusion& zone : source.exclusions) {
        foliage::ExclusionZone excluded;
        excluded.min_x = static_cast<f64>(zone.min_x - source.origin_x);
        excluded.min_z = static_cast<f64>(zone.min_z - source.origin_z);
        excluded.max_x = static_cast<f64>(zone.max_x - source.origin_x);
        excluded.max_z = static_cast<f64>(zone.max_z - source.origin_z);
        excluded.feather_metres = zone.feather;
        if (Status pushed = rules.exclusions.push_back(excluded); !pushed) {
            return pushed;
        }
    }
    if (const foliage::RuleProblem problem = foliage::validate_rules(rules, library);
        problem != foliage::RuleProblem::None) {
        return cy::fail(cy::ErrorCode::InvalidArgument, foliage::rule_problem_name(problem));
    }

    // NO FIELD IS READ: every rule tests slope, altitude and noise, which the sampler computes from
    // the terrain query. The store exists because the sampler's contract is a store.
    cy::world::PartitionConfig partition;
    partition.partition = kRegionTerrain;
    partition.base_cell_size = 128.0F;
    partition.levels = 1;
    cy::environment::FieldRegistry registry(allocator);
    cy::environment::FieldStore fields(allocator, registry, partition);
    const foliage::PlacementSampler sampler(
        cooked.query, fields, foliage::FieldBindings::standard(), cy::normalize(source.sun_travel));
    foliage::GenerationContext context;
    context.seed = source.seed;
    context.library = &library;
    context.rules = &rules;
    context.sampler = &sampler;
    context.policy.edge_metres = kClusterMetres;
    context.policy.target_instances = 2048;
    context.policy.max_instances = 8192;
    context.apply_ecosystem_state = false;

    const auto regions = static_cast<i32>(std::ceil(source.size / kClusterMetres));
    for (i32 rz = 0; rz < regions; ++rz) {
        for (i32 rx = 0; rx < regions; ++rx) {
            cy::Expected<foliage::FoliagePopulation, cy::Error> population =
                foliage::generate_region(allocator, context, foliage::ClusterCoord{rx, rz, 0});
            if (!population) {
                return cy::make_unexpected(population.error());
            }
            const foliage::PlacementDiagnostic& why = population->diagnostic;
            report.foliage_candidates += why.candidates;
            report.foliage_rejected_weight += why.rejected_weight;
            report.foliage_rejected_spacing += why.rejected_spacing;
            report.foliage_rejected_exclusion += why.rejected_exclusion_zone;
            const foliage::FoliageCluster& cluster = population->cluster;
            if (cluster.size() == 0) {
                continue;
            }
            CookedCluster cooked_cluster;
            const foliage::ClusterBounds& bounds = cluster.bounds();
            cooked_cluster.min_x = bounds.min_x + static_cast<f64>(source.origin_x);
            cooked_cluster.min_z = bounds.min_z + static_cast<f64>(source.origin_z);
            cooked_cluster.max_x = bounds.max_x + static_cast<f64>(source.origin_x);
            cooked_cluster.max_z = bounds.max_z + static_cast<f64>(source.origin_z);
            cooked_cluster.min_y = bounds.min_y;
            cooked_cluster.max_y = bounds.max_y;
            for (u32 slot = 0; slot < foliage::kMaxClusterSpecies; ++slot) {
                const foliage::SpeciesId id = cluster.species_at(static_cast<u8>(slot));
                if (id == foliage::kInvalidSpecies) {
                    break;
                }
                u8 index = 0xFFU;
                for (usize kind = 0; kind < source.species.size(); ++kind) {
                    if (foliage::species_id(source.species[kind].name.c_str()) == id) {
                        index = static_cast<u8>(kind);
                    }
                }
                cooked_cluster.slot_species.push_back(index);
            }
            // A ROAD SUPPRESSES FOLIAGE ALONG ITS WIDTH: the stack's declared decoration, asked of
            // the surface each instance stands on. The placement rules read no road field here, so
            // the declaration is applied to what generation produced.
            for (const foliage::FoliageInstance& instance : cluster.instances()) {
                const cy::world::WorldVec3d at = bounds.decode(instance);
                const terrain::SurfaceSample ground = cooked.query.sample(at.x, at.z);
                if (cooked.stack.suppresses_foliage(ground.layer)) {
                    report.foliage_on_roads += 1;
                    continue;
                }
                const auto* bytes = reinterpret_cast<const u8*>(&instance);
                cooked_cluster.records.insert(cooked_cluster.records.end(), bytes,
                                              bytes + sizeof(instance));
            }
            report.foliage_clusters += 1;
            report.foliage_bytes += cooked_cluster.records.size();
            report.foliage +=
                static_cast<u32>(cooked_cluster.records.size() / sizeof(foliage::FoliageInstance));
            clusters.push_back(std::move(cooked_cluster));
        }
    }
    std::vector<u8> payload;
    encode_foliage(species, clusters, payload);
    return decode_foliage(cy::Span<const u8>(payload.data(), payload.size()), out.foliage);
}

// --- Placements ----------------------------------------------------------------------------------

[[nodiscard]] Status place_all(const MapSource& source, MapContent& out) {
    for (const SourcePlacement& from : source.placements) {
        Placement placement;
        placement.mesh = out.props.find(from.mesh.c_str());
        if (placement.mesh == kNoMesh) {
            return cy::fail(cy::ErrorCode::NotFound, "a placement names a mesh the kit has not");
        }
        placement.kind = from.kind;
        placement.team = from.team;
        const f32 ground = from.kind == PlacementKind::Water
                               ? source.water_level
                               : out.terrain.height_at(from.x, from.z);
        placement.position = Vec3{from.x, ground, from.z};
        placement.yaw = from.yaw_degrees * 0.017453293F;
        placement.scale = Vec3{from.scale, from.scale, from.scale};
        placement.tag = from.tag;
        out.layout.placements.push_back(placement);
    }
    return cy::ok();
}

[[nodiscard]] Vec3 water_origin(const MapSource& source) noexcept {
    for (const SourcePlacement& placement : source.placements) {
        if (placement.kind == PlacementKind::Water) {
            return Vec3{placement.x, source.water_level, placement.z};
        }
    }
    return Vec3{0.0F, source.water_level, 0.0F};
}

/// The kit, its rocks from the source's rock set when it names one.
[[nodiscard]] Status cook_kit(const CookRequest& request, const MapSource& source, MapContent& out,
                              std::string& detail) {
    RockSet rocks;
    if (!source.rocks.empty()) {
        detail = request.content_root + "/" + source.rocks;
        std::vector<u8> bytes;
        if (Status read = read_file(detail, bytes); !read) {
            return read;
        }
        if (Status read = decode_rock_set(cy::Span<const u8>(bytes.data(), bytes.size()), rocks);
            !read) {
            return read;
        }
        detail.clear();
    }
    return build_mesh_library(out.layout, out.terrain, water_origin(source),
                              source.rocks.empty() ? nullptr : &rocks, out.props);
}

// --- The package ---------------------------------------------------------------------------------

struct PackageEntryBytes {
    cy::AssetId id;
    cy::assets::AssetKind kind;
    std::vector<u8> payload;
};

[[nodiscard]] Status write_package(const std::string& path,
                                   const std::vector<PackageEntryBytes>& entries,
                                   cy::Allocator& allocator, u64& bytes) {
    cy::assets::PackageWriter writer;
    cy::assets::PackageManifest manifest;
    if (Status named = manifest.set_build_id(kBuildId); !named) {
        return named;
    }
    if (Status named = manifest.set_bundle("rts-map"); !named) {
        return named;
    }
    if (Status set = writer.set_manifest(manifest); !set) {
        return set;
    }
    // THE LAYOUT DEPENDS ON EVERYTHING ELSE, which is what a loader that asks for it by id
    // would preload; the others depend on nothing.
    std::vector<cy::AssetId> others;
    for (const PackageEntryBytes& entry : entries) {
        if (entry.id != kLayoutAsset) {
            others.push_back(entry.id);
        }
    }
    for (const PackageEntryBytes& entry : entries) {
        cy::Array<u8> cooked(allocator);
        if (Status wrapped = cy::assets::write_cooked_asset(
                entry.kind, cy::assets::VariantKey{},
                cy::Span<const u8>(entry.payload.data(), entry.payload.size()), cooked);
            !wrapped) {
            return wrapped;
        }
        cy::assets::PackageWriter::EntryOptions options;
        options.kind = entry.kind;
        const cy::Span<const cy::AssetId> dependencies =
            entry.id == kLayoutAsset ? cy::Span<const cy::AssetId>(others.data(), others.size())
                                     : cy::Span<const cy::AssetId>();
        if (Status added = writer.add(entry.id, cy::assets::VariantKey{}, cooked.span(), options,
                                      dependencies);
            !added) {
            return added;
        }
        bytes += cooked.size();
    }
    return writer.write(path.c_str());
}

}  // namespace

Status cook_map(const CookRequest& request, MapContent& out, CookReport& report,
                std::string& detail) {
    const auto started = std::chrono::steady_clock::now();
    out = MapContent{};
    report = CookReport{};
    cy::Allocator& allocator = cy::system_allocator(cy::MemoryDomain::Assets);

    std::vector<u8> text;
    if (Status read = read_file(request.source, text); !read) {
        detail = request.source;
        return read;
    }
    MapSource source;
    u32 line = 0;
    if (Status parsed = parse_map_source(
            std::string_view(reinterpret_cast<const char*>(text.data()), text.size()), source,
            line);
        !parsed) {
        detail = request.source + ":" + std::to_string(line);
        return parsed;
    }
    for (const u32 edge :
         {request.albedo_edge, request.layer_map_edge, request.layer_texture_edge}) {
        if (edge < 16 || edge > kMaxTextureEdge || (edge & (edge - 1U)) != 0) {
            return cy::fail(cy::ErrorCode::InvalidArgument,
                            "a cooked image's edge must be a power of two from 16 to 4096");
        }
    }

    MapLayout& layout = out.layout;
    layout.name = source.name;
    layout.origin_x = source.origin_x;
    layout.origin_z = source.origin_z;
    layout.size = source.size;
    layout.seed = source.seed;
    layout.water_level = source.water_level;
    layout.sun_travel = source.sun_travel;
    layout.sun_lux = source.sun_lux;
    layout.base_min_x = source.base[0];
    layout.base_min_z = source.base[1];
    layout.base_max_x = source.base[2];
    layout.base_max_z = source.base[3];
    layout.company_x = source.company[0];
    layout.company_z = source.company[1];
    layout.materials = source.materials;
    for (const SourceTexture& texture : source.textures) {
        layout.textures.push_back(texture.name);
    }

    // THE TERRAIN: the stack, evaluated, meshed and stitched by the engine.
    auto phase = std::chrono::steady_clock::now();
    terrain::RegionDescription region;
    region.terrain = kRegionTerrain;
    region.tiles = source.tiles;
    region.extent = source.size;
    if (Status valid = terrain::validate_region(region); !valid) {
        return valid;
    }
    auto cooked = std::make_unique<TerrainCook>(allocator, region, source.seed);
    if (Status made = cook_terrain(allocator, source, *cooked, out, report); !made) {
        return made;
    }
    report.terrain_ms = elapsed_ms(phase);

    // THE CONTENT TEXTURES, decoded once: the bake's detail and the package's own.
    std::vector<Image> images(source.textures.size());
    for (usize index = 0; index < source.textures.size(); ++index) {
        const std::string path = request.content_root + "/" + source.textures[index].path;
        if (Status decoded = decode_image(path, images[index], detail); !decoded) {
            return decoded;
        }
        out.textures.push_back(content_texture(images[index], source.textures[index].use));
        if (source.textures[index].blocks) {
            if (Status made = compress_texture(PixelFormat::Bc7, out.textures.back()); !made) {
                detail = source.textures[index].name;
                return made;
            }
        }
    }

    phase = std::chrono::steady_clock::now();
    if (Status baked = bake_albedo(source, images, request.albedo_edge, out); !baked) {
        return baked;
    }
    report.albedo_edge = request.albedo_edge;
    report.bake_ms = elapsed_ms(phase);

    // THE LAYERS THEMSELVES, for a renderer that shades the ground from them rather than the bake.
    phase = std::chrono::steady_clock::now();
    if (Status layered = cook_layers(source, images, request.content_root,
                                     LayerEdges{request.layer_map_edge, request.layer_texture_edge},
                                     out, report.dropped, detail);
        !layered) {
        return layered;
    }
    report.layers_ms = elapsed_ms(phase);

    // THE KIT, then what is placed from it: the placements stand on the cooked terrain.
    if (Status built = cook_kit(request, source, out, detail); !built) {
        return built;
    }
    if (Status built = build_worker(layout, out.worker); !built) {
        return built;
    }
    report.meshes = static_cast<u32>(out.props.meshes.size());
    report.worker_vertices = static_cast<u32>(out.worker.positions.size());
    if (Status placed = place_all(source, out); !placed) {
        return placed;
    }
    report.placements = static_cast<u32>(layout.placements.size());

    phase = std::chrono::steady_clock::now();
    std::vector<CookedCluster> clusters;
    if (Status planted = cook_foliage(allocator, source, *cooked, out, clusters, report);
        !planted) {
        return planted;
    }
    report.foliage_ms = elapsed_ms(phase);

    // THE PACKAGE: each asset's payload, in the cooked-asset envelope, under its fixed id.
    std::vector<PackageEntryBytes> entries;
    const auto add = [&entries](cy::AssetId id, cy::assets::AssetKind kind) -> std::vector<u8>& {
        entries.push_back(PackageEntryBytes{id, kind, {}});
        return entries.back().payload;
    };
    encode_layout(layout, add(kLayoutAsset, cy::assets::AssetKind::Binary));
    encode_terrain(out.terrain, add(kTerrainAsset, cy::assets::AssetKind::Terrain));
    encode_meshes(out.ground, add(kGroundAsset, cy::assets::AssetKind::Mesh));
    encode_texture(out.albedo, add(kAlbedoAsset, cy::assets::AssetKind::Texture));
    encode_meshes(out.props, add(kPropsAsset, cy::assets::AssetKind::Mesh));
    encode_skinned(out.worker, add(kWorkerAsset, cy::assets::AssetKind::Mesh));
    std::vector<FoliageSpecies> species = out.foliage.species;
    encode_foliage(species, clusters, add(kFoliageAsset, cy::assets::AssetKind::Binary));
    encode_layers(out.layers, add(kLayersAsset, cy::assets::AssetKind::Binary));
    encode_texture(out.layers.indices, add(kLayerIndicesAsset, cy::assets::AssetKind::Texture));
    encode_texture(out.layers.weights, add(kLayerWeightsAsset, cy::assets::AssetKind::Texture));
    for (usize index = 0; index < out.layers.textures.size(); ++index) {
        encode_texture(out.layers.textures[index],
                       add(cy::AssetId{kMapNamespace, kFirstLayerTexture + index},
                           cy::assets::AssetKind::Texture));
    }
    for (usize index = 0; index < out.textures.size(); ++index) {
        encode_texture(out.textures[index],
                       add(cy::AssetId{kMapNamespace, kFirstContentTexture + index},
                           cy::assets::AssetKind::Texture));
    }
    if (!request.package.empty()) {
        if (Status written =
                write_package(request.package, entries, allocator, report.package_bytes);
            !written) {
            detail = request.package;
            return written;
        }
    }
    report.total_ms = elapsed_ms(started);
    return cy::ok();
}

}  // namespace sample::rts::map
