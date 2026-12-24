#pragma once
// SPDX-License-Identifier: MIT
// An authored region as a package holds it: evaluated, without the modifiers it came from.
//
// Heights, texels and holes are stored. The mesh is not: it follows from them, and `mesh_region()`
// makes it with what `evaluate_region()` makes it with, so the surface a game draws is the
// editor's.

#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/terrain/region.h>

namespace cy::terrain {

/// The stored form's version. A reader refuses any other.
inline constexpr u32 kStoredRegionVersion = 1;

/// An evaluated region as it was read back, meshed again from its samples.
struct StoredRegion {
    RegionDescription region;
    RegionSnapshot snapshot;

    explicit StoredRegion(Allocator& allocator) noexcept : snapshot(allocator) {}
};

/// Append `snapshot`, which was evaluated for `region`, to `out`. Equal regions give equal bytes.
[[nodiscard]] Status write_region(const RegionDescription& region, const RegionSnapshot& snapshot,
                                  Array<u8>& out) noexcept;

/// Read what `write_region` wrote. Refuses another version, a size that is not the samples', and
/// anything after them.
[[nodiscard]] Expected<StoredRegion, Error> read_region(Allocator& allocator,
                                                        Span<const u8> bytes) noexcept;

}  // namespace cy::terrain
