// SPDX-License-Identifier: MIT
// map_blocks.cpp — see map_blocks.h.

#include "map_blocks.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/import/block_decode.h>
#include <cy/import/block_encode.h>

#include <algorithm>

namespace sample::rts::map {
namespace {

using cy::Status;

[[nodiscard]] cy::import::TextureFormat importer_format(PixelFormat format) noexcept {
    return format == PixelFormat::Bc5 ? cy::import::TextureFormat::BC5
                                      : cy::import::TextureFormat::BC7;
}

[[nodiscard]] cy::Span<const u8> pixels_of(const TextureData& texture) noexcept {
    return {texture.pixels.data(), texture.pixels.size()};
}

}  // namespace

Status compress_texture(PixelFormat format, TextureData& texture) {
    if (texture.format != PixelFormat::Rgba8 || format == PixelFormat::Rgba8) {
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "a texture is compressed once, from RGBA8 to a block format");
    }
    cy::Array<u8> blocks(cy::system_allocator(cy::MemoryDomain::Assets));
    if (Status encoded =
            cy::import::encode_mip_chain(pixels_of(texture), texture.width, texture.height,
                                         texture.mips, 4, importer_format(format), blocks);
        !encoded) {
        return encoded;
    }
    texture.format = format;
    texture.pixels.assign(blocks.begin(), blocks.end());
    return cy::ok();
}

Status uncompress_texture(u32 first_level, TextureData& texture) {
    if (texture.format == PixelFormat::Rgba8) {
        return cy::ok();
    }
    const u32 first = std::min(first_level, texture.mips - 1U);
    cy::Array<u8> texels(cy::system_allocator(cy::MemoryDomain::Assets));
    if (Status decoded = cy::import::decode_mip_chain(pixels_of(texture), texture.width,
                                                      texture.height, texture.mips, first,
                                                      importer_format(texture.format), texels);
        !decoded) {
        return decoded;
    }
    texture.format = PixelFormat::Rgba8;
    texture.width = std::max(texture.width >> first, 1U);
    texture.height = std::max(texture.height >> first, 1U);
    texture.mips -= first;
    texture.pixels.assign(texels.begin(), texels.end());
    return cy::ok();
}

Status uncompress_layers(u32 first_level, LayerSet& layers) {
    for (TextureData& texture : layers.textures) {
        if (Status decoded = uncompress_texture(first_level, texture); !decoded) {
            return decoded;
        }
    }
    return cy::ok();
}

}  // namespace sample::rts::map
