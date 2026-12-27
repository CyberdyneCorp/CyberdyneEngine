// SPDX-License-Identifier: MIT
// A layer's images as the cook left them. See ground_images.h for who links this.

#include <cy/core/assets/file.h>
#include <cy/import/block_decode.h>

#include "ground_images.h"

namespace cy::sample::editor_window {
namespace {

/// A plane of blocks as a device that samples none takes it.
[[nodiscard]] Status decode_blocks(Allocator& allocator, GroundPlane& plane) noexcept {
    using render::TextureFormat;
    if (plane.format == TextureFormat::Rgba8Unorm || plane.format == TextureFormat::Rgba8Srgb) {
        return ok();
    }
    const import::TextureFormat blocks = plane.format == TextureFormat::Bc5Unorm
                                             ? import::TextureFormat::BC5
                                             : import::TextureFormat::BC7;
    Array<u8> chain(allocator);
    if (Status decoded = import::decode_mip_chain(plane.bytes.span(), plane.width, plane.height,
                                                  plane.mips, 0, blocks, chain);
        !decoded) {
        return decoded;
    }
    plane.format = plane.format == TextureFormat::Bc7Srgb ? TextureFormat::Rgba8Srgb
                                                          : TextureFormat::Rgba8Unorm;
    return keep_uncompressed(chain.span(), plane);
}

}  // namespace

Status load_ground_images(Allocator& allocator, jobs::JobSystem& /*workers*/,
                          const GroundRequest& request, GroundImages& out) noexcept {
    Array<u8> bytes(allocator);
    const std::string cooked = request.path + std::string(kCookedGroundSuffix);
    if (Status read = assets::fs::read_whole(cooked.c_str(), bytes); !read) {
        return read;
    }
    if (Status read = read_ground_images(bytes.span(), out); !read) {
        return read;
    }
    for (GroundPlane* plane : {&out.colour, &out.normal, &out.data}) {
        if (Status decoded = request.blocks ? ok() : decode_blocks(allocator, *plane); !decoded) {
            return decoded;
        }
    }
    return ok();
}

}  // namespace cy::sample::editor_window
