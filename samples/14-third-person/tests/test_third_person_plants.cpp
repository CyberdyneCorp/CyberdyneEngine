// SPDX-License-Identifier: MIT
// integration.third_person_plants — the cooked trees and bushes the hillside is drawn with.
//
// What it asserts: every species of content/vegetation reads back; each level is cheaper than the
// one before it and the last is a card or two; every index and texture coordinate is inside what it
// indexes; a leaf's mips keep the share of it that its own first level has; and a file cut short or
// altered is refused. That the images are held as blocks, that the texels a device without them is
// given are the pictures they were cooked from, and which device that is. And that the breeze the
// trees and the grass share moves a leaf no faster after an hour than at the start.

#include <cy/foliage/wind.h>
#include <cy/import/image_codecs.h>
#include <cy/rendering/foliage_surface/coverage_mips.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <string_view>
#include <vector>

#include "breeze.h"
#include "plant_images.h"
#include "plant_set.h"

namespace {

namespace plants = sample::plants;
namespace foliage = cy::rendering::foliage;
using cy::f32;
using cy::Span;
using cy::u32;
using cy::u8;
using cy::usize;

/// The coverage each mip of an RGBA8 `image` has at the leaf's cutoff, down to `smallest` texels a
/// side.
[[nodiscard]] std::vector<f32> coverages(const plants::Image& image, u32 smallest) {
    std::vector<f32> out;
    usize at = 0;
    for (u32 level = 0; std::min(image.width, image.height) >> level >= smallest; ++level) {
        const usize bytes = usize{image.width >> level} * (image.height >> level) * 4U;
        out.push_back(foliage::alpha_coverage(Span<const u8>(image.mips.data() + at, bytes),
                                              plants::kLeafCutoff));
        at += bytes;
    }
    return out;
}

[[nodiscard]] bool cheaper_each_level(const plants::Shape& shape) {
    for (usize level = 1; level < shape.levels.size(); ++level) {
        if (shape.levels[level].triangles() * 2U > shape.levels[level - 1U].triangles()) {
            return false;
        }
    }
    return shape.levels.size() >= 2U && shape.levels.back().triangles() <= 12U;
}

[[nodiscard]] bool inside(const plants::Species& species) {
    const bool indexed = std::ranges::all_of(
        species.indices, [&](u32 index) { return index < species.vertices.size(); });
    const bool placed = std::ranges::all_of(species.vertices, [](const plants::Vertex& vertex) {
        return std::fabs(cy::length(vertex.normal) - 1.0F) < 0.01F && vertex.place.height >= 0.0F &&
               vertex.place.height <= 1.0F && vertex.place.radial <= 1.0F;
    });
    return indexed && placed;
}

}  // namespace

CY_TEST_CASE("the cooked plants: levels, indices, and leaves that keep their cover far away") {
    plants::PlantSet set;
    CY_REQUIRE(plants::load_plant_set(CY_THIRD_PERSON_PLANTS, set).has_value());
    // What the blocks show, and not what they were encoded from.
    CY_REQUIRE(plants::uncompress_images(set).has_value());
    for (const char* name : {"fir", "broadleaf", "shrub", "fern"}) {
        const plants::Species* species = set.find(name);
        CY_REQUIRE(species != nullptr);
        CY_REQUIRE(!species->shapes.empty());
        CY_CHECK(inside(*species));
        CY_CHECK(std::ranges::all_of(species->shapes, &cheaper_each_level));
        CY_REQUIRE(species->materials[0].leaf);
        CY_REQUIRE_NE(species->materials[0].normal, plants::kNoImage);
        CY_REQUIRE_NE(species->materials[0].openness, plants::kNoImage);
        const std::vector<f32> cover = coverages(set.images[species->materials[0].colour], 16);
        CY_REQUIRE(cover.size() > usize{4});
        const auto [low, high] = std::ranges::minmax(cover);
        CY_TEST_MESSAGE(name, ": the leaf covers ", cover[0], ", its mips ", low, " to ", high);
        CY_CHECK_LE(high - cover[0], 0.03F);
        CY_CHECK_LE(cover[0] - low, 0.03F);
    }
}

