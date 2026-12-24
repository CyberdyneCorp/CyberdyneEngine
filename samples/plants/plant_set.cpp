// SPDX-License-Identifier: MIT
// plant_set.cpp — the cooked plants, read back. See plant_set.h.

#include "plant_set.h"

#include <cy/rendering/foliage_surface/coverage_mips.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <utility>

namespace sample::plants {
namespace {

using cy::f32;
using cy::fail;
using cy::Span;
using cy::Status;
using cy::u16;
using cy::u32;
using cy::u8;
using cy::usize;

constexpr char kPlantMagic[8] = {'C', 'Y', 'P', 'L', 'A', 'N', 'T', '1'};
constexpr char kSetMagic[8] = {'C', 'Y', 'P', 'L', 'S', 'E', 'T', '2'};
constexpr u32 kNameBytes = 16;
constexpr u32 kVertexBytes = 36;
constexpr u32 kMaxImageEdge = 4096;

/// Little-endian fields in order; `ok` goes false at the first read past the end and stays so.
class Reader {
public:
    explicit Reader(Span<const u8> bytes) noexcept : bytes_(bytes) {}

    [[nodiscard]] bool ok() const noexcept { return ok_; }
    [[nodiscard]] usize left() const noexcept { return bytes_.size() - at_; }

    [[nodiscard]] Span<const u8> take(usize count) noexcept {
        if (!ok_ || count > left()) {
            ok_ = false;
            return {};
        }
        const Span<const u8> out(bytes_.data() + at_, count);
        at_ += count;
        return out;
    }

    template <typename T>
    [[nodiscard]] T value() noexcept {
        T out{};
        const Span<const u8> from = take(sizeof(T));
        if (ok_) {
            std::memcpy(&out, from.data(), sizeof(T));
        }
        return out;
    }

    [[nodiscard]] std::string name() {
        const Span<const u8> from = take(kNameBytes);
        const auto* text = reinterpret_cast<const char*>(from.data());
        return ok_ ? std::string(text, std::find(text, text + kNameBytes, '\0')) : std::string();
    }

