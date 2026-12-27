// SPDX-License-Identifier: MIT
#include "ground_cook.h"

#include <cy/core/assets/file.h>
#include <cy/core/assets/hash.h>
#include <cy/core/memory/system_allocator.h>

#include <filesystem>
#include <string_view>
#include <system_error>

namespace sample::authored {
namespace {

namespace assets = cy::assets;
namespace files = std::filesystem;
namespace viewport = cy::sample::editor_window;
using cy::Array;
using cy::Status;
using cy::u64;
using cy::u8;

/// Changed whenever the same images would be made into other bytes: by the encoder, the mips or the
/// record's own layout.
constexpr u8 kRecipe = 1;

[[nodiscard]] cy::Allocator& scratch() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Assets);
}

/// The set `load_ground_images` reads, a file that is not there included: adding one later is
/// another set.
[[nodiscard]] std::string digest_of(const viewport::GroundRequest& request) {
    assets::ContentHasher hasher;
    const u8 options[] = {kRecipe, static_cast<u8>(request.grain), static_cast<u8>(request.blocks)};
    hasher.update(options, sizeof(options));
    constexpr std::string_view kColour = "_albedo.png";
    const bool in_set = request.path.ends_with(kColour);
    const std::string stem =
        request.path.substr(0, request.path.size() - (in_set ? kColour.size() : 0U));
    const std::string set[] = {request.path, in_set ? stem + "_normal.png" : std::string(),
                               in_set ? stem + "_data.png" : std::string()};
    for (const std::string& path : set) {
        Array<u8> bytes(scratch());
        const bool there = !path.empty() && assets::fs::read_whole(path.c_str(), bytes).has_value();
        const u64 size = there ? bytes.size() : ~u64{0};
        hasher.update(&size, sizeof(size));
        hasher.update(bytes.data(), there ? bytes.size() : 0U);
    }
    char text[assets::ContentHash::kTextLength + 1] = {};
    hasher.finish().format(text);
    return text;
}

/// Whether a kept record is one: a file cut short is made again.
[[nodiscard]] bool is_record(const Array<u8>& bytes) noexcept {
    viewport::GroundImages images(scratch());
    return viewport::read_ground_images(bytes.span(), images).has_value();
}

}  // namespace

Status cook_ground(cy::jobs::JobSystem& workers, const viewport::GroundRequest& request,
                   const std::string& kept, Array<u8>& record) noexcept {
    std::string place;
    if (!kept.empty()) {
        place = (files::path(kept) / (digest_of(request) + ".cylayer")).string();
        if (assets::fs::read_whole(place.c_str(), record) && is_record(record)) {
            return cy::ok();
        }
        record.clear();
    }
    viewport::GroundImages images(scratch());
    if (Status made = viewport::load_ground_images(scratch(), workers, request, images); !made) {
        return made;
    }
    if (Status written = viewport::write_ground_images(images, record); !written) {
        return written;
    }
    if (!place.empty()) {
        // A record that could not be kept is made again the next time, and is whole now.
        std::error_code ignored;
        files::create_directories(kept, ignored);
        (void)assets::fs::write_atomic(place.c_str(), record.data(), record.size(),
                                       assets::fs::Durability::Unflushed);
    }
    return cy::ok();
}

}  // namespace sample::authored