/// The root mean square difference between channel `from` of a source picture and channel `to` of a
/// decoded image's first level, over the texels a leaf's cut-out keeps.
[[nodiscard]] f32 difference(const cy::import::ImageData& source, u32 from,
                             const plants::Image& image, u32 channels, u32 to) {
    const usize texels = usize{image.width} * image.height;
    f32 sum = 0.0F;
    usize kept = 0;
    for (usize texel = 0; texel < texels; ++texel) {
        const u8* picture = source.pixels.data() + (texel * source.channels);
        if (source.channels == 4U && picture[3] < 128U) {
            continue;
        }
        const f32 apart =
            static_cast<f32>(picture[from]) - static_cast<f32>(image.mips[(texel * channels) + to]);
        sum += apart * apart;
        ++kept;
    }
    return std::sqrt(sum / static_cast<f32>(std::max<usize>(kept, 1U)));
}

[[nodiscard]] cy::Expected<cy::import::ImageData, cy::Error> picture(const std::string& name) {
    std::vector<u8> bytes;
    if (cy::Status read = plants::read_file(CY_PLANT_PICTURES "/" + name, bytes); !read) {
        return cy::make_unexpected(read.error());
    }
    return cy::import::decode_png(Span<const u8>(bytes.data(), bytes.size()));
}

CY_TEST_CASE("a plant's images are blocks, and decode to the pictures they were cooked from") {
    plants::PlantSet set;
    CY_REQUIRE(plants::load_plant_set(CY_THIRD_PERSON_PLANTS, set).has_value());
    usize blocks = 0;
    for (const plants::Image& image : set.images) {
        blocks += image.mips.size();
    }
    std::vector<plants::ImageFormat> cooked;
    for (const plants::Species& species : set.species) {
        const plants::Material& leaf = species.materials[0];
        cooked.push_back(set.images[leaf.colour].format);
        CY_CHECK(set.images[leaf.normal].format == plants::ImageFormat::Bc5);
        CY_CHECK(set.images[leaf.openness].format == plants::ImageFormat::Bc4);
    }
    CY_CHECK(std::ranges::all_of(
        cooked, [](plants::ImageFormat format) { return format == plants::ImageFormat::Bc7; }));

    CY_REQUIRE(plants::uncompress_images(set).has_value());
    usize texels = 0;
    for (const plants::Image& image : set.images) {
        texels += image.mips.size();
    }
    CY_TEST_MESSAGE("images: ", blocks, " bytes as blocks, ", texels, " decoded");
    CY_CHECK_LT(blocks * 2U, texels);
    for (const plants::Species& species : set.species) {
        const plants::Material& leaf = species.materials[0];
        const auto colour = picture(species.name + "_leaf.png");
        const auto detail = picture(species.name + "_detail.png");
        CY_REQUIRE(colour.has_value());
        CY_REQUIRE(detail.has_value());
        f32 worst_colour = 0.0F;
        for (u32 channel = 0; channel < 3U; ++channel) {
            worst_colour = std::max(
                worst_colour, difference(*colour, channel, set.images[leaf.colour], 4, channel));
        }
        const f32 slope = std::max(difference(*detail, 0, set.images[leaf.normal], 2, 0),
                                   difference(*detail, 1, set.images[leaf.normal], 2, 1));
        const f32 openness = difference(*detail, 2, set.images[leaf.openness], 1, 0);
        CY_TEST_MESSAGE(species.name, ": colour ", worst_colour, ", slope ", slope, ", openness ",
                        openness, " of 255");
        CY_CHECK_LE(worst_colour, 10.0F);
        // One BC7 image of the three channels is up to twelve away.
        CY_CHECK_LE(slope, 4.0F);
        CY_CHECK_LE(openness, 4.0F);
    }
}

