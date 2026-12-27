// SPDX-License-Identifier: MIT
#include "ground_images.h"

#include <cy/core/serialize/record.h>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace cy::sample::editor_window {
namespace {

/// "CYGL".
constexpr u32 kMagic = 0x4C47'5943;
constexpr u32 kVersion = 1;
/// The largest edge an image is sent at without block compression.
constexpr u32 kLargestUncompressed = 512;
/// The largest a layer's image is taken at from a file, and its mips.
constexpr u32 kLargestEdge = 16384;
constexpr u32 kMostMips = 15;

[[nodiscard]] Status flat_plane(u8 red, u8 green, u8 blue, GroundPlane& out) noexcept {
    out.width = 1;
    out.height = 1;
    out.bytes.clear();
    const u8 texel[4] = {red, green, blue, 255};
    return out.bytes.append(Span<const u8>(texel));
}

[[nodiscard]] f32 to_linear(f32 encoded) noexcept {
    return encoded <= 0.04045F ? encoded / 12.92F : std::pow((encoded + 0.055F) / 1.055F, 2.4F);
}

/// The kinds of plane a file holds, by the number it holds them under.
constexpr render::TextureFormat kFormats[] = {
    render::TextureFormat::Rgba8Unorm, render::TextureFormat::Rgba8Srgb,
    render::TextureFormat::Bc5Unorm, render::TextureFormat::Bc7Unorm,
    render::TextureFormat::Bc7Srgb};

[[nodiscard]] bool holds_blocks(render::TextureFormat format) noexcept {
    return format != render::TextureFormat::Rgba8Unorm &&
           format != render::TextureFormat::Rgba8Srgb;
}

/// What a plane of this size and format takes with its mips.
[[nodiscard]] u64 size_of(const GroundPlane& plane) noexcept {
    u64 total = 0;
    for (u32 mip = 0; mip < plane.mips; ++mip) {
        const u64 width = std::max(plane.width >> mip, 1U);
        const u64 height = std::max(plane.height >> mip, 1U);
        total += holds_blocks(plane.format) ? ((width + 3U) / 4U) * ((height + 3U) / 4U) * 16U
                                            : width * height * 4U;
    }
    return total;
}

void put_plane(serialize::RecordWriter& writer, const GroundPlane& plane) noexcept {
    const auto* const format = std::ranges::find(kFormats, plane.format);
    writer.put_u32(static_cast<u32>(format - std::begin(kFormats)))
        .put_u32(plane.width)
        .put_u32(plane.height)
        .put_u32(plane.mips)
        .put_text({reinterpret_cast<const char*>(plane.bytes.data()), plane.bytes.size()});
}

[[nodiscard]] Status take_plane(serialize::RecordReader& reader, GroundPlane& plane) noexcept {
    const u32 format = reader.take_u32();
    plane.width = reader.take_u32();
    plane.height = reader.take_u32();
    plane.mips = reader.take_u32();
    const std::string_view bytes = reader.take_text();
    if (reader.failed() || format >= std::size(kFormats) || plane.width == 0 || plane.height == 0 ||
        plane.width > kLargestEdge || plane.height > kLargestEdge || plane.mips == 0 ||
        plane.mips > kMostMips) {
        return fail(ErrorCode::InvalidArgument, "not a cooked ground layer");
    }
    plane.format = kFormats[format];
    if (bytes.size() != size_of(plane)) {
        return fail(ErrorCode::InvalidArgument, "a cooked ground layer's image is not its size");
    }
    plane.bytes.clear();
    return plane.bytes.append(
        Span<const u8>(reinterpret_cast<const u8*>(bytes.data()), bytes.size()));
}

}  // namespace

Vec3 from_srgb(u8 red, u8 green, u8 blue) noexcept {
    return Vec3{to_linear(static_cast<f32>(red) / 255.0F),
                to_linear(static_cast<f32>(green) / 255.0F),
                to_linear(static_cast<f32>(blue) / 255.0F)};
}

Status flat_companions(GroundImages& out) noexcept {
    const Status made = flat_plane(128, 128, 0, out.normal);
    return made ? flat_plane(230, 255, 128, out.data) : made;
}

Status plain_ground_images(GroundImages& out) noexcept {
    // `kGrainScale` as sRGB keeps it.
    constexpr u8 kHalf = 188;
    const Status made = flat_plane(kHalf, kHalf, kHalf, out.colour);
    out.colour.format = render::TextureFormat::Rgba8Srgb;
    out.mean = Vec3{kGrainScale, kGrainScale, kGrainScale};
    return made ? flat_companions(out) : made;
}

Status keep_uncompressed(Span<const u8> chain, GroundPlane& plane) noexcept {
    usize skipped = 0;
    if (std::max(plane.width, plane.height) > kLargestUncompressed) {
        skipped = static_cast<usize>(plane.width) * plane.height * 4U;
        plane.width = std::max(plane.width / 2U, 1U);
        plane.height = std::max(plane.height / 2U, 1U);
        --plane.mips;
    }
    plane.bytes.clear();
    return plane.bytes.append(chain.subspan(skipped, chain.size() - skipped));
}

Status write_ground_images(const GroundImages& images, Array<u8>& out) noexcept {
    serialize::RecordWriter writer(out);
    writer.put_u32(kMagic).put_u32(kVersion);
    writer.put_f32(images.mean.x).put_f32(images.mean.y).put_f32(images.mean.z);
    for (const GroundPlane* plane : {&images.colour, &images.normal, &images.data}) {
        put_plane(writer, *plane);
    }
    return writer.status();
}

Status read_ground_images(Span<const u8> bytes, GroundImages& out) noexcept {
    serialize::RecordReader reader(bytes);
    if (reader.take_u32() != kMagic || reader.take_u32() != kVersion) {
        return fail(ErrorCode::InvalidArgument,
                    "not a cooked ground layer of this version; cook the world again");
    }
    out.mean.x = reader.take_f32();
    out.mean.y = reader.take_f32();
    out.mean.z = reader.take_f32();
    for (GroundPlane* plane : {&out.colour, &out.normal, &out.data}) {
        if (Status taken = take_plane(reader, *plane); !taken) {
            return taken;
        }
    }
    return reader.complete()
               ? ok()
               : fail(ErrorCode::InvalidArgument, "bytes follow a cooked ground layer");
}

}  // namespace cy::sample::editor_window
