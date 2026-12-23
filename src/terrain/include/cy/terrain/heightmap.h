// SPDX-License-Identifier: MIT
#pragma once
// An imported height grid as the modifier stack reads it.
//
// `tools/import/include/cy/import/heightfield.h` owns the source formats: it takes a raw grid whose
// dimensions, sample format, spacing and range the author declared, and cooks one versioned
// payload. This is the runtime's reader of that payload, so a stack can stand on an imported
// surface. It guesses nothing either: a payload that is not square, not tiled in whole terrain
// tiles, or larger than an author's region is refused by name.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>

namespace cy::terrain {

/// The cooked payload version this build reads.
inline constexpr u32 kHeightmapVersion = 1;
/// The bytes of a cooked payload before its samples.
inline constexpr usize kHeightmapHeaderBytes = 40;

/// A cooked height grid, borrowed: the payload must outlive it.
struct HeightmapView {
    /// Samples along each edge: whole tiles plus the shared last line.
    u32 edge = 0;
    f32 sample_metres = 0.0F;
    f32 height_min = 0.0F;
    f32 height_max = 0.0F;
    /// `edge * edge` little-endian u16 samples, rows along x, normalised over the range.
    Span<const u8> samples;

    /// One stored sample, in metres. `i` and `j` are below `edge`.
    [[nodiscard]] f32 height(u32 i, u32 j) const noexcept;
    /// The surface at a fraction of the grid along x and z, bilinear between samples and clamped to
    /// the edge outside zero to one.
    [[nodiscard]] f32 sample(f64 u, f64 v) const noexcept;
};

/// Read a cooked heightfield payload.
[[nodiscard]] Expected<HeightmapView, Error> read_heightmap(Span<const u8> payload) noexcept;

}  // namespace cy::terrain
