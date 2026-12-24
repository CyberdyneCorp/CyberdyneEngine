// SPDX-License-Identifier: MIT
#include <cy/terrain/region_store.h>

#include <cy/core/serialize/record.h>

#include <utility>

namespace cy::terrain {
namespace {

constexpr u32 kMagic = 0x4E47'5254U;  // "TRGN"
constexpr u64 kTexelBytes = u64{2} * kMaxTexelLayers;

[[nodiscard]] Unexpected<Error> refuse(const char* message) noexcept {
    return fail(ErrorCode::InvalidArgument, message);
}

[[nodiscard]] MaterialTexel take_texel(serialize::RecordReader& reader) noexcept {
    MaterialTexel texel;
    for (u8& layer : texel.layer) {
        layer = reader.take_u8();
    }
    for (u8& weight : texel.weight) {
        weight = reader.take_u8();
    }
    return texel;
}

}  // namespace

Status write_region(const RegionDescription& region, const RegionSnapshot& snapshot,
                    Array<u8>& out) noexcept {
    serialize::RecordWriter writer(out);
    writer.put_u32(kMagic)
        .put_u32(kStoredRegionVersion)
        .put_u32(region.terrain)
        .put_u32(region.tiles)
        .put_f32(region.extent);
    for (const u16 height : snapshot.heights.span()) {
        writer.put_u16(height);
    }
    for (const MaterialTexel& texel : snapshot.texels.span()) {
        for (const u8 layer : texel.layer) {
            writer.put_u8(layer);
        }
        for (const u8 weight : texel.weight) {
            writer.put_u8(weight);
        }
    }
    for (const u8 hole : snapshot.holes.span()) {
        writer.put_u8(hole);
    }
    return writer.status();
}

Expected<StoredRegion, Error> read_region(Allocator& allocator, Span<const u8> bytes) noexcept {
    serialize::RecordReader reader(bytes);
    if (reader.take_u32() != kMagic) {
        return refuse("stored terrain: this is not a stored region");
    }
    if (reader.take_u32() != kStoredRegionVersion) {
        return refuse("stored terrain: another version of the engine wrote this region");
    }
    StoredRegion out(allocator);
    out.region.terrain = reader.take_u32();
    out.region.tiles = reader.take_u32();
    out.region.extent = reader.take_f32();
    if (reader.failed()) {
        return refuse("stored terrain: the region is truncated");
    }
    if (Status valid = validate_region(out.region); !valid) {
        return make_unexpected(valid.error());
    }
    const u64 edge = (u64{out.region.tiles} * kTileQuads) + 1;
    const u64 quads = (edge - 1) * (edge - 1);
    if (!reader.holds((edge * edge * sizeof(u16)) + (quads * (kTexelBytes + 1)), 1)) {
        return refuse("stored terrain: the region is truncated");
    }
    Array<u16> heights(allocator);
    Array<MaterialTexel> texels(allocator);
    Array<u8> holes(allocator);
    Status sized = heights.resize(edge * edge);
    sized = sized ? texels.resize(quads) : sized;
    sized = sized ? holes.resize(quads) : sized;
    if (!sized) {
        return make_unexpected(sized.error());
    }
    for (u16& height : heights.span()) {
        height = reader.take_u16();
    }
    for (MaterialTexel& texel : texels.span()) {
        texel = take_texel(reader);
    }
    for (u8& hole : holes.span()) {
        hole = reader.take_u8();
        if (hole > 1) {
            return refuse("stored terrain: a hole is neither open nor closed");
        }
    }
    if (!reader.complete()) {
        return refuse("stored terrain: bytes follow the region");
    }
    Expected<RegionSnapshot, Error> meshed =
        mesh_region(allocator, out.region, {heights.span(), texels.span(), holes.span()});
    if (!meshed) {
        return make_unexpected(meshed.error());
    }
    out.snapshot = std::move(meshed.value());
    return out;
}

}  // namespace cy::terrain
