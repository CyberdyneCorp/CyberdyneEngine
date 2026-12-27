// SPDX-License-Identifier: MIT
#pragma once
// A terrain layer's images as the ground's shader samples them: colour, normal, and roughness with
// occlusion and height, each with its mips and in block formats.
//
// WHO MAKES THEM. `load_ground_images` is defined twice, and a program links one of the two:
//
//   ground_images_source.cpp  the editor's viewport and the cook, from the PNGs an artist has. It
//                             is the only one with a decoder of theirs and an encoder of blocks.
//   ground_images_cooked.cpp  a packaged game, from the record the cook wrote beside where the PNG
//                             would be. A game carries no texture encoder.

#include <cy/core/base/expected.h>
#include <cy/core/jobs/job_system.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/servers/render/types.h>

#include <string>
#include <string_view>

namespace cy::sample::editor_window {

/// One image, its mips from the largest down.
struct GroundPlane {
    explicit GroundPlane(Allocator& allocator) noexcept : bytes(allocator) {}
    u32 width = 0;
    u32 height = 0;
    u32 mips = 1;
    render::TextureFormat format = render::TextureFormat::Rgba8Unorm;
    Array<u8> bytes;
};

struct GroundImages {
    explicit GroundImages(Allocator& allocator) noexcept
        : colour(allocator), normal(allocator), data(allocator) {}
    GroundPlane colour;
    GroundPlane normal;
    /// Roughness, occlusion, height.
    GroundPlane data;
    /// The colour image's mean, linear.
    Vec3 mean;
};

struct GroundRequest {
    /// The colour PNG. A `*_albedo.png` brings the `*_normal.png` and `*_data.png` beside it.
    std::string path;
    /// The brightness of `path` about its own mean, for a plain colour to tint, and not its colour.
    bool grain = false;
    /// Whether the device samples BC5 and BC7.
    bool blocks = true;
};

/// The image a plain colour is varied by, below the directory `content/` is in.
inline constexpr const char* kGrainImage = "/content/beauty/textures/gravel_albedo.png";
/// The grain is kept at half brightness, which leaves its highlights room; the tint doubles it.
inline constexpr f32 kGrainScale = 0.5F;
/// What the cook adds to a PNG's name for the record it writes in the PNG's place.
inline constexpr std::string_view kCookedGroundSuffix = ".cylayer";

/// A colour as sRGB keeps it, linear.
[[nodiscard]] Vec3 from_srgb(u8 red, u8 green, u8 blue) noexcept;

/// The images `request` names. See the head of this file for which of two answers.
[[nodiscard]] Status load_ground_images(Allocator& allocator, jobs::JobSystem& workers,
                                        const GroundRequest& request, GroundImages& out) noexcept;

/// One grey, for a colour to be drawn with where the grain's own files are missing.
[[nodiscard]] Status plain_ground_images(GroundImages& out) noexcept;
/// A normal straight up, and a surface rough and unoccluded at a middling height.
[[nodiscard]] Status flat_companions(GroundImages& out) noexcept;

/// RGBA8 at half the size when the image is large: what a device that samples no blocks is sent.
/// `chain` is the whole chain, and `plane` says its size and mips.
[[nodiscard]] Status keep_uncompressed(Span<const u8> chain, GroundPlane& plane) noexcept;

/// The images as a file. Equal images give equal bytes.
[[nodiscard]] Status write_ground_images(const GroundImages& images, Array<u8>& out) noexcept;
/// Read it back. Refused when it is cut short, of another version, or no images of ours.
[[nodiscard]] Status read_ground_images(Span<const u8> bytes, GroundImages& out) noexcept;

}  // namespace cy::sample::editor_window
