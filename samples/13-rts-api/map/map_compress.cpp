// SPDX-License-Identifier: MIT
// map_compress.cpp — see map_compress.h.

#include "map_compress.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/import/block_encode.h>

namespace sample::rts::map {

cy::Status compress_texture(PixelFormat format, TextureData& texture) {
    if (texture.format != PixelFormat::Rgba8 || format == PixelFormat::Rgba8) {
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "a texture is compressed once, from RGBA8 to a block format");
    }
    const cy::import::TextureFormat importer = format == PixelFormat::Bc5
                                                   ? cy::import::TextureFormat::BC5
                                                   : cy::import::TextureFormat::BC7;
    cy::Array<u8> blocks(cy::system_allocator(cy::MemoryDomain::Assets));
    if (cy::Status encoded = cy::import::encode_mip_chain(
            {texture.pixels.data(), texture.pixels.size()}, texture.width, texture.height,
            texture.mips, 4, importer, blocks);
        !encoded) {
        return encoded;
    }
    texture.format = format;
    texture.pixels.assign(blocks.begin(), blocks.end());
    return cy::ok();
}

}  // namespace sample::rts::map
