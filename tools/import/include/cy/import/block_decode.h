// SPDX-License-Identifier: MIT
#ifndef CY_IMPORT_BLOCK_DECODE_H
#define CY_IMPORT_BLOCK_DECODE_H
// Block-compressed texels read back into RGBA8: what a loader uploads on a device that samples no
// BC format, which most mobile GPUs do not.
//
// IT READS WHAT block_encode.h WRITES and refuses the rest by name: BC7 mode 6 and no other mode,
// BC5 and BC4. The arithmetic is the formats' own integer interpolation, so the bytes are the
// texels a device that samples the blocks reads.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/import/texture.h>

namespace cy::import {

/// Decode one BC7 block to sixteen RGBA8 texels, row by row. False when it is not mode 6.
[[nodiscard]] bool decode_bc7_block(const u8 block[16], u8 rgba[64]) noexcept;

/// Decode one BC4 block to sixteen values, row by row. Both of the format's modes.
void decode_bc4_block(const u8 block[8], u8 values[16]) noexcept;

/// Decode a chain `encode_mip_chain` wrote, from level `first_level` down, appending each level's
/// RGBA8 texels to `out`. BC5's two channels go to red and green and BC4's one to red, with the
/// other colours zero and alpha 255.
/// `width` and `height` are level zero's. Refuses a format it does not read and a chain cut short.
[[nodiscard]] Status decode_mip_chain(Span<const u8> blocks, u32 width, u32 height, u32 mip_count,
                                      u32 first_level, TextureFormat format,
                                      Array<u8>& out) noexcept;

}  // namespace cy::import

#endif  // CY_IMPORT_BLOCK_DECODE_H
