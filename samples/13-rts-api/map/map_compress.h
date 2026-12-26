// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_RTS_MAP_COMPRESS_H
#define CY_SAMPLE_RTS_MAP_COMPRESS_H
// map_compress.h — a texture into the block formats a desktop device samples. In the cook and never
// in a game, which carries no texture encoder.

#include <cy/core/base/expected.h>

#include "map_format.h"

namespace sample::rts::map {

/// Encode an RGBA8 texture and its mips as `format`'s blocks. BC5 keeps red and green alone.
[[nodiscard]] cy::Status compress_texture(PixelFormat format, TextureData& texture);

}  // namespace sample::rts::map

#endif  // CY_SAMPLE_RTS_MAP_COMPRESS_H
