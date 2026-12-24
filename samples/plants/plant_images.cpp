// SPDX-License-Identifier: MIT
// plant_images.cpp — see plant_images.h.

#include "plant_images.h"

#include <cy/core/memory/system_allocator.h>
#include <cy/import/block_decode.h>
#include <cy/import/block_encode.h>
#include <cy/rendering/foliage_surface/coverage_mips.h>

#include <algorithm>

namespace sample::plants {
namespace {

using cy::Status;
using cy::u32;
using cy::u8;
using cy::usize;
using RenderFormat = cy::render::TextureFormat;

/// A block format, the importer's name for it, and what it is decoded to.
struct BlockFormat {
    ImageFormat format;
    cy::import::TextureFormat importer;
    ImageFormat decoded;
    u32 channels;
};
constexpr BlockFormat kBlockFormats[] = {
    {ImageFormat::Bc7, cy::import::TextureFormat::BC7, ImageFormat::Rgba8, 4},
    {ImageFormat::Bc5, cy::import::TextureFormat::BC5, ImageFormat::Rg8, 2},
    {ImageFormat::Bc4, cy::import::TextureFormat::BC4, ImageFormat::R8, 1},
};

[[nodiscard]] const BlockFormat* block_format(ImageFormat format) noexcept {
    for (const BlockFormat& one : kBlockFormats) {
        if (one.format == format) {
            return &one;
        }
    }
    return nullptr;
}

[[nodiscard]] u32 levels_of(const Image& image) noexcept {
    return cy::rendering::foliage::mip_count(image.width, image.height);
}

[[nodiscard]] Status uncompress_image(Image& image) {
    const BlockFormat* blocks = block_format(image.format);
    if (blocks == nullptr) {
        return cy::ok();
    }
    cy::Array<u8> rgba(cy::system_allocator(cy::MemoryDomain::Assets));
    if (Status decoded = cy::import::decode_mip_chain(
            cy::Span<const u8>(image.mips.data(), image.mips.size()), image.width, image.height,
            levels_of(image), 0, blocks->importer, rgba);
        !decoded) {
        return decoded;
    }
    const usize texels = rgba.size() / 4U;
    image.format = blocks->decoded;
    image.mips.resize(texels * blocks->channels);
    for (usize texel = 0; texel < texels; ++texel) {
        std::copy_n(rgba.data() + (texel * 4U), blocks->channels,
                    image.mips.data() + (texel * blocks->channels));
    }
    return cy::ok();
}

}  // namespace

Status compress_image(ImageFormat format, Image& image) {
    const BlockFormat* blocks = block_format(format);
    if (blocks == nullptr || image.format != ImageFormat::Rgba8) {
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "a plant's image is compressed once, from RGBA8 to a block format");
    }
    cy::Array<u8> encoded(cy::system_allocator(cy::MemoryDomain::Assets));
    if (Status made = cy::import::encode_mip_chain(
            cy::Span<const u8>(image.mips.data(), image.mips.size()), image.width, image.height,
            levels_of(image), 4, blocks->importer, encoded);
        !made) {
        return made;
    }
    image.format = format;
    image.mips.assign(encoded.begin(), encoded.end());
    return cy::ok();
}

Status uncompress_images(PlantSet& set) {
    for (Image& image : set.images) {
        if (Status decoded = uncompress_image(image); !decoded) {
            return decoded;
        }
    }
    return cy::ok();
}

bool samples_plant_blocks(const cy::rhi::DeviceCapabilities& capabilities) noexcept {
    using cy::rhi::Format;
    constexpr Format kFormats[] = {Format::Bc7Srgb, Format::Bc5Unorm, Format::Bc4Unorm};
    return std::ranges::all_of(kFormats, [&capabilities](Format format) {
        return cy::rhi::has_feature(capabilities.format_features(format),
                                    cy::rhi::FormatFeature::SampledImage);
    });
}

RenderFormat texture_format(const Image& image) noexcept {
    switch (image.format) {
        case ImageFormat::Rgba8:
            return image.srgb ? RenderFormat::Rgba8Srgb : RenderFormat::Rgba8Unorm;
        case ImageFormat::Rg8:
            return RenderFormat::Rg8Unorm;
        case ImageFormat::R8:
            return RenderFormat::R8Unorm;
        case ImageFormat::Bc7:
            return image.srgb ? RenderFormat::Bc7Srgb : RenderFormat::Bc7Unorm;
        case ImageFormat::Bc5:
            return RenderFormat::Bc5Unorm;
        case ImageFormat::Bc4:
            return RenderFormat::Bc4Unorm;
    }
    return RenderFormat::Undefined;
}

}  // namespace sample::plants
