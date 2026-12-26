// SPDX-License-Identifier: MIT
// A layer's images from the PNGs an artist has. See ground_images.h for who links this.

#include <cy/core/assets/file.h>
#include <cy/core/jobs/parallel.h>
#include <cy/import/block_encode.h>
#include <cy/import/image_codecs.h>
#include <cy/import/texture.h>

#include <algorithm>
#include <cmath>
#include <iterator>

#include "ground_images.h"

namespace cy::sample::editor_window {
namespace {

constexpr std::string_view kAlbedoSuffix = "_albedo.png";
/// How much of the grain's brightness a plain colour takes. All of it hides the colour.
constexpr f32 kGrainContrast = 0.5F;

[[nodiscard]] u8 to_srgb_byte(f32 linear) noexcept {
    const f32 value = std::clamp(linear, 0.0F, 1.0F);
    const f32 encoded =
        value <= 0.0031308F ? value * 12.92F : (1.055F * std::pow(value, 1.0F / 2.4F)) - 0.055F;
    return static_cast<u8>(std::lround(encoded * 255.0F));
}

[[nodiscard]] Expected<import::ImageData, Error> read_image(Allocator& allocator,
                                                            const std::string& path) noexcept {
    Array<u8> bytes(allocator);
    if (Status read = assets::fs::read_whole(path.c_str(), bytes); !read) {
        return make_unexpected(read.error());
    }
    return import::decode_png(bytes.span());
}

[[nodiscard]] f32 luminance(const u8* rgb) noexcept {
    const Vec3 linear = from_srgb(rgb[0], rgb[1], rgb[2]);
    return (0.2126F * linear.x) + (0.7152F * linear.y) + (0.0722F * linear.z);
}

/// The mean of an RGBA image's colour, linear.
[[nodiscard]] Vec3 mean_colour(Span<const u8> rgba) noexcept {
    f64 totals[3] = {};
    for (usize at = 0; at < rgba.size(); at += 4U) {
        const Vec3 linear = from_srgb(rgba[at], rgba[at + 1U], rgba[at + 2U]);
        totals[0] += static_cast<f64>(linear.x);
        totals[1] += static_cast<f64>(linear.y);
        totals[2] += static_cast<f64>(linear.z);
    }
    const usize count = rgba.size() / 4U;
    const f64 texels = std::max(static_cast<f64>(count), 1.0);
    return Vec3{static_cast<f32>(totals[0] / texels), static_cast<f32>(totals[1] / texels),
                static_cast<f32>(totals[2] / texels)};
}

/// Replace a colour image with its brightness about its own mean, for a tint to colour.
void make_grain(Span<u8> rgba) noexcept {
    const usize texels = rgba.size() / 4U;
    f64 total = 0.0;
    for (usize at = 0; at < rgba.size(); at += 4U) {
        total += static_cast<f64>(luminance(&rgba[at]));
    }
    const auto mean = static_cast<f32>(total / static_cast<f64>(texels));
    for (usize at = 0; at < rgba.size(); at += 4U) {
        const f32 relative = luminance(&rgba[at]) / std::max(mean, 1.0e-4F);
        const u8 grain = to_srgb_byte(kGrainScale * (1.0F + (kGrainContrast * (relative - 1.0F))));
        rgba[at] = grain;
        rgba[at + 1U] = grain;
        rgba[at + 2U] = grain;
    }
}

/// Three of an image's channels, by index, as an opaque plane.
[[nodiscard]] Status take_channels(const import::ImageData& image, const u32 (&from)[3],
                                   GroundPlane& out) noexcept {
    out.width = image.width;
    out.height = image.height;
    const usize texels = static_cast<usize>(image.width) * image.height;
    if (Status sized = out.bytes.resize(texels * 4U); !sized) {
        return sized;
    }
    for (usize texel = 0; texel < texels; ++texel) {
        const u8* source = image.pixels.data() + (texel * image.channels);
        u8* to = out.bytes.data() + (texel * 4U);
        to[0] = source[from[0]];
        to[1] = source[from[1]];
        to[2] = source[from[2]];
        to[3] = 255;
    }
    return ok();
}

/// Read an image set. The colour has to be there; without a companion that part of the layer is
/// flat, or rough and unoccluded. A companion may be any size: it covers the same repeat.
[[nodiscard]] Status read_planes(Allocator& allocator, jobs::JobSystem& workers,
                                 const std::string& path, GroundImages& out) noexcept {
    struct Source {
        std::string path;
        u32 channels;
        u32 from[3];
        GroundPlane* to;
        Status read;
    };
    // A name without the suffix has no companions: an empty path reads nothing.
    const bool in_set = path.ends_with(kAlbedoSuffix);
    const std::string stem = path.substr(0, path.size() - (in_set ? kAlbedoSuffix.size() : 0U));
    // The cavity is the nearest thing to a height these sets record, as the RTS cook has it.
    Source sources[3] = {
        {path, 3, {0, 1, 2}, &out.colour, ok()},
        {in_set ? stem + "_normal.png" : std::string(), 3, {0, 1, 2}, &out.normal, ok()},
        {in_set ? stem + "_data.png" : std::string(), 4, {0, 1, 3}, &out.data, ok()}};
    if (Status flat = flat_companions(out); !flat) {
        return flat;
    }
    auto read = [&](const jobs::TaskContext&, u64 begin, u64 end) noexcept {
        for (u64 index = begin; index < end; ++index) {
            Source& source = sources[index];
            Expected<import::ImageData, Error> image = read_image(allocator, source.path);
            if (!image) {
                source.read = make_unexpected(image.error());
            } else if (image->channels < source.channels) {
                source.read = fail(ErrorCode::Unsupported, "a terrain layer's image has no colour");
            } else {
                source.read = take_channels(*image, source.from, *source.to);
            }
        }
    };
    if (Status ran = jobs::parallel_for(workers, std::size(sources), 1, read, "read layer images");
        !ran) {
        return ran;
    }
    return sources[0].read;
}

/// Give a plane its mips and the format the device keeps it in: blocks where it samples them, and
/// otherwise RGBA8, without the top level where the image is large.
[[nodiscard]] Status finish_plane(Allocator& allocator, jobs::JobSystem& workers, bool blocks,
                                  bool srgb, bool two_channels, GroundPlane& plane) noexcept {
    import::ImageData image;
    image.width = plane.width;
    image.height = plane.height;
    image.channels = 4;
    if (Status copied = image.pixels.append(plane.bytes.span()); !copied) {
        return copied;
    }
    Array<u8> chain(allocator);
    Expected<u32, Error> levels = import::generate_mips(image, srgb, false, chain);
    if (!levels) {
        return make_unexpected(levels.error());
    }
    plane.mips = *levels;
    // The formats are of four-by-four blocks, and an image that is not has no blocks to sample.
    if (blocks && plane.width % 4U == 0U && plane.height % 4U == 0U) {
        plane.bytes.clear();
        const import::TextureFormat format =
            two_channels ? import::TextureFormat::BC5 : import::TextureFormat::BC7;
        plane.format = srgb ? render::TextureFormat::Bc7Srgb : render::TextureFormat::Bc7Unorm;
        if (two_channels) {
            plane.format = render::TextureFormat::Bc5Unorm;
        }
        return import::encode_mip_chain(workers, chain.span(), plane.width, plane.height,
                                        plane.mips, 4, format, plane.bytes);
    }
    plane.format = srgb ? render::TextureFormat::Rgba8Srgb : render::TextureFormat::Rgba8Unorm;
    return keep_uncompressed(chain.span(), plane);
}

[[nodiscard]] Status finish_planes(Allocator& allocator, jobs::JobSystem& workers, bool blocks,
                                   GroundImages& out) noexcept {
    GroundPlane* const planes[3] = {&out.colour, &out.normal, &out.data};
    Status finished[3] = {ok(), ok(), ok()};
    auto finish = [&](const jobs::TaskContext&, u64 begin, u64 end) noexcept {
        for (u64 index = begin; index < end; ++index) {
            finished[index] =
                finish_plane(allocator, workers, blocks, index == 0U, index == 1U, *planes[index]);
        }
    };
    if (Status ran =
            jobs::parallel_for(workers, std::size(planes), 1, finish, "finish layer images");
        !ran) {
        return ran;
    }
    for (const Status& status : finished) {
        if (!status) {
            return status;
        }
    }
    return ok();
}

}  // namespace

Status load_ground_images(Allocator& allocator, jobs::JobSystem& workers,
                          const GroundRequest& request, GroundImages& out) noexcept {
    if (Status read = read_planes(allocator, workers, request.path, out); !read) {
        return read;
    }
    if (request.grain) {
        make_grain(Span<u8>(out.colour.bytes.data(), out.colour.bytes.size()));
    }
    out.mean = mean_colour(out.colour.bytes.span());
    return finish_planes(allocator, workers, request.blocks, out);
}

}  // namespace cy::sample::editor_window
