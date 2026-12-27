// SPDX-License-Identifier: MIT
// plant_compress.cpp — see plant_compress.h.

#include "plant_compress.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/import/block_encode.h>
#include <cy/rendering/foliage_surface/coverage_mips.h>

namespace sample::plants {
namespace {

/// The importer's name for a block format, or `Unknown` for one that is not of blocks.
[[nodiscard]] cy::import::TextureFormat block_format(ImageFormat format) noexcept {
    switch (format) {
        case ImageFormat::Bc7:
            return cy::import::TextureFormat::BC7;
        case ImageFormat::Bc5:
            return cy::import::TextureFormat::BC5;
        case ImageFormat::Bc4:
            return cy::import::TextureFormat::BC4;
        default:
            return cy::import::TextureFormat::Unknown;
    }
}

}  // namespace

cy::Status compress_image(ImageFormat format, Image& image) {
    const cy::import::TextureFormat blocks = block_format(format);
    if (blocks == cy::import::TextureFormat::Unknown || image.format != ImageFormat::Rgba8) {
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "a plant's image is compressed once, from RGBA8 to a block format");
    }
    cy::Array<cy::u8> encoded(cy::system_allocator(cy::MemoryDomain::Assets));
    if (cy::Status made = cy::import::encode_mip_chain(
            cy::Span<const cy::u8>(image.mips.data(), image.mips.size()), image.width, image.height,
            cy::rendering::foliage::mip_count(image.width, image.height), 4, blocks, encoded);
        !made) {
        return made;
    }
    image.format = format;
    image.mips.assign(encoded.begin(), encoded.end());
    return cy::ok();
}

}  // namespace sample::plants
