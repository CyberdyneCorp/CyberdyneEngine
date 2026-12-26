// SPDX-License-Identifier: MIT
// plant_images.h — a plant's images in the block formats a desktop device samples, decoded into
// plain texels for a device that samples none of them. plant_compress.h makes them, in the cook
// alone.

#pragma once

#include <cy/backends/rhi/capabilities.h>
#include <cy/core/base/expected.h>
#include <cy/servers/render/types.h>

#include "plant_set.h"

namespace sample::plants {

/// Decode every image held as blocks, at full size: colour to RGBA8, a normal to two channels and
/// openness to one, which is the memory they had before they were compressed or less.
[[nodiscard]] cy::Status uncompress_images(PlantSet& set);

/// Whether a device samples every block format a cooked plant set holds.
[[nodiscard]] bool samples_plant_blocks(const cy::rhi::DeviceCapabilities& capabilities) noexcept;

/// The render server's format for the image.
[[nodiscard]] cy::render::TextureFormat texture_format(const Image& image) noexcept;

}  // namespace sample::plants
