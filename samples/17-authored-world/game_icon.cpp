// SPDX-License-Identifier: MIT
// game_icon.cpp — see game_icon.h.

#include "game_icon.h"

#include <cy/core/assets/file.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/import/texture.h>

namespace sample::authored {
namespace {

using cy::u32;
using cy::u8;
using cy::usize;

/// One pixel of one to four channels: grey, grey and alpha, RGB or RGBA.
void append_rgba(const u8* pixel, u32 channels, std::vector<u8>& out) {
    const bool grey = channels < 3;
    out.push_back(pixel[0]);
    out.push_back(grey ? pixel[0] : pixel[1]);
    out.push_back(grey ? pixel[0] : pixel[2]);
    out.push_back(channels % 2 == 0 ? pixel[channels - 1] : u8{255});
}

}  // namespace

cy::Status load_game_icon(const std::string& path, GameIcon& out) {
    cy::Array<u8> bytes(cy::system_allocator(cy::MemoryDomain::Engine));
    if (cy::Status read = cy::assets::fs::read_whole(path.c_str(), bytes); !read) {
        return read;
    }
    auto decoded = cy::import::decode_image(bytes.span(), ".png");
    if (!decoded) {
        return cy::make_unexpected(decoded.error());
    }
    const cy::import::ImageData& image = *decoded;
    if (cy::Status whole = image.validate(); !whole) {
        return whole;
    }
    if (image.is_empty() || image.width != image.height) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "an icon is square");
    }
    out.size = static_cast<cy::i32>(image.width);
    out.pixels.clear();
    out.pixels.reserve(usize{image.width} * image.height * 4U);
    for (usize at = 0; at < image.pixels.size(); at += image.channels) {
        append_rgba(image.pixels.data() + at, image.channels, out.pixels);
    }
    return cy::ok();
}

}  // namespace sample::authored
