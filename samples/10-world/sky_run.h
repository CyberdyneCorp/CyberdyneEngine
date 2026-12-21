// SPDX-License-Identifier: MIT
#pragma once

// What a world draw run asks of the world fragment stage through `WorldPush::eye[3]`
// (shaders/world.slang). One lane carries the whole background choice so that `ambient[3]` stays
// free for the dive pipeline's medium switch: a submerged camera writes 1 there on every run that
// is not water, and its mirrored copy writes -1. Before the two features met, the GPU-cloud sky
// read `ambient[3]` as "send linear sky", so a dive under clouds skipped the display curve.

#include <cy/core/base/types.h>

namespace cy::sample::world {

/// A lit surface: terrain, water, foliage.
inline constexpr f32 kRunLit = 0.0F;
/// The emissive dome and the stars.
inline constexpr f32 kRunEmissive = 1.0F;
/// The dome marched through the GPU cloud volume, then tonemapped.
inline constexpr f32 kRunCloudSky = 2.0F;
/// The cloud showcase's marched dome, sent linear to the frame resolve.
inline constexpr f32 kRunLinearCloudSky = 3.0F;

/// The sky run's mode for a frame.
[[nodiscard]] constexpr f32 sky_run_mode(bool gpu_clouds, bool linear_sky) noexcept {
    if (!gpu_clouds) {
        return kRunEmissive;
    }
    return linear_sky ? kRunLinearCloudSky : kRunCloudSky;
}

/// Whether a run is background — the dome with or without clouds, or the stars. Detailed ocean
/// views put every background run at the reverse-Z clear plane so the ocean, which reaches past
/// the dome's radius, still wins against it, and so the mirrored dome is not clipped by the water
/// plane.
[[nodiscard]] constexpr bool is_background_run(f32 mode) noexcept {
    return mode > 0.5F * kRunEmissive;
}

/// Whether a run marches the GPU cloud volume, and so binds the density brick at binding 3.
[[nodiscard]] constexpr bool marches_clouds(f32 mode) noexcept {
    return mode > 0.5F * (kRunEmissive + kRunCloudSky);
}

}  // namespace cy::sample::world
