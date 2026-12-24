// SPDX-License-Identifier: MIT
#ifndef CY_EDITOR_WINDOW_PIPELINE_STORE_H
#define CY_EDITOR_WINDOW_PIPELINE_STORE_H
// The viewport's compiled pipelines, kept from one session to the next.
//
// A lit surface is compiled when a world first shows it: the ground, then grass, then plants, each
// for most of a second in the frame that needed it, while somebody was painting. Kept, they are
// compiled once for a driver and a build. The device's cache holds what was loaded and what was
// made since, and the driver itself turns away another driver's.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>

#include <string>

namespace cy::sample::editor_window {

/// A cache that has grown past this, over many builds' shaders, is begun again.
inline constexpr u64 kMaxPipelineStoreBytes = u64{64} << 20U;

/// `CY_EDITOR_PIPELINE_CACHE` when it is set, else a file in the user's cache directory. Empty when
/// there is no such directory, and then nothing is kept.
[[nodiscard]] std::string pipeline_store_path();

/// Give `device` what `path` holds. No file is a first session, and is success.
[[nodiscard]] Status load_pipelines(rhi::Device& device, const std::string& path) noexcept;

/// Keep what `device` holds at `path`, whole or not at all: a session killed while it writes leaves
/// the file it found.
[[nodiscard]] Status save_pipelines(rhi::Device& device, const std::string& path) noexcept;

}  // namespace cy::sample::editor_window

#endif  // CY_EDITOR_WINDOW_PIPELINE_STORE_H
