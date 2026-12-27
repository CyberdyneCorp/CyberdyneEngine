// SPDX-License-Identifier: MIT
// plant_compress.h — a plant's images into the block formats a desktop device samples. In the cook
// and never in a game, which carries no texture encoder.

#pragma once

#include <cy/core/base/expected.h>

#include "plant_set.h"

namespace sample::plants {

/// Encode an RGBA8 image and its mips as `format`, whose channels are the image's first: BC5 keeps
/// red and green, BC4 red.
[[nodiscard]] cy::Status compress_image(ImageFormat format, Image& image);

}  // namespace sample::plants
