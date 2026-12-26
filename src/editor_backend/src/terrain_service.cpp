// SPDX-License-Identifier: MIT
#include <cy/editor/terrain_service.h>

#include <cy/core/assets/cooked.h>
#include <cy/navigation/source_digest.h>
#include <cy/terrain/heightmap.h>
#include <cy/terrain/stack.h>

#include <bit>
#include <cmath>
#include <cstring>
#include <utility>

namespace cy::editor {
namespace {

using terrain::BrushOp;
using terrain::BrushPoint;
using terrain::Modifier;
using terrain::ModifierKind;
using terrain::ModifierStack;
using terrain::TerrainBounds;

/// Bounds-checked little-endian reads over the request.
class Reader {
public:
    explicit Reader(Span<const u8> bytes) noexcept : bytes_(bytes) {}

    [[nodiscard]] bool u8_(u8& out) noexcept {
        if (!take(1)) {
            return false;
        }
        out = bytes_[offset_ - 1];
        return true;
    }
    [[nodiscard]] bool u32_(u32& out) noexcept {
        if (!take(4)) {
            return false;
        }
        out = 0;
        for (usize byte = 0; byte < 4; ++byte) {
            out |= static_cast<u32>(bytes_[offset_ - 4 + byte]) << (byte * 8);
        }
        return true;
    }
    [[nodiscard]] bool u64_(u64& out) noexcept {
        u32 low = 0;
        u32 high = 0;
        if (!u32_(low) || !u32_(high)) {
            return false;
        }
        out = static_cast<u64>(low) | (static_cast<u64>(high) << 32U);
        return true;
    }
    [[nodiscard]] bool f32_(f32& out) noexcept {
        u32 bits = 0;
        if (!u32_(bits)) {
            return false;
        }
        std::memcpy(&out, &bits, sizeof(out));
        return true;
    }
    [[nodiscard]] bool hash_(assets::ContentHash& out) noexcept {
        if (!take(assets::ContentHash::kByteLength)) {
            return false;
        }
        std::memcpy(out.bytes, bytes_.data() + offset_ - assets::ContentHash::kByteLength,
                    assets::ContentHash::kByteLength);
        return true;
    }
    [[nodiscard]] usize offset() const noexcept { return offset_; }
    [[nodiscard]] bool finished() const noexcept { return offset_ == bytes_.size(); }

private:
    [[nodiscard]] bool take(usize count) noexcept {
        if (bytes_.size() - offset_ < count) {
            return false;
        }
        offset_ += count;
        return true;
    }

    Span<const u8> bytes_;
    usize offset_ = 0;
};

Status put_u32(Array<u8>& out, u32 value) noexcept {
    for (usize byte = 0; byte < 4; ++byte) {
        if (Status pushed = out.push_back(static_cast<u8>((value >> (byte * 8)) & 0xFFU));
            !pushed) {
            return pushed;
        }
    }
    return ok();
}

Status put_u64(Array<u8>& out, u64 value) noexcept {
    if (Status low = put_u32(out, static_cast<u32>(value & 0xFFFFFFFFU)); !low) {
        return low;
    }
    return put_u32(out, static_cast<u32>(value >> 32U));
}

Status put_f32(Array<u8>& out, f32 value) noexcept {
    u32 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return put_u32(out, bits);
}

[[nodiscard]] Status refuse(const char* message) noexcept {
    return fail(ErrorCode::InvalidArgument, message);
}

[[nodiscard]] bool within(f32 value, f32 low, f32 high) noexcept {
    return std::isfinite(value) && value >= low && value <= high;
}

[[nodiscard]] bool unit(f32 value) noexcept {
    return within(value, 0.0F, 1.0F);
}

/// Metres of relief one noise or crater may add or take away.
[[nodiscard]] bool relief(f32 value) noexcept {
    return within(value, -1000.0F, 1000.0F);
}

/// The bounds of a modifier that covers the whole terrain. A tile's halo evaluates up to one tile
/// beyond the terrain's edge, so they run one extent past it: an erosion pass at the edge must read
/// the surface continued, not the base height.
[[nodiscard]] TerrainBounds whole_terrain(f64 extent) noexcept {
    return TerrainBounds{-extent, -extent, 2.0 * extent, 2.0 * extent};
}

/// FNV-1a over a byte range: a modifier's identity-free content, to notice that it changed.
[[nodiscard]] u64 digest(Span<const u8> bytes, u64 seed) noexcept {
    u64 hash = seed;
    for (const u8 byte : bytes) {
        hash ^= byte;
        hash *= 0x100000001B3ULL;
    }
    return hash;
}

[[nodiscard]] TerrainBounds clip(const TerrainBounds& bounds, f64 extent) noexcept {
    TerrainBounds out = bounds;
    out.min_x = (out.min_x < 0.0) ? 0.0 : out.min_x;
    out.min_z = (out.min_z < 0.0) ? 0.0 : out.min_z;
    out.max_x = (out.max_x > extent) ? extent : out.max_x;
    out.max_z = (out.max_z > extent) ? extent : out.max_z;
    return out;
}

/// The enabled byte of an edit still being made, from request format 3.
constexpr u8 kInProgress = 2;

/// The record kinds from request format 2, in wire order.
enum class RecordKind : u8 { Brush = 0, Noise, Erosion, Crater, Road, Heightmap, Roadbed };

/// What one decoded modifier needs beyond its `Modifier` value.
struct Decoded {
    explicit Decoded(Allocator& allocator) noexcept : dabs(allocator), points(allocator) {}

