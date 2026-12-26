// SPDX-License-Identifier: MIT
// cy_plant_cook — content/vegetation into the file the third-person sample and the editor load. See
// plant_set.h.
//
//     cy_plant_cook --source content/vegetation --out plants.cyplants fir broadleaf shrub fern
//
// A species is `<name>.plant`, and its images are found by name: `<name>_<material>.png` for each
// of its materials, and `<name>_detail.png` for its leaf: the normal over the card in red and
// green, and how open the texel is to the sky in blue.
//
// COLOUR IS BC7, THE NORMAL BC5 AND OPENNESS BC4. One BC7 image of the detail would be no larger
// than the normal's own, and its one line through the three channels bends the normals.

#include <cy/import/image_codecs.h>
#include <cy/rendering/foliage_surface/coverage_mips.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "plant_compress.h"
#include "plant_set.h"

namespace {

namespace plants = sample::plants;
namespace foliage = cy::rendering::foliage;
using cy::Span;
using cy::Status;
using cy::u32;
using cy::u8;
using cy::usize;

[[nodiscard]] Status read_file(const std::filesystem::path& path, std::vector<u8>& out) {
    Status read = plants::read_file(path.string(), out);
    if (!read) {
        std::fprintf(stderr, "cy_plant_cook: cannot read %s\n", path.string().c_str());
    }
    return read;
}

class Writer {
public:
    void bytes(const void* data, usize count) {
        const auto* from = static_cast<const u8*>(data);
        out_.insert(out_.end(), from, from + count);
    }
    void word(u32 value) { bytes(&value, sizeof(value)); }
    void name(const std::string& text) {
        char padded[16] = {};
        text.copy(padded, sizeof(padded) - 1U);
        bytes(padded, sizeof(padded));
    }
    [[nodiscard]] const std::vector<u8>& data() const noexcept { return out_; }

private:
    std::vector<u8> out_;
};

/// The image at `path` with its mips, in RGBA8.
[[nodiscard]] Status build_image(const std::filesystem::path& path, bool srgb, bool cut_out,
                                 plants::Image& out) {
    std::vector<u8> bytes;
    if (Status read = read_file(path, bytes); !read) {
        return read;
    }
    const cy::Expected<cy::import::ImageData, cy::Error> image =
        cy::import::decode_png(Span<const u8>(bytes.data(), bytes.size()));
    if (!image) {
        return cy::make_unexpected(image.error());
    }
    const usize texels = usize{image->width} * image->height;
    std::vector<u8> rgba(texels * 4U, 255U);
    for (usize texel = 0; texel < texels; ++texel) {
        for (u32 channel = 0; channel < image->channels; ++channel) {
            rgba[(texel * 4U) + channel] = image->pixels[(texel * image->channels) + channel];
        }
    }
    out.mips =
        foliage::build_coverage_mips(Span<const u8>(rgba.data(), rgba.size()), image->width,
                                     image->height, cut_out ? plants::kLeafCutoff : 0.0F, srgb);
    if (out.mips.empty()) {
        return cy::fail(cy::ErrorCode::InvalidArgument,
                        "a plant's image is not a power of two on each side");
    }
    out.width = image->width;
    out.height = image->height;
    out.srgb = srgb;
    return cy::ok();
}

struct Cooked {
    Writer images;
    Writer species;
    u32 image_count = 0;

    /// `image` as `format`, and its number in the species that shows it.
    [[nodiscard]] Status add(plants::ImageFormat format, plants::Image image) {
        if (Status made = plants::compress_image(format, image); !made) {
            return made;
        }
        for (const u32 value :
             {image.width, image.height, image.srgb ? 1U : 0U, static_cast<u32>(image.format)}) {
            images.word(value);
        }
        images.bytes(image.mips.data(), image.mips.size());
        species.word(image_count++);
        return cy::ok();
    }
};

/// The normal and the openness that share a leaf's detail image.
[[nodiscard]] Status cook_detail(const std::filesystem::path& path, Cooked& out) {
    plants::Image normal;
    if (Status built = build_image(path, false, false, normal); !built) {
        return built;
    }
    plants::Image openness = normal;
    for (usize texel = 0; texel < openness.mips.size(); texel += 4U) {
        openness.mips[texel] = openness.mips[texel + 2U];
    }
    if (Status added = out.add(plants::ImageFormat::Bc5, std::move(normal)); !added) {
        return added;
    }
    return out.add(plants::ImageFormat::Bc4, std::move(openness));
}

[[nodiscard]] Status cook_species(const std::filesystem::path& source, const std::string& name,
                                  Cooked& out) {
    std::vector<u8> bytes;
    if (Status read = read_file(source / (name + ".plant"), bytes); !read) {
        return read;
    }
    plants::Species plant;
    if (Status read = plants::read_plant(Span<const u8>(bytes.data(), bytes.size()), plant);
        !read) {
        return read;
    }
    out.species.name(name);
    out.species.word(static_cast<u32>(plant.materials.size()));
    for (const plants::Material& material : plant.materials) {
        const std::filesystem::path colour = source / (name + "_" + material.name + ".png");
        plants::Image image;
        if (Status built = build_image(colour, true, material.leaf, image); !built) {
            return built;
        }
        if (Status added = out.add(plants::ImageFormat::Bc7, std::move(image)); !added) {
            return added;
        }
        if (!material.leaf) {
            out.species.word(plants::kNoImage);
            out.species.word(plants::kNoImage);
            continue;
        }
        if (Status cooked = cook_detail(source / (name + "_detail.png"), out); !cooked) {
            return cooked;
        }
    }
    out.species.word(static_cast<u32>(bytes.size()));
    out.species.bytes(bytes.data(), bytes.size());
    return cy::ok();
}

[[nodiscard]] int cook(const std::string& source, const std::string& path,
                       const std::vector<std::string>& names) {
    Cooked cooked;
    for (const std::string& name : names) {
        if (Status done = cook_species(source, name, cooked); !done) {
            std::fprintf(stderr, "cy_plant_cook: %s: %s\n", name.c_str(), done.error().message);
            return 1;
        }
    }
    Writer head;
    head.bytes("CYPLSET2", 8);
    head.word(cooked.image_count);
    head.word(static_cast<u32>(names.size()));
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    for (const Writer* part : {&head, &cooked.images, &cooked.species}) {
        file.write(reinterpret_cast<const char*>(part->data().data()),
                   static_cast<std::streamsize>(part->data().size()));
    }
    file.close();
    if (!file) {
        std::fprintf(stderr, "cy_plant_cook: cannot write %s\n", path.c_str());
        return 1;
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::string source;
    std::string out;
    std::vector<std::string> names;
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--source" && index + 1 < argc) {
            source = argv[++index];
        } else if (argument == "--out" && index + 1 < argc) {
            out = argv[++index];
        } else {
            names.push_back(argument);
        }
    }
    if (source.empty() || out.empty() || names.empty()) {
        std::fprintf(stderr, "usage: cy_plant_cook --source DIR --out FILE SPECIES...\n");
        return 2;
    }
    return cook(source, out, names);
}
