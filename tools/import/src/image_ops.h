// SPDX-License-Identifier: MIT
#pragma once
// What the texture importer shares with image_data.cpp and the model importers, and offers nobody
// else.

#include <cy/import/texture.h>

namespace cy::import {

/// Halve an image's dimensions with a box filter, in the colour space `srgb` names.
[[nodiscard]] Expected<ImageData, Error> downsample(const ImageData& source, bool srgb) noexcept;

/// How an image becomes a cooked texture's payload.
struct TextureCook {
    TextureFormat format = TextureFormat::BC7;
    bool srgb = false;
    bool mips = true;
    bool preserve_alpha_coverage = false;
    /// The longest edge the result may have; a larger image is halved until it fits. Zero is any.
    u32 max_edge = 4096;
};

/// Append the cooked payload of `image`, header first: the one writer of the record every importer
/// that makes a texture uses.
[[nodiscard]] Status cook_texture(ImageData image, const TextureCook& cook,
                                  Array<u8>& out) noexcept;

}  // namespace cy::import
