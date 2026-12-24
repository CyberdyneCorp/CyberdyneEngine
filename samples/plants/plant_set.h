// SPDX-License-Identifier: MIT
// Trees, bushes and ferns as a renderer loads them: content/vegetation cooked into one
// file, with every texture's mips built.
//
// COOKED, IN ORDER: the magic, the image count and the species count; each image as its width,
// height, colour space and `ImageFormat`, then its mip chain; each species as its name, its
// materials' images and the bytes of its `.plant` file, which tools/content/make_plants.py
// describes.

#pragma once

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/rendering/foliage_surface/foliage_surface.h>

#include <string>
#include <vector>

namespace sample::plants {

inline constexpr cy::u32 kNoImage = 0xFFFFFFFFU;
/// The alpha below which a leaf is cut away: what the mips keep their coverage at, and what the
/// material is drawn with.
inline constexpr cy::f32 kLeafCutoff = 0.5F;

/// How an image's texels are stored. Persistent: the numbers are in the cooked file.
enum class ImageFormat : cy::u32 {
    Rgba8 = 0,
    Rg8 = 1,
    R8 = 2,
    Bc7 = 3,
    Bc5 = 4,
    Bc4 = 5,
};

/// Bytes of one level.
[[nodiscard]] cy::usize level_bytes(ImageFormat format, cy::u32 width, cy::u32 height) noexcept;

struct Image {
    cy::u32 width = 0;
    cy::u32 height = 0;
    bool srgb = false;
    ImageFormat format = ImageFormat::Rgba8;
    /// Level 0 first, each level tightly packed.
    std::vector<cy::u8> mips;
};

struct Material {
    std::string name;
    /// Cut out and seen from both sides; wood is neither.
    bool leaf = false;
    cy::u32 colour = kNoImage;
    /// The normal over the card: its slope, in two channels.
    cy::u32 normal = kNoImage;
    /// How open the texel is to the sky, in one.
    cy::u32 openness = kNoImage;
};

struct Part {
    cy::u32 material = 0;
    cy::u32 first_index = 0;
    cy::u32 index_count = 0;
};

struct Level {
    std::vector<Part> parts;
    [[nodiscard]] cy::u32 triangles() const noexcept;
};

/// One plant of a species: its height as modelled and its levels, finest first.
struct Shape {
    cy::f32 height = 0.0F;
    std::vector<Level> levels;
};

struct Vertex {
    cy::Vec3 position{0.0F, 0.0F, 0.0F};
    cy::Vec2 uv{0.0F, 0.0F};
    cy::Vec3 normal{0.0F, 1.0F, 0.0F};
    cy::rendering::foliage::VertexPlace place;
};

struct Species {
    std::string name;
    std::vector<Material> materials;
    std::vector<Shape> shapes;
    std::vector<Vertex> vertices;
    /// Into `vertices`.
    std::vector<cy::u32> indices;
};

struct PlantSet {
    std::vector<Image> images;
    std::vector<Species> species;

    [[nodiscard]] const Species* find(const char* name) const noexcept;
};

/// Reads a `.plant` file. Its materials' images are left unset.
[[nodiscard]] cy::Status read_plant(cy::Span<const cy::u8> bytes, Species& out);

[[nodiscard]] cy::Status read_plant_set(cy::Span<const cy::u8> bytes, PlantSet& out);

[[nodiscard]] cy::Status read_file(const std::string& path, std::vector<cy::u8>& out);

[[nodiscard]] cy::Status load_plant_set(const std::string& path, PlantSet& out);

}  // namespace sample::plants
