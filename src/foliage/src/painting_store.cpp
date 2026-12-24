// SPDX-License-Identifier: MIT
#include <cy/foliage/painting_store.h>

#include <cy/core/serialize/record.h>

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

namespace cy::foliage {
namespace {

using serialize::RecordReader;
using serialize::RecordWriter;

constexpr u32 kMagic = 0x544E'5046U;  // "FPNT"
constexpr usize kMaxKeyBytes = 64;
/// Bytes of a stored plant, of a patch of grass, and the fewest a cluster takes.
constexpr u64 kInstanceBytes = 16;
constexpr u64 kPatchBytes = 31;
constexpr u64 kClusterBytes = 32;
/// Clusters along an edge of the largest region there is, its far line included.
constexpr u32 kMaxClustersAlong = 4097;
/// A species that nothing grew of.
constexpr u8 kUnused = 0xFF;

[[nodiscard]] Unexpected<Error> refuse(const char* message) noexcept {
    return fail(ErrorCode::InvalidArgument, message);
}

void put_instance(RecordWriter& writer, const FoliageInstance& plant, u8 species) noexcept {
    writer.put_u16(plant.qx).put_u16(plant.qy).put_u16(plant.qz);
    writer.put_u16(plant.yaw).put_u16(plant.scale);
    writer.put_u8(static_cast<u8>(plant.tilt_x)).put_u8(static_cast<u8>(plant.tilt_z));
    writer.put_u8(plant.variation).put_u8(species).put_u8(plant.age).put_u8(plant.flags.bits);
}

/// `species_slot` holds the species' place in the payload's list.
[[nodiscard]] FoliageInstance take_instance(RecordReader& reader) noexcept {
    FoliageInstance plant;
    plant.qx = reader.take_u16();
    plant.qy = reader.take_u16();
    plant.qz = reader.take_u16();
    plant.yaw = reader.take_u16();
    plant.scale = reader.take_u16();
    plant.tilt_x = static_cast<i8>(reader.take_u8());
    plant.tilt_z = static_cast<i8>(reader.take_u8());
    plant.variation = reader.take_u8();
    plant.species_slot = reader.take_u8();
    plant.age = reader.take_u8();
    plant.flags.bits = reader.take_u8();
    return plant;
}

void put_patch(RecordWriter& writer, const GrassPatch& patch) noexcept {
    writer.put_u64(patch.seed).put_u16(patch.qx).put_u16(patch.qz);
    writer.put_u8(patch.edge_decimetres).put_u8(patch.density);
    writer.put_u8(patch.height_cm).put_u8(patch.height_variance_cm);
    writer.put_u8(patch.species_slot).put_u8(patch.orientation).put_u8(patch.spread_degrees);
    writer.put_f32(patch.base_height).put_f32(patch.height_dx).put_f32(patch.height_dz);
}

[[nodiscard]] GrassPatch take_patch(RecordReader& reader) noexcept {
    GrassPatch patch;
    patch.seed = reader.take_u64();
    patch.qx = reader.take_u16();
    patch.qz = reader.take_u16();
    patch.edge_decimetres = reader.take_u8();
    patch.density = reader.take_u8();
    patch.height_cm = reader.take_u8();
    patch.height_variance_cm = reader.take_u8();
    patch.species_slot = reader.take_u8();
    patch.orientation = reader.take_u8();
    patch.spread_degrees = reader.take_u8();
    patch.base_height = reader.take_f32();
    patch.height_dx = reader.take_f32();
    patch.height_dz = reader.take_f32();
    return patch;
}

[[nodiscard]] bool bare(const PaintedFoliage::Cluster& cluster) noexcept {
    return cluster.plants.size() == 0 && cluster.grass.empty();
}

void put_cluster(RecordWriter& writer, const PaintedFoliage::Cluster& cluster,
                 Span<const PaintSpecies> species, Span<const u8> places) noexcept {
    const ClusterBounds& bounds = cluster.plants.bounds();
    writer.put_u64(cluster.order).put_u64(cluster.plants.id().value);
    writer.put_f32(bounds.min_y).put_f32(bounds.max_y);
    writer.put_u32(static_cast<u32>(cluster.plants.size()));
    writer.put_u32(static_cast<u32>(cluster.grass.size()));
    for (const FoliageInstance& plant : cluster.plants.instances()) {
        const SpeciesId id = cluster.plants.species_at(plant.species_slot);
        const auto listed = std::ranges::find(species, id, &PaintSpecies::id);
        put_instance(writer, plant, places[static_cast<usize>(listed - species.begin())]);
    }
    for (const GrassPatch& patch : cluster.grass.span()) {
        put_patch(writer, patch);
    }
}

[[nodiscard]] Status take_species(RecordReader& reader, Array<PaintSpecies>& species,
                                  Array<std::string>& keys) noexcept {
    const u32 count = reader.take_u32();
    if (reader.failed() || count > kMaxPaintSpecies) {
        return refuse("stored foliage: the species are truncated, or are over sixteen");
    }
    for (u32 index = 0; index < count; ++index) {
        const std::string_view key = reader.take_text();
        PaintSpecies listed;
        listed.grass = reader.take_u8() != 0;
        listed.spacing_metres = reader.take_f32();
        listed.scale_min = reader.take_f32();
        listed.scale_max = reader.take_f32();
        listed.max_lean_degrees = reader.take_f32();
        if (reader.failed() || key.empty() || key.size() > kMaxKeyBytes) {
            return refuse("stored foliage: a species is truncated or has no name");
        }
        std::string named(key);
        listed.id = species_id(named.c_str());
        Status kept = species.push_back(listed);
        kept = kept ? keys.push_back(std::move(named)) : kept;
        if (!kept) {
            return kept;
        }
    }
    return validate_paint({0, species.span(), {}, {}});
}

/// The plants of a cluster whose header was read.
[[nodiscard]] Status take_plants(RecordReader& reader, u32 count, Span<const PaintSpecies> species,
                                 ClusterBuilder& builder, Span<PaintCounts> counts) noexcept {
    for (u32 index = 0; index < count; ++index) {
        const FoliageInstance plant = take_instance(reader);
        if (plant.species_slot >= species.size() || species[plant.species_slot].grass) {
            return refuse("stored foliage: a plant is of no listed species");
        }
        if (Status added = builder.add_stored(species[plant.species_slot].id, plant); !added) {
            return added;
        }
        ++counts[plant.species_slot].grown;
    }
    return ok();
}

/// Patches do not say which grass they are, so they count as the first listed.
[[nodiscard]] Status take_grass(RecordReader& reader, u32 count, Span<const PaintSpecies> species,
                                Array<GrassPatch>& grass, Span<PaintCounts> counts) noexcept {
    if (count == 0) {
        return ok();
    }
    const auto kind = std::ranges::find(species, true, &PaintSpecies::grass);
    if (kind == species.end()) {
        return refuse("stored foliage: there is grass, and no grass is listed");
    }
    for (u32 index = 0; index < count; ++index) {
        const GrassPatch patch = take_patch(reader);
        if (!std::isfinite(patch.base_height) || !std::isfinite(patch.height_dx) ||
            !std::isfinite(patch.height_dz)) {
            return refuse("stored foliage: a patch of grass has no height");
        }
        if (Status pushed = grass.push_back(patch); !pushed) {
            return pushed;
        }
    }
    counts[static_cast<usize>(kind - species.begin())].grown = count;
    return ok();
}

[[nodiscard]] Expected<PaintedFoliage::Cluster, Error> take_cluster(
    Allocator& allocator, RecordReader& reader, Span<const PaintSpecies> species) noexcept {
    const u64 order = reader.take_u64();
    const ClusterId id{reader.take_u64()};
    const ClusterCoord coord = paint_cluster_coord(order);
    ClusterBounds bounds = paint_cluster_bounds(coord);
    bounds.min_y = reader.take_f32();
    bounds.max_y = reader.take_f32();
    const u32 plants = reader.take_u32();
    const u32 patches = reader.take_u32();
    if (!reader.holds((plants * kInstanceBytes) + (patches * kPatchBytes), 1)) {
        return refuse("stored foliage: a cluster is truncated");
    }
    const bool placed = std::isfinite(bounds.min_y) && std::isfinite(bounds.max_y) &&
                        bounds.min_y <= bounds.max_y && (order >> 32U) < kMaxClustersAlong &&
                        (order & 0xFFFF'FFFFU) < kMaxClustersAlong;
    if (!placed || plants > kMaxPaintedInstances) {
        return refuse("stored foliage: a cluster is nowhere, or holds more than one can");
    }
    ClusterPolicy policy;
    policy.edge_metres = static_cast<f32>(kPaintClusterMetres);
    policy.max_instances = kMaxPaintedInstances;
    ClusterBuilder builder(allocator, policy, id, coord, bounds);
    Array<PaintCounts> counts(allocator);
    Array<GrassPatch> grass(allocator);
    Status read = counts.resize(species.size());
    read = read ? take_plants(reader, plants, species, builder, counts.span()) : read;
    read = read ? take_grass(reader, patches, species, grass, counts.span()) : read;
    if (!read) {
        return make_unexpected(read.error());
    }
    Expected<FoliageCluster, Error> cluster = builder.finish();
    if (!cluster) {
        return make_unexpected(cluster.error());
    }
    return PaintedFoliage::Cluster{order, 0, std::move(cluster.value()), std::move(grass),
                                   std::move(counts)};
}

}  // namespace

Status write_painted(const PaintedFoliage& painted, Span<const std::string> keys,
                     Array<u8>& out) noexcept {
    const Span<const PaintSpecies> species = painted.species();
    if (keys.size() != species.size()) {
        return refuse("stored foliage: there is not one key for each species");
    }
    RecordWriter writer(out);
    u8 places[kMaxPaintSpecies] = {};
    u32 used = 0;
    for (usize index = 0; index < species.size(); ++index) {
        const bool grew = painted.counts()[index].grown > 0;
        places[index] = grew ? static_cast<u8>(used++) : kUnused;
    }
    writer.put_u32(kMagic).put_u32(kStoredPaintVersion).put_u32(used);
    for (usize index = 0; index < species.size(); ++index) {
        if (places[index] == kUnused) {
            continue;
        }
        const PaintSpecies& listed = species[index];
        writer.put_text(keys[index]).put_u8(listed.grass ? 1 : 0).put_f32(listed.spacing_metres);
        writer.put_f32(listed.scale_min).put_f32(listed.scale_max).put_f32(listed.max_lean_degrees);
    }
    writer.put_u32(static_cast<u32>(
        std::ranges::count_if(painted.clusters(), [](const auto& each) { return !bare(each); })));
    for (const PaintedFoliage::Cluster& cluster : painted.clusters()) {
        if (!bare(cluster)) {
            put_cluster(writer, cluster, species, {places, species.size()});
        }
    }
    return writer.status();
}

Expected<StoredFoliage, Error> read_painted(Allocator& allocator, Span<const u8> bytes) noexcept {
    RecordReader reader(bytes);
    if (reader.take_u32() != kMagic) {
        return refuse("stored foliage: this is not stored foliage");
    }
    if (reader.take_u32() != kStoredPaintVersion) {
        return refuse("stored foliage: another version of the engine wrote it");
    }
    StoredFoliage out(allocator);
    Array<PaintSpecies> species(allocator);
    if (Status read = take_species(reader, species, out.keys); !read) {
        return make_unexpected(read.error());
    }
    const u32 count = reader.take_u32();
    if (!reader.holds(count, kClusterBytes)) {
        return refuse("stored foliage: the clusters are truncated");
    }
    Array<PaintedFoliage::Cluster> clusters(allocator);
    for (u32 index = 0; index < count; ++index) {
        Expected<PaintedFoliage::Cluster, Error> cluster =
            take_cluster(allocator, reader, species.span());
        if (!cluster) {
            return make_unexpected(cluster.error());
        }
        if (!clusters.empty() && clusters.back().order >= cluster->order) {
            return refuse("stored foliage: the clusters are out of order");
        }
        if (Status pushed = clusters.push_back(std::move(cluster.value())); !pushed) {
            return make_unexpected(pushed.error());
        }
    }
    if (!reader.complete()) {
        return refuse("stored foliage: bytes follow the last cluster");
    }
    Expected<PaintedFoliage, Error> painted =
        PaintedFoliage::of_clusters(allocator, species.span(), std::move(clusters));
    if (!painted) {
        return make_unexpected(painted.error());
    }
    out.painted = std::move(painted.value());
    return out;
}

}  // namespace cy::foliage
