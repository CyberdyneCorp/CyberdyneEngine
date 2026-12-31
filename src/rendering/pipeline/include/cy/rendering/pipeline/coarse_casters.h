// SPDX-License-Identifier: MIT
#pragma once
// Fewer triangles for a mesh that throws a small shadow.
//
// In a shadow map whose texels are eight centimetres wide a soldier is twenty of them tall, and the
// folds of his sleeve are none. `coarse_casters` puts the vertices of a mesh into the cells of a
// grid, takes one of them for each cell, and keeps the triangles that still have three corners. No
// vertex is made: the result is another list of indices into the same vertices, so a skinned mesh
// is posed once and is drawn from either list.
//
// WHAT IS KEPT TOGETHER. Vertices at one place are in one cell, so a closed mesh stays closed along
// its seams. Vertices of different `parts` (the joints that move them) are never one, so an arm
// that hangs by the side at rest is not sewn to it.
//
// WHAT IT MAY BE OFF BY is how far a vertex is from the one that stands for it, at most the
// diagonal of a cell: `CoarseLevel::error` is the farthest. A map whose texels are larger than that
// does not show it (`coarse_level`).

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>

namespace cy::rendering::pipeline {

/// Append to `out` the triangles of `indices` that are left with cells of `cell` metres. `parts`
/// has a number for each vertex, or is empty for a mesh of one part. `error` is how
/// far the corner that moved farthest did, metres.
[[nodiscard]] Status coarse_casters(Span<const Vec3> positions, Span<const u32> parts,
                                    Span<const u32> indices, f32 cell, Array<u32>& out,
                                    f32& error) noexcept;

inline constexpr u32 kCoarseLevels = 5;

/// One coarser list of a mesh, in some buffer of indices.
struct CoarseLevel {
    u32 first_index = 0;
    /// 0 for a level that there is none of.
    u32 index_count = 0;
    /// How far the shadow may be from the mesh's own, in the mesh's metres.
    f32 error = 0.0F;
};

/// The side of the cells of `level` for a mesh that is `across` metres from corner to corner.
[[nodiscard]] constexpr f32 coarse_cell(f32 across, u32 level) noexcept {
    constexpr f32 kParts[kCoarseLevels] = {90.0F, 64.0F, 45.0F, 32.0F, 22.0F};
    return across / kParts[level < kCoarseLevels ? level : kCoarseLevels - 1U];
}

/// A run of a mesh's indices that is drawn by itself.
struct IndexRun {
    u32 first = 0;
    u32 count = 0;
};

/// The coarser lists of a mesh, `kCoarseLevels` for each of its runs.
class CoarseMesh {
public:
    explicit CoarseMesh(Allocator& allocator) noexcept : indices_(allocator), levels_(allocator) {}

    /// A run of few triangles gets none, and neither does a level that saves too little.
    [[nodiscard]] Status build(Span<const Vec3> positions, Span<const u32> parts,
                               Span<const u32> indices, Span<const IndexRun> runs) noexcept;
    /// To be put behind the mesh's own, wherever that is.
    [[nodiscard]] Span<const u32> indices() const noexcept { return indices_.span(); }
    /// The levels of a run, whose `first_index` counts in `indices()`.
    [[nodiscard]] Span<const CoarseLevel> levels(u32 run) const noexcept;
    /// How many times the last build put all the vertices into a grid, which is most of its work:
    /// once for a level at the most, however many runs there are.
    [[nodiscard]] u32 grids() const noexcept { return grids_; }

private:
    /// `run` with each vertex as the one that `stands` for it, if that saves enough of `finer`.
    [[nodiscard]] Status add_level(Span<const Vec3> positions, Span<const u32> stands,
                                   Span<const u32> run, u32& finer, CoarseLevel& made) noexcept;

    Array<u32> indices_;
    Array<CoarseLevel> levels_;
    u32 grids_ = 0;
};

/// The coarsest of `levels`, which go from fine to coarse, that is off by no more than `allowed`
/// of the mesh's metres; null for none.
[[nodiscard]] const CoarseLevel* coarse_level(Span<const CoarseLevel> levels, f32 allowed) noexcept;

}  // namespace cy::rendering::pipeline
