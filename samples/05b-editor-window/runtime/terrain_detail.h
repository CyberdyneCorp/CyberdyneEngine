// SPDX-License-Identifier: MIT
#pragma once
// The editor's terrain as tiles of the level each needs.
//
// `terrain::DetailMesh` makes the hierarchy and `terrain::DetailSelection` picks from it. This lays
// the two out as one mesh of the authored frame (every tile's vertices, then the triangle lists
// they are drawn with) and turns a picked tile into a range of it.

#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/core/memory/allocator.h>
#include <cy/import/mesh.h>
#include <cy/terrain/detail.h>
#include <cy/terrain/region.h>

#include <memory>
#include <vector>

namespace cy::sample::editor_window {

/// A chosen tile as a draw: `index_count` indices from `first_index`, `vertex_offset` added to
/// each. All three count from the terrain mesh's own start.
struct TerrainPatch {
    Aabb bounds;
    u32 first_index = 0;
    u32 index_count = 0;
    u32 vertex_offset = 0;
    /// Another one each time the tile's surface is written, and no other tile's.
    u64 revision = 0;
};

class TerrainDetail {
public:
    explicit TerrainDetail(Allocator& allocator) noexcept;

    /// Make the hierarchy over a region, and the mesh that holds all of it.
    [[nodiscard]] Status build(const terrain::RegionSnapshot& snapshot,
                               import::MeshData& mesh) noexcept;
    /// Bring both up to date with a region of the same size of which `tiles` changed. `written`
    /// gets the first vertex of each block of `kDetailTileVertices` that did.
    [[nodiscard]] Status update(const terrain::RegionSnapshot& snapshot, Span<const u32> tiles,
                                import::MeshData& mesh, std::vector<u32>& written) noexcept;

    /// The tiles to draw for the `placement`th terrain in the scene, standing at `matrix`.
    [[nodiscard]] Status select(usize placement, const Mat4& matrix, Vec3 eye,
                                f32 pixels_per_radian, std::vector<TerrainPatch>& out) noexcept;

    void set_policy(const terrain::DetailPolicy& policy) noexcept { policy_ = policy; }
    [[nodiscard]] const terrain::DetailPolicy& policy() const noexcept { return policy_; }

private:
    [[nodiscard]] Status write_indices(import::MeshData& mesh) noexcept;

    Allocator* allocator_;
    terrain::DetailMesh mesh_;
    terrain::DetailPolicy policy_;
    /// One a placement: each remembers its own last camera.
    std::vector<std::unique_ptr<terrain::DetailSelection>> selections_;
    /// `TerrainPatch::revision` of each node, and the last one given.
    std::vector<u64> revisions_;
    u64 revision_ = 0;
    Array<terrain::DetailPick> picks_;
    Array<u32> touched_;
};

}  // namespace cy::sample::editor_window
