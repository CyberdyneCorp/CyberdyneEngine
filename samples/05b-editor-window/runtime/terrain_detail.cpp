// SPDX-License-Identifier: MIT
// The authored terrain's tiles, laid out as one mesh and picked for a camera.

#include "terrain_detail.h"

#include <algorithm>
#include <cstring>

namespace cy::sample::editor_window {
namespace {

using terrain::kDetailTileVertices;

[[nodiscard]] terrain::DetailLattice lattice_of(const terrain::RegionSnapshot& snapshot) noexcept {
    const u32 tiles = (snapshot.edge - 1) / terrain::kTileQuads;
    return {tiles, tiles, snapshot.positions.span(), snapshot.normals.span(),
            snapshot.holes.span()};
}

}  // namespace

TerrainDetail::TerrainDetail(Allocator& allocator) noexcept
    : allocator_(&allocator), mesh_(allocator), picks_(allocator), touched_(allocator) {}

Status TerrainDetail::write_indices(import::MeshData& mesh) noexcept {
    mesh.indices.clear();
    for (u32 pattern = 0; pattern < terrain::kEdgePatterns; ++pattern) {
        if (Status added = terrain::append_edge_pattern(pattern, mesh.indices); !added) {
            return added;
        }
    }
    return mesh.indices.append(mesh_.open_indices());
}

Status TerrainDetail::build(const terrain::RegionSnapshot& snapshot,
                            import::MeshData& mesh) noexcept {
    selections_.clear();
    Status done = mesh_.build(lattice_of(snapshot));
    revisions_.resize(mesh_.nodes().size());
    std::ranges::generate(revisions_, [this] { return ++revision_; });
    done = done ? mesh.positions.append(snapshot.positions.span()) : done;
    done = done ? mesh.positions.append(mesh_.positions()) : done;
    done = done ? mesh.normals.append(snapshot.normals.span()) : done;
    done = done ? mesh.normals.append(mesh_.normals()) : done;
    return done ? write_indices(mesh) : done;
}

Status TerrainDetail::update(const terrain::RegionSnapshot& snapshot, Span<const u32> tiles,
                             import::MeshData& mesh, std::vector<u32>& written) noexcept {
    written.clear();
    if (Status updated = mesh_.update(lattice_of(snapshot), tiles, touched_); !updated) {
        return updated;
    }
    const auto copy = [&](u32 node, Span<const Vec3> positions, Span<const Vec3> normals,
                          usize from) {
        constexpr usize kBytes = kDetailTileVertices * sizeof(Vec3);
        const usize to = usize{node} * kDetailTileVertices;
        std::memcpy(mesh.positions.data() + to, positions.data() + from, kBytes);
        std::memcpy(mesh.normals.data() + to, normals.data() + from, kBytes);
        written.push_back(static_cast<u32>(to));
        revisions_[node] = ++revision_;
    };
    for (const u32 tile : tiles) {
        copy(tile, snapshot.positions.span(), snapshot.normals.span(),
             usize{tile} * kDetailTileVertices);
    }
    for (const u32 node : touched_) {
        copy(node, mesh_.positions(), mesh_.normals(),
             usize{node - mesh_.level_zero_count()} * kDetailTileVertices);
    }
    return write_indices(mesh);
}

Status TerrainDetail::select(usize placement, const Mat4& matrix, Vec3 eye, f32 pixels_per_radian,
                             std::vector<TerrainPatch>& out) noexcept {
    out.clear();
    const Expected<Mat4, Error> to_terrain = inverse(matrix);
    if (!to_terrain) {
        // Scaled to nothing along an axis: there is no surface to see.
        return ok();
    }
    while (selections_.size() <= placement) {
        selections_.push_back(std::make_unique<terrain::DetailSelection>(*allocator_));
    }
    // Distances are measured in the terrain's own metres. Under a scale that is not the same along
    // every axis an error may be drawn larger than a distance by the ratio of the two.
    const f32 scales[3] = {length(matrix.columns[0].xyz()), length(matrix.columns[1].xyz()),
                           length(matrix.columns[2].xyz())};
    const f32 least = std::max(*std::ranges::min_element(scales), 1.0e-6F);
    const f32 stretch = *std::ranges::max_element(scales) / least;
    terrain::DetailView view;
    view.eye = (*to_terrain * Vec4{eye.x, eye.y, eye.z, 1.0F}).xyz();
    view.pixels_per_radian = pixels_per_radian * stretch;
    if (Status picked = selections_[placement]->select(mesh_, view, policy_, picks_); !picked) {
        return picked;
    }
    for (const terrain::DetailPick& pick : picks_) {
        const terrain::DetailNode& node = mesh_.nodes()[pick.node];
        TerrainPatch patch;
        patch.bounds = node.bounds;
        patch.vertex_offset = pick.node * kDetailTileVertices;
        patch.first_index =
            node.open ? (terrain::kEdgePatterns * terrain::kPatternIndices) + node.first_index
                      : pick.coarser_edges * terrain::kPatternIndices;
        patch.index_count = node.open ? node.index_count : terrain::kPatternIndices;
        patch.revision = revisions_[pick.node];
        out.push_back(patch);
    }
    return ok();
}

}  // namespace cy::sample::editor_window