    [[nodiscard]] bool magic(const char (&expected)[8]) noexcept {
        const Span<const u8> from = take(sizeof(expected));
        return ok_ && std::memcmp(from.data(), expected, sizeof(expected)) == 0;
    }

private:
    Span<const u8> bytes_;
    usize at_ = 0;
    bool ok_ = true;
};

struct FilePart {
    u32 material = 0;
    u32 first_vertex = 0;
    u32 vertex_count = 0;
    u32 first_index = 0;
    u32 index_count = 0;
};

[[nodiscard]] Shape read_shape(Reader& in, std::vector<FilePart>& parts) {
    Shape shape;
    shape.height = in.value<f32>();
    const u32 levels = in.value<u32>();
    for (u32 level = 0; level < levels && in.ok(); ++level) {
        Level out;
        const u32 count = in.value<u32>();
        for (u32 part = 0; part < count && in.ok(); ++part) {
            const auto from = in.value<FilePart>();
            parts.push_back(from);
            out.parts.push_back(Part{from.material, from.first_index, from.index_count});
        }
        shape.levels.push_back(std::move(out));
    }
    return shape;
}

[[nodiscard]] Vertex read_vertex(Reader& in) noexcept {
    constexpr f32 kUnorm = 1.0F / 65535.0F;
    constexpr f32 kSnorm = 1.0F / 32767.0F;
    Vertex out;
    out.position = in.value<cy::Vec3>();
    out.uv = in.value<cy::Vec2>();
    cy::i16 normal[4] = {};
    for (cy::i16& axis : normal) {
        axis = in.value<cy::i16>();
    }
    out.normal = cy::normalize(cy::Vec3{static_cast<f32>(normal[0]) * kSnorm,
                                        static_cast<f32>(normal[1]) * kSnorm,
                                        static_cast<f32>(normal[2]) * kSnorm});
    out.place.height = static_cast<f32>(in.value<u16>()) * kUnorm;
    out.place.radial = static_cast<f32>(in.value<u16>()) * kUnorm;
    out.place.openness = static_cast<f32>(in.value<u16>()) * kUnorm;
    out.place.phase = static_cast<f32>(in.value<u16>()) * kUnorm;
    return out;
}

/// The file's part-relative indices made the species' own, or false for one outside its part.
[[nodiscard]] bool rebase_indices(const std::vector<FilePart>& parts, Species& out) noexcept {
    for (const FilePart& part : parts) {
        const usize vertices_end = usize{part.first_vertex} + part.vertex_count;
        const usize indices_end = usize{part.first_index} + part.index_count;
        if (part.material >= out.materials.size() || vertices_end > out.vertices.size() ||
            indices_end > out.indices.size() || part.index_count % 3U != 0U) {
            return false;
        }
        for (usize at = part.first_index; at < indices_end; ++at) {
            if (out.indices[at] >= part.vertex_count) {
                return false;
            }
            out.indices[at] += part.first_vertex;
        }
    }
    return true;
}

[[nodiscard]] Status read_image(Reader& in, Image& out) {
    out.width = in.value<u32>();
    out.height = in.value<u32>();
    out.srgb = in.value<u32>() != 0U;
    const u32 format = in.value<u32>();
    if (format > static_cast<u32>(ImageFormat::Bc4)) {
        return fail(cy::ErrorCode::InvalidArgument, "a plant image is in an unknown format");
    }
    if (!in.ok() || out.width == 0U || out.height == 0U || out.width > kMaxImageEdge ||
        out.height > kMaxImageEdge) {
        return fail(cy::ErrorCode::InvalidArgument, "a plant image has no size it can be");
    }
    out.format = static_cast<ImageFormat>(format);
    usize bytes = 0;
    for (u32 level = 0; level < cy::rendering::foliage::mip_count(out.width, out.height); ++level) {
        bytes += level_bytes(out.format, std::max(out.width >> level, 1U),
                             std::max(out.height >> level, 1U));
    }
    const Span<const u8> mips = in.take(bytes);
    out.mips.assign(mips.begin(), mips.end());
    return in.ok()
               ? cy::ok()
               : fail(cy::ErrorCode::InvalidArgument, "a plant image is not the size it declares");
}

[[nodiscard]] Status read_species(Reader& in, usize images, Species& out) {
    const std::string name = in.name();
    const u32 material_count = in.value<u32>();
    struct Pictures {
        u32 colour;
        u32 normal;
        u32 openness;
    };
    const auto missing = [images](u32 image) { return image != kNoImage && image >= images; };
    std::vector<Pictures> pictures;
    for (u32 material = 0; material < material_count && in.ok(); ++material) {
        const auto one = in.value<Pictures>();
        if (missing(one.colour) || missing(one.normal) || missing(one.openness)) {
            return fail(cy::ErrorCode::InvalidArgument, "a plant's material names a missing image");
        }
        pictures.push_back(one);
    }
    const u32 bytes = in.value<u32>();
    const Span<const u8> plant = in.take(bytes);
    if (!in.ok()) {
        return fail(cy::ErrorCode::InvalidArgument, "the plant set ends early");
    }
    if (Status read = read_plant(plant, out); !read) {
        return read;
    }
    if (out.materials.size() != pictures.size()) {
        return fail(cy::ErrorCode::InvalidArgument, "a plant and its images disagree");
    }
    out.name = name;
    for (usize material = 0; material < pictures.size(); ++material) {
        out.materials[material].colour = pictures[material].colour;
        out.materials[material].normal = pictures[material].normal;
        out.materials[material].openness = pictures[material].openness;
    }
    return cy::ok();
}

}  // namespace

usize level_bytes(ImageFormat format, u32 width, u32 height) noexcept {
    const usize texels = usize{width} * height;
    const usize blocks = usize{(width + 3U) / 4U} * ((height + 3U) / 4U);
    switch (format) {
        case ImageFormat::Rgba8:
            return texels * 4U;
        case ImageFormat::Rg8:
            return texels * 2U;
        case ImageFormat::R8:
            return texels;
        case ImageFormat::Bc7:
        case ImageFormat::Bc5:
            return blocks * 16U;
        case ImageFormat::Bc4:
            return blocks * 8U;
    }
    return 0;
}

u32 Level::triangles() const noexcept {
    u32 total = 0;
    for (const Part& part : parts) {
        total += part.index_count / 3U;
    }
    return total;
}

const Species* PlantSet::find(const char* name) const noexcept {
    const auto found =
        std::ranges::find_if(species, [name](const Species& one) { return one.name == name; });
    return found == species.end() ? nullptr : &*found;
}

Status read_plant(Span<const u8> bytes, Species& out) {
    Reader in(bytes);
    if (!in.magic(kPlantMagic)) {
        return fail(cy::ErrorCode::InvalidArgument, "not a plant file");
    }
    out = Species{};
    const u32 materials = in.value<u32>();
    const u32 shapes = in.value<u32>();
    for (u32 material = 0; material < materials && in.ok(); ++material) {
        Material one;
        one.name = in.name();
        one.leaf = one.name == "leaf";
        out.materials.push_back(std::move(one));
    }
    std::vector<FilePart> parts;
    for (u32 shape = 0; shape < shapes && in.ok(); ++shape) {
        out.shapes.push_back(read_shape(in, parts));
    }
    const u32 vertices = in.value<u32>();
    const u32 indices = in.value<u32>();
    if (!in.ok() || in.left() != (usize{vertices} * kVertexBytes) + (usize{indices} * 4U)) {
        return fail(cy::ErrorCode::InvalidArgument, "the plant file is not the size it declares");
    }
    out.vertices.reserve(vertices);
    for (u32 vertex = 0; vertex < vertices; ++vertex) {
        out.vertices.push_back(read_vertex(in));
    }
    out.indices.resize(indices);
    for (u32& index : out.indices) {
        index = in.value<u32>();
    }
    if (!rebase_indices(parts, out)) {
        return fail(cy::ErrorCode::InvalidArgument, "a plant's part is outside the file");
    }
    return cy::ok();
}

Status read_plant_set(Span<const u8> bytes, PlantSet& out) {
    Reader in(bytes);
    if (!in.magic(kSetMagic)) {
        return fail(cy::ErrorCode::InvalidArgument, "not a cooked plant set");
    }
    out = PlantSet{};
    const u32 images = in.value<u32>();
    const u32 species = in.value<u32>();
    for (u32 image = 0; image < images && in.ok(); ++image) {
        if (Status read = read_image(in, out.images.emplace_back()); !read) {
            return read;
        }
    }
    for (u32 one = 0; one < species && in.ok(); ++one) {
        if (Status read = read_species(in, out.images.size(), out.species.emplace_back()); !read) {
            return read;
        }
    }
    if (!in.ok() || in.left() != 0U) {
        return fail(cy::ErrorCode::InvalidArgument, "the plant set is not the size it declares");
    }
    return cy::ok();
}

Status read_file(const std::string& path, std::vector<u8>& out) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return fail(cy::ErrorCode::NotFound, "a plant's file is missing");
    }
    const std::streamoff size = file.tellg();
    out.resize(static_cast<usize>(std::max<std::streamoff>(size, 0)));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(out.data()), size);
    return file ? cy::ok() : Status(fail(cy::ErrorCode::Io, "a plant's file cannot be read"));
}

Status load_plant_set(const std::string& path, PlantSet& out) {
    std::vector<u8> bytes;
    if (Status read = read_file(path, bytes); !read) {
        return read;
    }
    return read_plant_set(Span<const u8>(bytes.data(), bytes.size()), out);
}

}  // namespace sample::plants
