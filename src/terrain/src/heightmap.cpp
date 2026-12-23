// SPDX-License-Identifier: MIT
// The runtime's reader of a cooked height grid, and its bilinear sample.

#include <cy/terrain/heightmap.h>
#include <cy/terrain/region.h>

#include <algorithm>
#include <bit>
#include <cmath>

namespace cy::terrain {
namespace {

[[nodiscard]] u32 read_u32(const u8* source) noexcept {
    return static_cast<u32>(source[0]) | (static_cast<u32>(source[1]) << 8U) |
           (static_cast<u32>(source[2]) << 16U) | (static_cast<u32>(source[3]) << 24U);
}

[[nodiscard]] f32 read_f32(const u8* source) noexcept {
    return std::bit_cast<f32>(read_u32(source));
}

}  // namespace

f32 HeightmapView::height(u32 i, u32 j) const noexcept {
    const usize at = ((static_cast<usize>(j) * edge) + i) * 2;
    const auto stored = static_cast<u16>(samples[at] | (samples[at + 1] << 8U));
    return height_min + ((static_cast<f32>(stored) / 65535.0F) * (height_max - height_min));
}

f32 HeightmapView::sample(f64 u, f64 v) const noexcept {
    const auto last = static_cast<f64>(edge - 1);
    const f64 x = std::clamp(u, 0.0, 1.0) * last;
    const f64 z = std::clamp(v, 0.0, 1.0) * last;
    const u32 i = std::min(static_cast<u32>(x), edge - 2);
    const u32 j = std::min(static_cast<u32>(z), edge - 2);
    const auto fx = static_cast<f32>(x - static_cast<f64>(i));
    const auto fz = static_cast<f32>(z - static_cast<f64>(j));
    const f32 near = height(i, j) + ((height(i + 1, j) - height(i, j)) * fx);
    const f32 far = height(i, j + 1) + ((height(i + 1, j + 1) - height(i, j + 1)) * fx);
    return near + ((far - near) * fz);
}

Expected<HeightmapView, Error> read_heightmap(Span<const u8> payload) noexcept {
    if (payload.size() < kHeightmapHeaderBytes) {
        return fail(ErrorCode::InvalidArgument, "terrain: the heightmap's header is truncated");
    }
    if (read_u32(payload.data()) != kHeightmapVersion) {
        return fail(ErrorCode::Unsupported, "terrain: the heightmap's version is not 1");
    }
    HeightmapView out;
    out.edge = read_u32(payload.data() + 4);
    const u32 rows = read_u32(payload.data() + 8);
    const u32 tile_quads = read_u32(payload.data() + 12);
    out.sample_metres = read_f32(payload.data() + 24);
    out.height_min = read_f32(payload.data() + 28);
    out.height_max = read_f32(payload.data() + 32);
    if (out.edge != rows) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: a heightmap needs as many samples along z as along x");
    }
    if (tile_quads != kTileQuads || out.edge < kTileVerts || (out.edge - 1) % kTileQuads != 0 ||
        (out.edge - 1) / kTileQuads > kMaxRegionTiles) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: a heightmap covers one to sixteen whole tiles of 64 quads");
    }
    if (payload.size() !=
        kHeightmapHeaderBytes + (static_cast<usize>(out.edge) * out.edge * sizeof(u16))) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: the heightmap's samples do not match its size");
    }
    if (!std::isfinite(out.sample_metres) || !(out.sample_metres > 0.0F) ||
        !std::isfinite(out.height_min) || !std::isfinite(out.height_max) ||
        !(out.height_max > out.height_min)) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: the heightmap's spacing or height range is not usable");
    }
    out.samples = payload.subspan(kHeightmapHeaderBytes);
    return out;
}

}  // namespace cy::terrain