    Modifier modifier;
    u64 identity_low = 0;
    u64 identity_high = 0;
    Array<BrushPoint> dabs;
    Array<terrain::TerrainPoint> points;
    assets::ContentHash heightmap;
    /// The modifier levels to the ground under it rather than to a stated height: under its first
    /// position, or under each of a roadbed's.
    bool levels_to_ground = false;
    /// The edit is still being made: the document does not hold it yet.
    bool in_progress = false;
};

/// What the request says before its modifiers.
struct Header {
    u32 format = 0;
    /// The generation the caller holds, from format 4 on. Zero for none.
    u64 held = 0;
    u64 low = 0;
    u64 high = 0;
    terrain::RegionDescription region;
    f32 base = 0.0F;
    u32 count = 0;
};

[[nodiscard]] Status read_header(Reader& reader, Header& out) noexcept {
    if (!reader.u32_(out.format) || out.format == 0 || out.format > kTerrainRequestFormat) {
        return refuse("terrain.evaluate: the request format is not 1, 2, 3 or 4");
    }
    if (out.format >= 4 && !reader.u64_(out.held)) {
        return refuse("terrain.evaluate: the request header is truncated");
    }
    if (!reader.u64_(out.low) || !reader.u64_(out.high) || !reader.u32_(out.region.tiles) ||
        !reader.f32_(out.region.extent) || !reader.f32_(out.base) || !reader.u32_(out.count)) {
        return refuse("terrain.evaluate: the request header is truncated");
    }
    out.region.terrain =
        static_cast<u32>(out.low ^ (out.low >> 32U) ^ out.high ^ (out.high >> 32U));
    if (Status valid = terrain::validate_region(out.region); !valid) {
        return valid;
    }
    if (!within(out.base, -256.0F, 1024.0F)) {
        return refuse("terrain.evaluate: the base height is outside [-256, 1024] metres");
    }
    if (out.count > kMaxTerrainModifiers) {
        return refuse("terrain.evaluate: the stack has more than 4096 modifiers");
    }
    return ok();
}

[[nodiscard]] Status read_dabs(Reader& reader, u32 count, f64 extent,
                               Array<BrushPoint>& out) noexcept {
    for (u32 index = 0; index < count; ++index) {
        f32 x = 0.0F;
        f32 z = 0.0F;
        f32 pressure = 0.0F;
        if (!reader.f32_(x) || !reader.f32_(z) || !reader.f32_(pressure)) {
            return refuse("terrain.evaluate: a stroke's dabs are truncated");
        }
        if (!unit(x) || !unit(z) || !unit(pressure)) {
            return refuse("terrain.evaluate: a dab lies outside the region or its pressure is");
        }
        if (Status pushed = out.push_back(
                BrushPoint{static_cast<f64>(x) * extent, static_cast<f64>(z) * extent, pressure});
            !pushed) {
            return pushed;
        }
    }
    return ok();
}

[[nodiscard]] Status read_brush(Reader& reader, u8 op, f64 extent, Decoded& out) noexcept {
    Modifier& modifier = out.modifier;
    u32 dabs = 0;
    if (!reader.f32_(modifier.radius) || !reader.f32_(modifier.amplitude) ||
        !reader.f32_(modifier.falloff) || !reader.u32_(dabs)) {
        return refuse("terrain.evaluate: a modifier is truncated");
    }
    if (op > static_cast<u8>(BrushOp::Hole)) {
        return refuse("terrain.evaluate: a modifier names an unknown brush");
    }
    if (!within(modifier.radius, 0.01F, 10000.0F) || !unit(modifier.amplitude) ||
        !unit(modifier.falloff)) {
        return refuse("terrain.evaluate: a brush radius, strength or falloff is out of range");
    }
    if (dabs == 0 || dabs > kMaxTerrainDabs) {
        return refuse("terrain.evaluate: a stroke has no dabs or too many");
    }
    modifier.kind = ModifierKind::Brush;
    modifier.brush = static_cast<BrushOp>(op);
    modifier.iterations = terrain::kBrushSmoothPasses;
    out.levels_to_ground = modifier.brush == BrushOp::Flatten;
    return read_dabs(reader, dabs, extent, out.dabs);
}

[[nodiscard]] Status read_noise(Reader& reader, f64 extent, Decoded& out) noexcept {
    Modifier& modifier = out.modifier;
    if (!reader.u64_(modifier.seed) || !reader.f32_(modifier.amplitude) ||
        !reader.f32_(modifier.period) || !reader.u32_(modifier.iterations)) {
        return refuse("terrain.evaluate: a noise modifier is truncated");
    }
    if (!relief(modifier.amplitude) || !within(modifier.period, 0.1F, 65536.0F) ||
        modifier.iterations == 0 || modifier.iterations > kMaxTerrainOctaves) {
        return refuse(
            "terrain.evaluate: a noise amplitude, period or octave count is out of range");
    }
    modifier.kind = ModifierKind::Noise;
    modifier.bounds = whole_terrain(extent);
    return ok();
}

[[nodiscard]] Status read_erosion(Reader& reader, f64 extent, Decoded& out) noexcept {
    Modifier& modifier = out.modifier;
    if (!reader.f32_(modifier.amplitude) || !reader.u32_(modifier.iterations)) {
        return refuse("terrain.evaluate: an erosion modifier is truncated");
    }
    if (!unit(modifier.amplitude) || modifier.iterations == 0 ||
        modifier.iterations > kMaxTerrainErosionPasses) {
        return refuse("terrain.evaluate: an erosion strength or pass count is out of range");
    }
    modifier.kind = ModifierKind::Erosion;
    modifier.bounds = whole_terrain(extent);
    return ok();
}

[[nodiscard]] Status read_crater(Reader& reader, f64 extent, Decoded& out) noexcept {
    Modifier& modifier = out.modifier;
    f32 x = 0.0F;
    f32 z = 0.0F;
    f32 radius = 0.0F;
    if (!reader.f32_(x) || !reader.f32_(z) || !reader.f32_(radius) ||
        !reader.f32_(modifier.amplitude)) {
        return refuse("terrain.evaluate: a crater is truncated");
    }
    if (!unit(x) || !unit(z) || !within(radius, 0.01F, 10000.0F) || !relief(modifier.amplitude)) {
        return refuse("terrain.evaluate: a crater's centre, radius or amplitude is out of range");
    }
    const f64 centre_x = static_cast<f64>(x) * extent;
    const f64 centre_z = static_cast<f64>(z) * extent;
    const auto reach = static_cast<f64>(radius);
    modifier.kind = ModifierKind::Crater;
    modifier.bounds =
        TerrainBounds{centre_x - reach, centre_z - reach, centre_x + reach, centre_z + reach};
    return ok();
}

[[nodiscard]] Status read_road_points(Reader& reader, u32 count, f64 extent,
                                      Decoded& out) noexcept {
    bool distinct = false;
    for (u32 index = 0; index < count; ++index) {
        f32 x = 0.0F;
        f32 z = 0.0F;
        if (!reader.f32_(x) || !reader.f32_(z)) {
            return refuse("terrain.evaluate: a road's points are truncated");
        }
        if (!unit(x) || !unit(z)) {
            return refuse("terrain.evaluate: a road point lies outside the region");
        }
        const terrain::TerrainPoint at{static_cast<f64>(x) * extent, static_cast<f64>(z) * extent};
        TerrainBounds& bounds = out.modifier.bounds;
        bounds = (index == 0) ? TerrainBounds{at.x, at.z, at.x, at.z} : bounds;
        bounds.min_x = std::fmin(bounds.min_x, at.x);
        bounds.min_z = std::fmin(bounds.min_z, at.z);
        bounds.max_x = std::fmax(bounds.max_x, at.x);
        bounds.max_z = std::fmax(bounds.max_z, at.z);
        distinct = bounds.max_x > bounds.min_x || bounds.max_z > bounds.min_z;
        if (Status pushed = out.points.push_back(at); !pushed) {
            return pushed;
        }
    }
    return distinct ? ok() : refuse("terrain.evaluate: a road's points are all in one place");
}

[[nodiscard]] Status read_road(Reader& reader, f64 extent, Decoded& out) noexcept {
    Modifier& modifier = out.modifier;
    u8 has_height = 0;
    u32 count = 0;
    if (!reader.f32_(modifier.period) || !reader.u8_(has_height) || !reader.f32_(modifier.height) ||
        !reader.u32_(count)) {
        return refuse("terrain.evaluate: a road is truncated");
    }
    if (!within(modifier.period, 0.1F, 1000.0F) || has_height > 1 ||
        !within(modifier.height, -512.0F, 1536.0F)) {
        return refuse("terrain.evaluate: a road's width or height is out of range");
    }
    if (count < 2 || count > kMaxTerrainRoadPoints) {
        return refuse("terrain.evaluate: a road has between 2 and 256 points");
    }
    modifier.kind = ModifierKind::RoadSpline;
    modifier.radius = modifier.period * 0.5F;
    modifier.suppresses_foliage = true;
    out.levels_to_ground = has_height == 0;
    return read_road_points(reader, count, extent, out);
}

[[nodiscard]] Status read_roadbed(Reader& reader, f64 extent, Decoded& out) noexcept {
    Modifier& modifier = out.modifier;
    f32 shoulder = 0.0F;
    u8 has_height = 0;
    u32 count = 0;
    if (!reader.f32_(modifier.period) || !reader.f32_(shoulder) || !reader.u8_(has_height) ||
        !reader.f32_(modifier.height) || !reader.u32_(count)) {
        return refuse("terrain.evaluate: a road is truncated");
    }
    if (!within(modifier.period, 0.1F, 1000.0F) || !within(shoulder, 0.0F, 1000.0F) ||
        has_height > 1 || !within(modifier.height, -512.0F, 1536.0F)) {
        return refuse("terrain.evaluate: a road's width, shoulder or height is out of range");
    }
    if (count < 2 || count > kMaxTerrainRoadPoints) {
        return refuse("terrain.evaluate: a road has between 2 and 256 points");
    }
    modifier.kind = ModifierKind::RoadSpline;
    modifier.profile = terrain::RoadProfile::Roadbed;
    modifier.shoulder = shoulder;
    modifier.suppresses_foliage = true;
    out.levels_to_ground = has_height == 0;
    return read_road_points(reader, count, extent, out);
}

[[nodiscard]] Status read_heightmap_record(Reader& reader, f64 extent, Decoded& out) noexcept {
    if (!reader.hash_(out.heightmap)) {
        return refuse("terrain.evaluate: a heightmap modifier is truncated");
    }
    out.modifier.kind = ModifierKind::Heightmap;
    out.modifier.period = static_cast<f32>(extent);
    out.modifier.bounds = whole_terrain(extent);
    return ok();
}

[[nodiscard]] Status read_record(Reader& reader, RecordKind kind, f64 extent,
                                 Decoded& out) noexcept {
    switch (kind) {
        case RecordKind::Brush: {
            u8 op = 0;
            if (!reader.u8_(op)) {
                return refuse("terrain.evaluate: a modifier is truncated");
            }
            return read_brush(reader, op, extent, out);
        }
        case RecordKind::Noise:
            return read_noise(reader, extent, out);
        case RecordKind::Erosion:
            return read_erosion(reader, extent, out);
        case RecordKind::Crater:
            return read_crater(reader, extent, out);
        case RecordKind::Road:
            return read_road(reader, extent, out);
        case RecordKind::Heightmap:
            return read_heightmap_record(reader, extent, out);
        case RecordKind::Roadbed:
            return read_roadbed(reader, extent, out);
    }
    return refuse("terrain.evaluate: a modifier is of an unknown kind");
}

[[nodiscard]] Status read_modifier(Reader& reader, u32 format, f64 extent, Decoded& out) noexcept {
    u8 kind = 0;
    u8 enabled = 0;
    if (!reader.u64_(out.identity_low) || !reader.u64_(out.identity_high) || !reader.u8_(kind) ||
        !reader.u8_(enabled) || !reader.u8_(out.modifier.layer)) {
        return refuse("terrain.evaluate: a modifier is truncated");
    }
    out.in_progress = format >= 3 && enabled == kInProgress;
    if (enabled > 1 && !out.in_progress) {
        return refuse("terrain.evaluate: a modifier names an unknown enable state");
    }
    const bool can_be_made = kind == static_cast<u8>(RecordKind::Brush) ||
                             kind == static_cast<u8>(RecordKind::Road) ||
                             kind == static_cast<u8>(RecordKind::Roadbed);
    if (out.in_progress && !can_be_made) {
        return refuse("terrain.evaluate: only a brush stroke or a road can be in progress");
    }
    out.modifier.enabled = enabled != 0;
    // Format 1 has only brushes, and their op stands where format 2 names the kind.
    Status read = (format == 1) ? read_brush(reader, kind, extent, out)
                                : read_record(reader, static_cast<RecordKind>(kind), extent, out);
    out.modifier.name = terrain::modifier_kind_name(out.modifier.kind);
    return read;
}

/// What the header says of the surface.
[[nodiscard]] navigation::SourceDigest author_region(const Header& header) noexcept {
    navigation::SourceDigest out;
    // The terrain's identity seeds what is random about it.
    out.u64_value(header.low);
    out.u64_value(header.high);
    out.u32_value(header.region.tiles);
    out.f32_value(header.region.extent);
    out.f32_value(header.base);
    return out;
}

/// Adds the modifier at `index` of the stack, before any height it levels to has been read. Every
/// number here is the author's own or one product of two of them, which is exact as an f64.
void author_modifier(const Decoded& decoded, u32 index, navigation::SourceDigest& out) noexcept {
    const Modifier& modifier = decoded.modifier;
    const bool brush = modifier.kind == ModifierKind::Brush;
    if (!modifier.enabled || (brush && modifier.brush == BrushOp::Paint)) {
        return;
    }
    out.u8_value(static_cast<u8>(modifier.kind));
    out.u8_value(brush ? static_cast<u8>(modifier.brush) : static_cast<u8>(modifier.profile));
    // A noise of no seed is drawn by its place in the stack.
    out.u64_value(modifier.seed != 0 ? modifier.seed : index);
    out.f32_value(modifier.radius);
    out.f32_value(modifier.amplitude);
    out.f32_value(modifier.falloff);
    out.f32_value(modifier.period);
    out.f32_value(modifier.shoulder);
    out.u32_value(modifier.iterations);
    out.u8_value(decoded.levels_to_ground ? u8{1} : u8{0});
    out.f32_value(decoded.levels_to_ground ? 0.0F : modifier.height);
    if (modifier.kind == ModifierKind::Crater) {
        out.f64_value(modifier.bounds.min_x);
        out.f64_value(modifier.bounds.min_z);
        out.f64_value(modifier.bounds.max_x);
        out.f64_value(modifier.bounds.max_z);
    }
    for (const u8 byte : decoded.heightmap.bytes) {
        out.u8_value(byte);
    }
    out.u64_value(decoded.dabs.size());
    for (const BrushPoint& dab : decoded.dabs) {
        out.f64_value(dab.x);
        out.f64_value(dab.z);
        out.f32_value(dab.pressure);
    }
    out.u64_value(decoded.points.size());
    for (const terrain::TerrainPoint& point : decoded.points) {
        out.f64_value(point.x);
        out.f64_value(point.z);
    }
}

/// Where a modifier that levels to the ground reads it.
[[nodiscard]] terrain::TerrainPoint first_position(const Decoded& decoded) noexcept {
    return decoded.dabs.empty() ? decoded.points[0]
                                : terrain::TerrainPoint{decoded.dabs[0].x, decoded.dabs[0].z};
}

[[nodiscard]] bool is_roadbed(const Decoded& decoded) noexcept {
    return decoded.modifier.kind == ModifierKind::RoadSpline &&
           decoded.modifier.profile == terrain::RoadProfile::Roadbed;
}

/// Attach a roadbed's curve. `heights` has one for each point, or is empty for a stated height.
[[nodiscard]] Status attach_roadbed(ModifierStack& stack, u32 index, const Decoded& decoded,
                                    Span<const f32> heights) noexcept {
    Array<terrain::RoadPoint> controls(decoded.points.allocator());
    Array<terrain::RoadPoint> curve(decoded.points.allocator());
    for (usize at = 0; at < decoded.points.size(); ++at) {
        const terrain::TerrainPoint& point = decoded.points[at];
        const f32 height = heights.empty() ? decoded.modifier.height : heights[at];
        if (Status pushed = controls.push_back({point.x, point.z, height}); !pushed) {
            return pushed;
        }
    }
    const f32 step = std::fmax(decoded.modifier.period * 0.5F, 1.0F);
    if (Status smoothed = terrain::smooth_road(controls.span(), step, curve); !smoothed) {
        return smoothed;
    }
    return stack.add_road(index, curve.span());
}

/// Append one decoded modifier with the points it owns. Returns its index.
[[nodiscard]] Expected<u32, Error> append(ModifierStack& stack, const Decoded& decoded,
                                          Span<const f32> heights) noexcept {
    Expected<u32, Error> added = stack.add(decoded.modifier);
    if (!added) {
        return added;
    }
    Status attached = ok();
    if (decoded.modifier.kind == ModifierKind::Brush) {
        attached = stack.add_brush(added.value(), decoded.dabs.span());
    } else if (is_roadbed(decoded)) {
        attached = attach_roadbed(stack, added.value(), decoded, heights);
    } else if (decoded.modifier.kind == ModifierKind::RoadSpline) {
        attached = stack.add_spline(added.value(), decoded.points.span());
    }
    if (!attached) {
        return make_unexpected(attached.error());
    }
    return added;
}

/// The derivation key's name for a grid: the leading bytes of its content hash.
[[nodiscard]] u64 content_key(const assets::ContentHash& content) noexcept {
    u64 key = 0;
    std::memcpy(&key, content.bytes, sizeof(key));
    return key;
}

static_assert(sizeof(terrain::MaterialTexel) == usize{2} * terrain::kMaxTexelLayers,
              "a texel travels as its layers and then its weights");

/// A square of the region's lattice: `quads` quads along each edge from a first quad, with the
/// samples around them.
struct Window {
    u32 x = 0;
    u32 z = 0;
    u32 quads = 0;