CY_TEST_CASE("plants are drawn from blocks only by a device that samples all three formats") {
    cy::rhi::DeviceCapabilities all;
    CY_CHECK(!plants::samples_plant_blocks(all));
    const cy::rhi::Format formats[] = {cy::rhi::Format::Bc7Srgb, cy::rhi::Format::Bc5Unorm,
                                       cy::rhi::Format::Bc4Unorm};
    for (const cy::rhi::Format format : formats) {
        all.set_format_features(format, cy::rhi::FormatFeature::SampledImage);
    }
    CY_CHECK(plants::samples_plant_blocks(all));
    for (const cy::rhi::Format format : formats) {
        cy::rhi::DeviceCapabilities without = all;
        without.set_format_features(format, cy::rhi::FormatFeature::None);
        CY_CHECK(!plants::samples_plant_blocks(without));
    }
}

/// The furthest the tip of a leaf moves in one frame, over two gusts from `first`.
[[nodiscard]] f32 fastest_move(cy::u64 first) {
    cy::foliage::SpeciesDeclaration species;
    species.wind_amplitude = 0.035F;
    species.stiffness = 0.35F;
    const cy::foliage::FoliageInstance instance;
    const cy::foliage::VertexParameters tip{1.0F, 1.0F, 0.25F};
    const auto offset = [&](cy::u64 frame) {
        const sample::plants::Breeze breeze = sample::plants::breeze_at(frame);
        cy::foliage::ClusterWind wind;
        wind.wind = breeze.wind;
        wind.detail = cy::foliage::WindDetail::Leaf;
        return cy::foliage::evaluate_response(species, wind, instance, tip, breeze.seconds).offset;
    };
    f32 fastest = 0.0F;
    for (cy::u64 frame = first; frame < first + 1200U; ++frame) {
        fastest = std::max(fastest, cy::length(offset(frame + 1U) - offset(frame)));
    }
    return fastest;
}

CY_TEST_CASE("the breeze shakes a leaf no harder after an hour than at the start") {
    const f32 at_first = fastest_move(0);
    CY_REQUIRE(at_first > 0.0F);
    // The last twenty seconds before the clock wraps, the wrap among them.
    constexpr cy::u64 kBeforeWrap = cy::u64{80} * 60U;
    const f32 later = fastest_move((cy::u64{10} * 60U * 60U) + kBeforeWrap);
    const f32 last = fastest_move((cy::u64{60} * 60U * 60U) + kBeforeWrap);
    CY_TEST_MESSAGE("a leaf's furthest move in a frame: ", at_first, ", ", later, ", ", last);
    CY_CHECK_LE(later, at_first * 1.25F);
    CY_CHECK_LE(last, at_first * 1.25F);
}

CY_TEST_CASE("a plant set cut short or altered is refused") {
    std::vector<u8> bytes;
    CY_REQUIRE(plants::read_file(CY_THIRD_PERSON_PLANTS, bytes).has_value());
    plants::PlantSet set;
    const auto accepts = [&set](const std::vector<u8>& from) {
        return plants::read_plant_set(Span<const u8>(from.data(), from.size()), set).has_value();
    };
    CY_CHECK(accepts(bytes));
    std::vector<u8> altered = bytes;
    altered.pop_back();
    CY_CHECK(!accepts(altered));
    altered = bytes;
    altered.push_back(0U);
    CY_CHECK(!accepts(altered));
    // The last index of the last plant, sent far outside its part.
    altered = bytes;
    altered[altered.size() - 2U] = 0xFFU;
    CY_CHECK(!accepts(altered));
    altered = bytes;
    altered[0] = 'X';
    CY_CHECK(!accepts(altered));
    // The first image's format, one past the last there is: after the magic, two counts and the
    // image's width, height and colour space.
    altered = bytes;
    altered[28] = 6U;
    const cy::Status unknown =
        plants::read_plant_set(Span<const u8>(altered.data(), altered.size()), set);
    CY_REQUIRE(!unknown.has_value());
    CY_CHECK(std::string_view(unknown.error().message).find("unknown format") !=
             std::string_view::npos);
}
