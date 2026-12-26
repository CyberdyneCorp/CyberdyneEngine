// SPDX-License-Identifier: MIT
#pragma once
// The engine side of the editor's foliage brush: `foliage.evaluate`.
//
// The editor records each paint or erase stroke in its document and sends the whole ordered stack
// after every change, as it does the terrain's. `cy::foliage` places the plants and lays the grass
// on the terrain this session last evaluated, and the viewport host draws what is held here. When
// the terrain changes the same strokes are placed again, so plants follow a sculpt without being
// asked to.
//
// FOLIAGE.EVALUATE REQUEST (schema 1), little-endian; a text is a u32 length and its bytes:
//   u32 format = 1, u128 terrain, u64 seed,
//   u32 species_count, then per species: text key, u8 grass, f32 spacing, f32 scale_min,
//     f32 scale_max, f32 max_lean_degrees (a grass's four are not read),
//   u32 stroke_count, then per stroke: u32 species (0xFFFFFFFF for an erase of all), u8 op (paint,
//     erase), u8 enabled (0 no, 1 yes, 2 still being made), f32 radius, f32 falloff, f32 density,
//     f32 min_slope, f32 max_slope (degrees), f32 min_height, f32 max_height (metres),
//     u32 dab_count, dab_count x (f32 x, f32 z, f32 pressure). Positions are normalised over the
//     terrain's extent; every length is in metres.
// Strokes sent before their terrain are kept and placed when it arrives.
//
// REPLY:
//   u32 format = 1, u64 generation, u64 terrain_generation (zero while the terrain is not this
//   session's), u32 rebuilt_clusters, u32 species_count, then per species in the request's order:
//   u32 grown, u32 refused_by_slope, u32 refused_by_height, u32 refused_by_ground. A plant counts
//   plants; a grass counts square metres.

#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/foliage/painting.h>

#include <string>

namespace cy::editor {

class TerrainPreview;

/// The one request format this build reads.
inline constexpr u32 kFoliageRequestFormat = 1;
/// The one reply format this build writes.
inline constexpr u32 kFoliageReplyFormat = 1;
/// The most strokes one stack may hold.
inline constexpr u32 kMaxFoliageStrokes = 4096;
/// The most samples all of a stack's strokes may hold together.
inline constexpr u32 kMaxFoliageDabs = 1U << 20U;

/// One session's painted foliage, and the strokes it was placed from.
class FoliagePreview {
public:
    explicit FoliagePreview(Allocator& allocator) noexcept;

    FoliagePreview(const FoliagePreview&) = delete;
    FoliagePreview& operator=(const FoliagePreview&) = delete;

    /// Decode, place and encode one `foliage.evaluate`. On a refusal nothing changes and the error
    /// names the problem.
    [[nodiscard]] Status evaluate(Span<const u8> request, const TerrainPreview& terrain,
                                  Array<u8>& reply) noexcept;

    /// The terrain was evaluated: place the strokes held on it. Another terrain's strokes grow
    /// nothing on this one.
    void follow(const TerrainPreview& terrain) noexcept;

    [[nodiscard]] const foliage::PaintedFoliage& painted() const noexcept { return painted_; }
    /// The species' keys, in the order of `painted().species()`.
    [[nodiscard]] Span<const std::string> keys() const noexcept { return stack_.keys.span(); }
    /// The enabled strokes `painted()` was placed from, as the editor sent them: a sample's place
    /// is a share of the terrain's extent. None when they are another terrain's.
    [[nodiscard]] foliage::PaintRequest strokes(const TerrainPreview& terrain) const noexcept;

private:
    /// A decoded request. Its samples are normalised, so that a resized terrain keeps them.
    struct Stack {
        u64 terrain_low = 0;
        u64 terrain_high = 0;
        u64 seed = 0;
        Array<std::string> keys;
        Array<foliage::PaintSpecies> species;
        Array<foliage::PaintStroke> strokes;
        Array<foliage::PaintDab> dabs;

        explicit Stack(Allocator& allocator) noexcept
            : keys(allocator), species(allocator), strokes(allocator), dabs(allocator) {}
    };

    [[nodiscard]] static Status decode(Span<const u8> request, Stack& out) noexcept;
    [[nodiscard]] static bool stands_on(const Stack& stack, const TerrainPreview& terrain) noexcept;
    [[nodiscard]] Status place(const Stack& stack, const TerrainPreview& terrain) noexcept;

    Allocator* allocator_;
    Stack stack_;
    foliage::PaintedFoliage painted_;
};

}  // namespace cy::editor