    [[nodiscard]] usize bytes() const noexcept {
        const usize samples = static_cast<usize>(quads) + 1;
        const usize per_quad = sizeof(terrain::MaterialTexel) + sizeof(u8);
        return (samples * samples * sizeof(u16)) + (static_cast<usize>(quads) * quads * per_quad);
    }
};

/// Append a window's heights, texels and holes.
[[nodiscard]] Status put_window(const terrain::RegionSnapshot& snapshot, const Window& window,
                                Array<u8>& out) noexcept {
    const usize edge = snapshot.edge;
    const usize quads = edge - 1;
    usize at = out.size();
    if (Status sized = out.resize(at + window.bytes()); !sized) {
        return sized;
    }
    u8* bytes = out.data();
    for (usize z = window.z; z <= static_cast<usize>(window.z) + window.quads; ++z) {
        const u16* row = snapshot.heights.data() + (z * edge) + window.x;
        for (usize x = 0; x <= window.quads; ++x) {
            bytes[at++] = static_cast<u8>(row[x] & 0xFFU);
            bytes[at++] = static_cast<u8>(row[x] >> 8U);
        }
    }
    const usize texel_bytes = window.quads * sizeof(terrain::MaterialTexel);
    for (usize z = window.z; z < static_cast<usize>(window.z) + window.quads; ++z) {
        std::memcpy(bytes + at, snapshot.texels.data() + (z * quads) + window.x, texel_bytes);
        at += texel_bytes;
    }
    for (usize z = window.z; z < static_cast<usize>(window.z) + window.quads; ++z) {
        std::memcpy(bytes + at, snapshot.holes.data() + (z * quads) + window.x, window.quads);
        at += window.quads;
    }
    return ok();
}

/// The fields every reply has between its generation and its lattice.
[[nodiscard]] Status put_summary(const terrain::RegionSnapshot& snapshot,
                                 const terrain::RegionDescription& region,
                                 Span<const TerrainBounds> stale, Array<u8>& out) noexcept {
    const terrain::TileLayout layout = terrain::region_layout(region);
    Status status = put_u32(out, snapshot.edge);
    status = status ? put_f32(out, region.extent) : status;
    status = status ? put_f32(out, layout.height_min) : status;
    status = status ? put_f32(out, layout.height_max) : status;
    status = status ? put_u32(out, snapshot.rendered_triangles) : status;
    status = status ? put_u32(out, snapshot.rendered_hole_quads) : status;
    status = status ? put_u32(out, snapshot.collision_holes) : status;
    status = status ? put_u32(out, static_cast<u32>(stale.size())) : status;
    for (const TerrainBounds& bounds : stale) {
        status = status ? put_f32(out, static_cast<f32>(bounds.min_x)) : status;
        status = status ? put_f32(out, static_cast<f32>(bounds.min_z)) : status;
        status = status ? put_f32(out, static_cast<f32>(bounds.max_x)) : status;
        status = status ? put_f32(out, static_cast<f32>(bounds.max_z)) : status;
    }
    return status;
}

/// The whole region.
[[nodiscard]] Status encode_whole(const terrain::RegionSnapshot& snapshot,
                                  const terrain::RegionDescription& region,
                                  Span<const TerrainBounds> stale, Array<u8>& out) noexcept {
    Status status = put_u32(out, kTerrainReplyFormat);
    status = status ? put_u64(out, snapshot.revision) : status;
    status = status ? put_summary(snapshot, region, stale, out) : status;
    return status ? put_window(snapshot, Window{0, 0, snapshot.edge - 1}, out) : status;
}

/// The tiles made since the generation the caller holds.
[[nodiscard]] Status encode_tiles(const terrain::RegionSnapshot& snapshot,
                                  const terrain::RegionDescription& region,
                                  Span<const TerrainBounds> stale, u64 held, u32 changed,
                                  Array<u8>& out) noexcept {
    Status status = put_u32(out, kTerrainTilesReplyFormat);
    status = status ? put_u64(out, snapshot.revision) : status;
    status = status ? put_u64(out, held) : status;
    status = status ? put_summary(snapshot, region, stale, out) : status;
    status = status ? put_u32(out, changed) : status;
    for (u32 slot = 0; slot < snapshot.tiles.size() && status; ++slot) {
        if (snapshot.tiles[slot].revision <= held) {
            continue;
        }
        const Window window{(slot % region.tiles) * terrain::kTileQuads,
                            (slot / region.tiles) * terrain::kTileQuads, terrain::kTileQuads};
        status = put_u32(out, slot);
        status = status ? put_window(snapshot, window, out) : status;
    }
    return status;
}

[[nodiscard]] Status encode(const terrain::RegionSnapshot& snapshot,
                            const terrain::RegionDescription& region,
                            Span<const TerrainBounds> stale, u64 held, Array<u8>& out) noexcept {
    out.clear();
    u32 changed = 0;
    for (const terrain::RegionTile& tile : snapshot.tiles.span()) {
        changed += (tile.revision > held) ? 1U : 0U;
    }
    // A terrain of another size, or another terrain, has had every tile made again.
    if (held == 0 || held >= snapshot.revision || changed == snapshot.tiles.size()) {
        return encode_whole(snapshot, region, stale, out);
    }
    return encode_tiles(snapshot, region, stale, held, changed, out);
}

}  // namespace

TerrainPreview::TerrainPreview(Allocator& allocator) noexcept
    : allocator_(&allocator),
      snapshot_(allocator),
      navigation_(allocator),
      seen_(allocator),
      grounds_(allocator),
      heightmaps_(allocator) {}

const TerrainPreview::Heightmap* TerrainPreview::find_heightmap(
    const assets::ContentHash& content) const noexcept {
    for (const Heightmap& held : heightmaps_.span()) {
        if (held.content == content) {
            return &held;
        }
    }
    return nullptr;
}

Status TerrainPreview::put_heightmap(Span<const u8> request, Array<u8>& reply) noexcept {
    Reader reader(request);
    u32 format = 0;
    if (!reader.u32_(format) || format != kTerrainHeightmapFormat) {
        return refuse("terrain.heightmap.put: the request format is not 1");
    }
    const Span<const u8> asset = request.subspan(reader.offset());
    const Expected<assets::CookedAssetHeader, Error> header =
        assets::read_cooked_header(asset.data(), asset.size());
    if (!header) {
        return make_unexpected(header.error());
    }
    if (header.value().kind != assets::AssetKind::Terrain) {
        return refuse("terrain.heightmap.put: the asset is not a terrain heightfield");
    }
    const Expected<Span<const u8>, Error> payload =
        assets::read_cooked_payload(asset.data(), asset.size(), true);
    if (!payload) {
        return make_unexpected(payload.error());
    }
    if (const Expected<terrain::HeightmapView, Error> grid =
            terrain::read_heightmap(payload.value());
        !grid) {
        return make_unexpected(grid.error());
    }
    Heightmap added(*allocator_);
    added.content = header.value().content;
    if (Status copied = added.payload.append(payload.value()); !copied) {
        return copied;
    }

    Array<Heightmap> kept(*allocator_);
    const bool full =
        find_heightmap(added.content) == nullptr && heightmaps_.size() >= kMaxTerrainHeightmaps;
    for (usize index = full ? 1 : 0; index < heightmaps_.size(); ++index) {
        if (heightmaps_[index].content == added.content) {
            continue;
        }
        if (Status pushed = kept.push_back(std::move(heightmaps_[index])); !pushed) {
            return pushed;
        }
    }
    if (Status pushed = kept.push_back(std::move(added)); !pushed) {
        return pushed;
    }
    heightmaps_ = std::move(kept);

    reply.clear();
    Status status = put_u32(reply, kTerrainHeightmapFormat);
    status = status ? put_u32(reply, static_cast<u32>(heightmaps_.size())) : status;
    for (const Heightmap& held : heightmaps_.span()) {
        status =
            status ? reply.append({held.content.bytes, assets::ContentHash::kByteLength}) : status;
    }
    return status;
}

Status TerrainPreview::attach_heightmap(ModifierStack& stack, u32 index,
                                        const assets::ContentHash& content) const noexcept {
    const Heightmap* held = find_heightmap(content);
    if (held == nullptr) {
        return refuse("terrain.evaluate: the session does not hold the heightmap the stack names");
    }
    const Expected<terrain::HeightmapView, Error> grid =
        terrain::read_heightmap(held->payload.span());
    if (!grid) {
        return make_unexpected(grid.error());
    }
    return stack.add_heightmap(index, grid.value(), content_key(content));
}

Status TerrainPreview::grounds_under(const ModifierStack& stack,
                                     const terrain::RegionDescription& region,
                                     Span<const terrain::TerrainPoint> at, Array<f32>& heights,
                                     Array<Ground>& current) const noexcept {
    struct Wanted {
        terrain::RegionSample sample;
        u64 key = 0;
        bool known = false;
    };
    Array<Wanted> wanted(*allocator_);
    const auto same_tile = [](const Wanted& a, const Wanted& b) noexcept {
        return a.sample.tile.x == b.sample.tile.x && a.sample.tile.z == b.sample.tile.z;
    };
    if (Status sized = heights.resize(at.size()); !sized) {
        return sized;
    }
    for (usize index = 0; index < at.size(); ++index) {
        Wanted want;
        want.sample = terrain::nearest_sample(region, at[index].x, at[index].z);
        // A long road keeps coming back to the tiles it is already on.
        const Wanted* beside = nullptr;
        for (const Wanted& earlier : wanted.span()) {
            beside = same_tile(earlier, want) ? &earlier : beside;
        }
        if (beside != nullptr) {
            want.key = beside->key;
        } else {
            const Expected<u64, Error> key = stack.evaluation_key(*allocator_, want.sample.tile);
            if (!key) {
                return make_unexpected(key.error());
            }
            want.key = key.value();
        }
        for (const Ground& held : grounds_.span()) {
            if (held.key == want.key && held.i == want.sample.i && held.j == want.sample.j) {
                heights[index] = held.height;
                want.known = true;
                break;
            }
        }
        if (Status pushed = wanted.push_back(want); !pushed) {
            return pushed;
        }
    }
    for (usize index = 0; index < wanted.size(); ++index) {
        if (!wanted[index].known) {
            const Expected<terrain::TerrainTile, Error> tile =
                stack.evaluate(*allocator_, wanted[index].sample.tile);
            if (!tile) {
                return make_unexpected(tile.error());
            }
            for (usize other = index; other < wanted.size(); ++other) {
                Wanted& want = wanted[other];
                if (!want.known && same_tile(want, wanted[index])) {
                    heights[other] = terrain::dequantise_height(
                        terrain::region_layout(region),
                        tile.value().stored(want.sample.i, want.sample.j));
                    want.known = other != index;
                }
            }
            wanted[index].known = true;
        }
        const Wanted& want = wanted[index];
        if (Status pushed =
                current.push_back(Ground{want.key, want.sample.i, want.sample.j, heights[index]});
            !pushed) {
            return pushed;
        }
    }
    return ok();
}

Status TerrainPreview::mark_all() noexcept {
    const auto extent = static_cast<f64>(region_.extent);
    const TerrainBounds whole{0.0, 0.0, extent, extent};
    navigation_.clear_dirty();
    return navigation_.mark_dirty({&whole, 1});
}

Status TerrainPreview::mark_changes(Span<const Seen> current) noexcept {
    const f64 extent = static_cast<f64>(region_.extent);
    Array<TerrainBounds> changed(*allocator_);
    const auto differs = [](const Seen& a, Span<const Seen> in) noexcept {
        for (const Seen& b : in) {
            if (a.identity_low == b.identity_low && a.identity_high == b.identity_high) {
                return a.digest != b.digest;
            }
        }
        return true;  // appeared or disappeared
    };
    for (const Seen& now : current) {
        if (differs(now, seen_.span())) {
            if (Status pushed = changed.push_back(clip(now.reach, extent)); !pushed) {
                return pushed;
            }
        }
    }
    for (const Seen& was : seen_.span()) {
        if (differs(was, current)) {
            if (Status pushed = changed.push_back(clip(was.reach, extent)); !pushed) {
                return pushed;
            }
        }
    }
    if (changed.empty()) {
        return ok();
    }
    // Accumulate, and keep the list bounded: past 64 regions the stale set is their union.
    Array<TerrainBounds> stale(*allocator_);
    if (Status copied = stale.append(navigation_.dirty()); !copied) {
        return copied;
    }
    for (const TerrainBounds& bounds : changed.span()) {
        bool known = false;
        for (const TerrainBounds& existing : stale.span()) {
            known = known || (existing.min_x == bounds.min_x && existing.min_z == bounds.min_z &&
                              existing.max_x == bounds.max_x && existing.max_z == bounds.max_z);
        }
        if (!known) {
            if (Status pushed = stale.push_back(bounds); !pushed) {
                return pushed;
            }
        }
    }
    if (stale.size() > 64) {
        TerrainBounds all = stale[0];
        for (const TerrainBounds& bounds : stale.span()) {
            all.min_x = (bounds.min_x < all.min_x) ? bounds.min_x : all.min_x;
            all.min_z = (bounds.min_z < all.min_z) ? bounds.min_z : all.min_z;
            all.max_x = (bounds.max_x > all.max_x) ? bounds.max_x : all.max_x;
            all.max_z = (bounds.max_z > all.max_z) ? bounds.max_z : all.max_z;
        }
        stale.clear();
        if (Status pushed = stale.push_back(all); !pushed) {
            return pushed;
        }
    }
    navigation_.clear_dirty();
    return navigation_.mark_dirty(stale.span());
}

Status TerrainPreview::evaluate(Span<const u8> request, Array<u8>& reply) noexcept {
    Reader reader(request);
    Header header;
    if (Status read = read_header(reader, header); !read) {
        return read;
    }
    const terrain::RegionDescription& region = header.region;

    ModifierStack stack(*allocator_, terrain::region_layout(region), header.low ^ header.high);
    terrain::TerrainGenerator generator;
    generator.octaves = 0;
    generator.base_height = header.base;
    stack.set_generator(generator);

    Array<Seen> current(*allocator_);
    Array<Ground> grounds(*allocator_);
    navigation::SourceDigest authored = author_region(header);
    bool moving_a_road = false;
    for (u32 index = 0; index < header.count; ++index) {
        const usize first_byte = reader.offset();
        Decoded decoded(*allocator_);
        if (Status read =
                read_modifier(reader, header.format, static_cast<f64>(region.extent), decoded);
            !read) {
            return read;
        }
        author_modifier(decoded, index, authored);
        Array<f32> heights(*allocator_);
        if (decoded.levels_to_ground) {
            const terrain::TerrainPoint first = first_position(decoded);
            const Span<const terrain::TerrainPoint> at =
                is_roadbed(decoded) ? decoded.points.span()
                                    : Span<const terrain::TerrainPoint>(&first, 1);
            if (Status levelled = grounds_under(stack, region, at, heights, grounds); !levelled) {
                return levelled;
            }
            decoded.modifier.height = heights[0];
        }
        const Expected<u32, Error> added = append(stack, decoded, heights.span());
        if (!added) {
            return make_unexpected(added.error());
        }
        if (decoded.modifier.kind == ModifierKind::Heightmap) {
            if (Status attached = attach_heightmap(stack, added.value(), decoded.heightmap);
                !attached) {
                return attached;
            }
        }
        if (decoded.in_progress) {
            moving_a_road = moving_a_road || decoded.modifier.kind == ModifierKind::RoadSpline;
            continue;
        }
        const Span<const u8> content = request.subspan(first_byte, reader.offset() - first_byte);
        // The position and the height levelled to are part of what the modifier does, so a move or
        // a change beneath a flatten or a road marks its reach as well.
        u64 content_digest = digest(content, 0xCBF29CE484222325ULL ^ index) ^
                             std::bit_cast<u32>(decoded.modifier.height);
        for (usize point = 1; point < heights.size(); ++point) {
            content_digest =
                (content_digest ^ std::bit_cast<u32>(heights[point])) * 0x100000001B3ULL;
        }
        const Seen seen{decoded.identity_low, decoded.identity_high, content_digest,
                        terrain::modifier_reach(stack.modifiers()[added.value()])};
        if (Status pushed = current.push_back(seen); !pushed) {
            return pushed;
        }
    }
    if (!reader.finished()) {
        return refuse("terrain.evaluate: bytes follow the last modifier");
    }

    if (Status updated = terrain::update_region(*allocator_, stack, region, snapshot_); !updated) {
        return updated;
    }

    const bool same_terrain =
        has_snapshot_ && header.low == terrain_low_ && header.high == terrain_high_;
    const bool same_size = region.tiles == region_.tiles && region.extent == region_.extent;
    region_ = region;
    authored_ = authored.value();
    grounds_ = std::move(grounds);
    if (same_terrain && moving_a_road) {
        // The recorded road is missing from `current`, and what stands on it may have moved with
        // it. None of that has happened yet, so what is stale waits for what is recorded.
        return encode(snapshot_, region_, navigation_.dirty(), header.held, reply);
    }
    if (!same_terrain) {
        // A terrain seen for the first time has no baked navigation to be stale against.
        navigation_.clear_dirty();
    } else if (Status marked = same_size ? mark_changes(current.span()) : mark_all(); !marked) {
        // Resizing moves every position a modifier names, so it is a change everywhere.
        return marked;
    }
    seen_ = std::move(current);
    terrain_low_ = header.low;
    terrain_high_ = header.high;
    has_snapshot_ = true;
    return encode(snapshot_, region_, navigation_.dirty(), header.held, reply);
}

}  // namespace cy::editor
