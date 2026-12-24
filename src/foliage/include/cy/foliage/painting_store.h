#pragma once
// SPDX-License-Identifier: MIT
// Painted foliage as a package holds it: the plants and the grass where they were placed, without
// the strokes they came from.
//
// A game that placed them again at launch would need the terrain's modifiers and both evaluators,
// and where a tree stands would depend on the build that ran them. A plant is sixteen bytes and a
// patch of grass thirty-two, so the placed form is what is stored.

#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/foliage/painting.h>

#include <string>

namespace cy::foliage {

/// The stored form's version. A reader refuses any other.
inline constexpr u32 kStoredPaintVersion = 1;

/// Painted foliage as it was read back, with the key of each species it lists.
struct StoredFoliage {
    PaintedFoliage painted;
    /// One for each of `painted.species()`.
    Array<std::string> keys;

    explicit StoredFoliage(Allocator& allocator) noexcept : painted(allocator), keys(allocator) {}
};

/// Append `painted` to `out`, naming its species by `keys`, one for each. A species that nothing
/// grew of is left out, and so are the counts of what was refused. Equal foliage gives equal bytes.
[[nodiscard]] Status write_painted(const PaintedFoliage& painted, Span<const std::string> keys,
                                   Array<u8>& out) noexcept;

/// Read what `write_painted` wrote: the same instances and patches, in the same order. Refuses
/// another version, a count the payload does not hold, a species that is not listed, clusters out
/// of order, and anything after them.
[[nodiscard]] Expected<StoredFoliage, Error> read_painted(Allocator& allocator,
                                                          Span<const u8> bytes) noexcept;

}  // namespace cy::foliage
