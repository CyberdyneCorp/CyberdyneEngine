// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_RTS_MAP_ROCKS_H
#define CY_SAMPLE_RTS_MAP_ROCKS_H
// map_rocks.h — a `.rockset`: the scanned rocks a map's kit can be made of (content/rocks), as
// tools/content/make_rocks.py writes them. Little-endian:
//
//     "CYROCKS1"  u32 rocks
//     a rock:     char[16] name, u32 levels, and a level: u32 first_vertex, vertices, first_index,
//                 indices
//     u32 vertices, u32 indices
//     a vertex:   f32 position[3], f32 uv[2], i16 normal[3] over 32767, i16 zero
//     an index:   u16, relative to its level's first vertex
//
// Every rock's uv is into one atlas, so one material draws them all.

#include <cy/core/base/expected.h>

#include <string>
#include <vector>

#include "map_format.h"

namespace sample::rts::map {

struct RockLevel {
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<Vec2> uvs;
    std::vector<u32> indices;
};

struct RockModel {
    std::string name;
    /// From the most detailed to the least.
    std::vector<RockLevel> levels;
};

struct RockSet {
    std::vector<RockModel> rocks;

    /// The rock named `name`, or null.
    [[nodiscard]] const RockModel* find(const char* name) const noexcept;
};

/// Decode a `.rockset`. Truncated, mistyped and out-of-range input is refused.
[[nodiscard]] cy::Status decode_rock_set(cy::Span<const u8> bytes, RockSet& out);

}  // namespace sample::rts::map

#endif  // CY_SAMPLE_RTS_MAP_ROCKS_H
