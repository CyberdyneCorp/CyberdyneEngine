// SPDX-License-Identifier: MIT
#pragma once
// What the author of a world made its navigation from, digested so that a bake is known by it on
// every machine.
//
// A bake reads world-space triangles and trunks, and the last bit of a computed position depends on
// the processor and the compiler: one that fuses a multiply with an add rounds once where another
// rounds twice. So the digest is of the records instead: the strokes, the shapes, the placements,
// the numbers as they were typed.
//
// One thing still has to be computed, which of them reach a surface: what is out of its reach must
// not make a bake stale. That is decided here only with sums of products of two `f32`s, taken in
// `f64`. Such a product is exact, so fusing it into the sum changes nothing, and every other
// operation is one IEEE 754 rounds alike everywhere. The reach has a margin, so what the gatherer
// finds under a surface is always in the digest, and a little that it does not may be as well.

#include <cy/core/math/shapes.h>
#include <cy/editor/foliage_service.h>
#include <cy/editor/terrain_service.h>
#include <cy/navigation/source_digest.h>
#include <cy/scene/serialization/worldfile.h>

#include <string>
#include <vector>

namespace cy::sample::editor_window {

/// A mesh by what its author wrote.
struct AuthoredMesh {
    /// Of the primitive's parameters or of the import that made it.
    u64 digest = 0;
    /// A box around it, in its own space.
    Aabb box;
};

/// The records of one navigation world, added in node order.
class NavigationAuthor {
public:
    /// Takes the placement of every node, and the surfaces and areas of navigation world `id`.
    NavigationAuthor(const scene::serialization::World& world, u32 id);

    /// The mesh the node at `row` draws, unless it is out of every surface's reach.
    void add_mesh(usize row, const AuthoredMesh& mesh);
    /// The terrain the node at `row` is, and the strokes that paint trees within a surface's reach.
    void add_terrain(usize row, const editor::TerrainPreview& terrain,
                     const editor::FoliagePreview* foliage);

    [[nodiscard]] u64 value() const noexcept { return digest_.value(); }

private:
    /// A node's place in the world, composed as `Transform` composes one, and the digest of the
    /// transforms that put it there.
    struct Placement {
        Quat rotation;
        Vec3 scale{1.0F, 1.0F, 1.0F};
        /// The two together.
        f32 basis[3][3] = {};
        f32 origin[3] = {};
        u64 authored = 0;
    };
    struct Box {
        f64 low[3] = {};
        f64 high[3] = {};
    };

    [[nodiscard]] static Placement placement_of(const Transform& local, const Placement* parent);
    /// Of the node at `row`, when those of the rows before it are known.
    [[nodiscard]] Placement placement_at(const scene::serialization::World& world, usize row) const;
    [[nodiscard]] static Box placed(const Placement& at, const Aabb& box) noexcept;
    /// `from_above` leaves the heights out, for what stands on a height nobody typed.
    [[nodiscard]] bool within_reach(const Box& box, bool from_above) const noexcept;
    /// Those that can grow a tree with wood under a surface: `radius` is the brush's and the
    /// tree's.
    [[nodiscard]] std::vector<foliage::PaintDab> dabs_in_reach(Vec3 origin, f32 extent,
                                                               Span<const foliage::PaintDab> dabs,
                                                               f64 radius) const;
    [[nodiscard]] bool add_strokes(Vec3 origin, f32 extent, const foliage::PaintRequest& strokes,
                                   Span<const std::string> plants);

    std::vector<Placement> placements_;
    /// Of the surfaces that take ground in.
    std::vector<Box> surfaces_;
    navigation::SourceDigest digest_;
};

}  // namespace cy::sample::editor_window
