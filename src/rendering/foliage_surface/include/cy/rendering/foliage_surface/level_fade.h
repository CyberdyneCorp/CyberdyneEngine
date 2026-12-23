// SPDX-License-Identifier: MIT
#pragma once
// Which of a plant's levels are drawn, and how one hands over to the next.
//
// THE CHOICE IS `cy::rendering::select_lod`'s, over the same chain of coverages every mesh has,
// with its hysteresis and its cross-fade band. What this adds is the state between two frames and
// the word a draw carries to `foliage_surface.slang`: inside the band both levels are drawn, each
// keeping the pixels the other drops.

#include <cy/core/base/types.h>
#include <cy/rendering/culling/lod.h>

namespace cy::rendering::foliage {

/// `GpuDrawInstance::parameter_offset` for a draw of a plant, which no other surface reads: bits
/// 0..7 the progress, bit 8 the ARRIVING level, bit 9 that a fade is in flight at all.
[[nodiscard]] u32 pack_fade(f32 progress, bool arriving) noexcept;
inline constexpr u32 kFadeArriving = 0x100U;
inline constexpr u32 kFadeActive = 0x200U;

struct LevelDraw {
    u32 level = 0;
    /// `pack_fade`'s word, zero outside a cross-fade.
    u32 fade = 0;
};

/// The one or two levels one plant is drawn at.
struct LevelChoice {
    LevelDraw draws[2];
    u32 count = 0;
};

/// `previous` is the level drawn last frame, `kInvalidLod` before the first, and is updated.
[[nodiscard]] LevelChoice choose_levels(Span<const render::MeshLod> chain, f32 coverage,
                                        const LodSettings& settings, u32& previous) noexcept;

}  // namespace cy::rendering::foliage
