// SPDX-License-Identifier: MIT
#pragma once
// What the texture importer shares with image_data.cpp and offers nobody else.

#include <cy/import/texture.h>

namespace cy::import {

/// Halve an image's dimensions with a box filter, in the colour space `srgb` names.
[[nodiscard]] Expected<ImageData, Error> downsample(const ImageData& source, bool srgb) noexcept;

}  // namespace cy::import
