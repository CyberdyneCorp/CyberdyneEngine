#pragma once
// Between build.cpp, which every game links, and build_recast.cpp, which only a tool does.
//
// build.cpp cannot name the function Recast implements without the linker bringing Recast into
// every program that reads a navigation mesh, so it holds a pointer that `use_recast()` sets.

#include <cy/core/base/expected.h>
#include <cy/navigation/build.h>

namespace cy::navigation::detail {

/// The triangles that survived `NavBuildParams`' declared filters, and the area each carries —
/// `kAreaNull` where the slope limit rejected it.
///
/// It is a struct rather than three parameters because the whole point of it is that BOTH back ends
/// see the SAME triangles: filtering is build.cpp's, once, above the choice of back end. A back end
/// that filtered for itself would make the two produce different meshes from one input, and the
/// suite that compares them would be comparing two different questions.
struct FilteredGeometry {
    Span<const Vec3> vertices;
    Span<const u32> indices;
    Span<const AreaType> areas;
    Span<const NavPillar> pillars;
};

using RecastBuilder = Expected<NavTileData, Error> (*)(Allocator& allocator,
                                                       const NavBuildParams& params,
                                                       const FilteredGeometry& geometry,
                                                       TileCoord coord, const Aabb& bounds,
                                                       NavBuildReport& report) noexcept;

/// Recast's builder from here on. A tile may be built on any thread, so the pointer is atomic.
void set_recast_builder(RecastBuilder builder) noexcept;

}  // namespace cy::navigation::detail
