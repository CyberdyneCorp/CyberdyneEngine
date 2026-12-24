// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_RTS_MAP_BLOCKS_H
#define CY_SAMPLE_RTS_MAP_BLOCKS_H
// map_blocks.h — a cooked texture into the importer's block formats, and back into RGBA8 for a
// device that samples none of them.

#include <cy/core/base/expected.h>

#include "map_format.h"

namespace sample::rts::map {

/// Encode an RGBA8 texture and its mips as `format`'s blocks. BC5 keeps red and green alone.
[[nodiscard]] cy::Status compress_texture(PixelFormat format, TextureData& texture);

/// Decode a texture's blocks to RGBA8 from level `first_level` down, or its last level when it has
/// fewer. An RGBA8 texture is left as it is.
[[nodiscard]] cy::Status uncompress_texture(u32 first_level, TextureData& texture);

/// `uncompress_texture` over every texture of the set's layers.
[[nodiscard]] cy::Status uncompress_layers(u32 first_level, LayerSet& layers);

}  // namespace sample::rts::map

#endif  // CY_SAMPLE_RTS_MAP_BLOCKS_H
