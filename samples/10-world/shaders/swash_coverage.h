// SPDX-License-Identifier: MIT
#pragma once

// Shared by the fragment shader and the CPU regression test. The straight
// column is in metres. Foam can cover a thinner film than clear water.
#ifdef __cplusplus
#    include <algorithm>
namespace cy::sample::world {
inline
#endif
    float swashCoverage(float column, float foam) {
#ifdef __cplusplus
    const float t = std::clamp(column * 5.0F, 0.0F, 1.0F);
#else
    float t = saturate(column * 5.0);
#endif
    float film = t * t * (3.0F - 2.0F * t);
    return film + (1.0F - film) * foam * (t < 0.1F ? t * 10.0F : 1.0F);
}
#ifdef __cplusplus
}  // namespace cy::sample::world
#endif
