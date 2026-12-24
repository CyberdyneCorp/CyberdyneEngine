// SPDX-License-Identifier: MIT
// level_fade.cpp — see level_fade.h.

#include <cy/core/math/scalar.h>
#include <cy/rendering/foliage_surface/level_fade.h>

#include <cmath>

namespace cy::rendering::foliage {

u32 pack_fade(f32 progress, bool arriving) noexcept {
    const auto steps = static_cast<u32>(std::lround(math::clamp(progress, 0.0F, 1.0F) * 255.0F));
    return steps | (arriving ? kFadeArriving : 0U) | kFadeActive;
}

LevelChoice choose_levels(Span<const render::MeshLod> chain, f32 coverage,
                          const LodSettings& settings, u32& previous) noexcept {
    const LodSelection selected = select_lod(chain, coverage, 0.0F, settings, previous);
    previous = selected.level;
    LevelChoice choice;
    choice.count = 1;
    choice.draws[0].level = selected.level;
    if (selected.fade_to == kInvalidLod) {
        return choice;
    }
    choice.count = 2;
    choice.draws[0].fade = pack_fade(selected.fade, false);
    choice.draws[1] = LevelDraw{selected.fade_to, pack_fade(selected.fade, true)};
    return choice;
}

}  // namespace cy::rendering::foliage
