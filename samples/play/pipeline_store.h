// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLES_PLAY_PIPELINE_STORE_H
#define CY_SAMPLES_PLAY_PIPELINE_STORE_H
// Compiled pipelines, kept from one session to the next by the editor's viewport and by a played
// game.
//
// A lit surface is compiled when a world first shows it: the ground, then grass, then plants, each
// for most of a second in the frame that needed it. Kept, they are
// compiled once for a driver and a build. The device's cache holds what was loaded and what was
// made since, and the driver itself turns away another driver's.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>

#include <string>

namespace cy::play {

/// A cache that has grown past this, over many builds' shaders, is begun again.
inline constexpr u64 kMaxPipelineStoreBytes = u64{64} << 20U;

/// Give `device` what `path` holds. No file is a first session, and is success.
[[nodiscard]] Status load_pipelines(rhi::Device& device, const std::string& path) noexcept;

/// Keep what `device` holds at `path`, whole or not at all: a session killed while it writes leaves
/// the file it found.
[[nodiscard]] Status save_pipelines(rhi::Device& device, const std::string& path) noexcept;

}  // namespace cy::play

#endif  // CY_SAMPLES_PLAY_PIPELINE_STORE_H
