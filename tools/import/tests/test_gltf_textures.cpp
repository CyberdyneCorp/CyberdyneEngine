// SPDX-License-Identifier: MIT
// The textures of a glTF: where an image is read from, what each map is cooked to, what is refused,
// and what a second import does. The documents and their images are made here, as test_gltf.cpp's
// are, so that every colour a check expects is written beside it.

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/derived_cache.h>
#include <cy/core/assets/file.h>
#include <cy/core/math/scalar.h>
#include <cy/import/block_decode.h>
#include <cy/import/gltf.h>
#include <cy/import/image_codecs.h>
#include <cy/import/model.h>
#include <cy/import/pipeline.h>
#include <cy/test/test.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

using namespace cy::import;
using cy::f32;
using cy::i32;
using cy::u32;
using cy::u8;
using cy::usize;
using cy::Vec2;

namespace {

using Bytes = std::vector<u8>;
using Texel = std::array<u8, 4>;

std::string base64(const Bytes& bytes) {
    static constexpr char kAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string text;
    for (usize index = 0; index < bytes.size(); index += 3) {
        const u32 b = index + 1 < bytes.size() ? bytes[index + 1] : 0U;
        const u32 c = index + 2 < bytes.size() ? bytes[index + 2] : 0U;
        const u32 packed = (static_cast<u32>(bytes[index]) << 16U) | (b << 8U) | c;
        text += kAlphabet[(packed >> 18U) & 0x3FU];
        text += kAlphabet[(packed >> 12U) & 0x3FU];
        text += index + 1 < bytes.size() ? kAlphabet[(packed >> 6U) & 0x3FU] : '=';
        text += index + 2 < bytes.size() ? kAlphabet[packed & 0x3FU] : '=';
    }
    return text;
}

void put_be32(Bytes& out, u32 value) {
    for (u32 shift = 32; shift != 0; shift -= 8) {
        out.push_back(static_cast<u8>((value >> (shift - 8U)) & 0xFFU));
    }
}

void put_chunk(Bytes& png, std::string_view type, const Bytes& body) {
    put_be32(png, static_cast<u32>(body.size()));
    png.insert(png.end(), type.begin(), type.end());
    png.insert(png.end(), body.begin(), body.end());
    put_be32(png, 0);  // The decoder reads no chunk checksum.
}

/// An RGBA PNG whose texel at (x, y) is `at(x, y)`, in one stored block.
Bytes png_of(u32 width, u32 height, const std::function<Texel(u32, u32)>& at) {
    Bytes rows;
    for (u32 y = 0; y < height; ++y) {
        rows.push_back(0);
        for (u32 x = 0; x < width; ++x) {
            const Texel texel = at(x, y);
            rows.insert(rows.end(), texel.begin(), texel.end());
        }
    }
    CY_REQUIRE(rows.size() < 65536);
    u32 low = 1;
    u32 high = 0;
    for (const u8 byte : rows) {
        low = (low + byte) % 65521U;
        high = (high + low) % 65521U;
    }
    Bytes stream{0x78, 0x01, 0x01};
    const auto length = static_cast<u32>(rows.size());
    for (const u32 word : {length, ~length}) {
        stream.push_back(static_cast<u8>(word & 0xFFU));
        stream.push_back(static_cast<u8>((word >> 8U) & 0xFFU));
    }
    stream.insert(stream.end(), rows.begin(), rows.end());
    put_be32(stream, (high << 16U) | low);

    Bytes header;
    put_be32(header, width);
    put_be32(header, height);
    header.insert(header.end(), {8, 6, 0, 0, 0});
    Bytes png{137, 80, 78, 71, 13, 10, 26, 10};
    put_chunk(png, "IHDR", header);
    put_chunk(png, "IDAT", stream);
    put_chunk(png, "IEND", {});
    return png;
}

Bytes solid(u8 red, u8 green, u8 blue, u8 alpha = 255) {
    return png_of(8, 8, [=](u32, u32) { return Texel{red, green, blue, alpha}; });
}

/// A document of one mesh with a quad for each material, and one texture for each image.
struct Model {
    /// Each a JSON object, in order.
    std::vector<std::string> materials;
    std::vector<std::string> images;
    std::string samplers = "{}";
    /// `textures[i]` in place of `{"source":i,"sampler":0}`.
    std::map<usize, std::string> textures;
    /// The first primitive has no TEXCOORD_0.
    bool first_without_uvs = false;
    /// Bytes behind the geometry, each with a buffer view, for images kept in the buffer.
    std::vector<Bytes> kept;

    [[nodiscard]] Bytes buffer() const {
        Bytes out;
        const f32 floats[] = {0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0,  // positions
                              0, 0, 1, 0, 0, 1, 1, 1};             // coordinates
        out.resize(sizeof(floats));
        std::memcpy(out.data(), floats, sizeof(floats));
        for (const u8 index : std::initializer_list<u8>{0, 1, 2, 2, 1, 3}) {
            out.push_back(index);
            out.push_back(0);
        }
        for (const Bytes& bytes : kept) {
            out.insert(out.end(), bytes.begin(), bytes.end());
        }
        return out;
    }

    /// The document. `uri` is the buffer's, and empty for the binary chunk of a `.glb`.
    [[nodiscard]] std::string json(const std::string& uri) const {
        const auto list = [](const std::vector<std::string>& items) {
            std::string text = "[";
            for (const std::string& item : items) {
                text += (text.size() > 1 ? "," : "") + item;
            }
            return text + "]";
        };
        std::vector<std::string> views = {R"({"buffer":0,"byteOffset":0,"byteLength":48})",
                                          R"({"buffer":0,"byteOffset":48,"byteLength":32})",
                                          R"({"buffer":0,"byteOffset":80,"byteLength":12})"};
        usize offset = 92;
        for (const Bytes& bytes : kept) {
            views.push_back(R"({"buffer":0,"byteOffset":)" + std::to_string(offset) +
                            R"(,"byteLength":)" + std::to_string(bytes.size()) + "}");
            offset += bytes.size();
        }
        std::vector<std::string> named;
        for (usize index = 0; index < images.size(); ++index) {
            const auto found = textures.find(index);
            named.push_back(found != textures.end()
                                ? found->second
                                : R"({"sampler":0,"source":)" + std::to_string(index) + "}");
        }
        std::vector<std::string> primitives;
        for (usize index = 0; index < materials.size(); ++index) {
            const bool plain = first_without_uvs && index == 0;
            primitives.push_back(
                std::string(plain ? R"({"attributes":{"POSITION":0})"
                                  : R"({"attributes":{"POSITION":0,"TEXCOORD_0":1})") +
                R"(,"indices":2,"material":)" + std::to_string(index) + "}");
        }
        std::string text = R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":)";
        text += std::to_string(offset);
        text += uri.empty() ? "" : R"(,"uri":")" + uri + R"(")";
        text += R"(}],"bufferViews":)" + list(views);
        text += R"(,"accessors":[{"bufferView":0,"componentType":5126,"count":4,"type":"VEC3"},)"
                R"({"bufferView":1,"componentType":5126,"count":4,"type":"VEC2"},)"
                R"({"bufferView":2,"componentType":5123,"count":6,"type":"SCALAR"}])";
        text += R"(,"materials":)" + list(materials) + R"(,"images":)" + list(images);
        text += R"(,"textures":)" + list(named) + R"(,"samplers":[)" + samplers + "]";
        text += R"(,"meshes":[{"name":"Panel","primitives":)" + list(primitives) + "}]";
        text += R"(,"nodes":[{"name":"Panel","mesh":0}],"scenes":[{"nodes":[0]}],"scene":0})";
        return text;
    }

    [[nodiscard]] Bytes gltf() const {
        const std::string text = json("data:application/octet-stream;base64," + base64(buffer()));
        return {text.begin(), text.end()};
    }

    [[nodiscard]] Bytes glb() const {
        std::string text = json("");
        text.resize((text.size() + 3) & ~usize{3}, ' ');
        Bytes bin = buffer();
        bin.resize((bin.size() + 3) & ~usize{3}, 0);
        Bytes out;
        const auto put_le32 = [&out](u32 value) {
            for (u32 shift = 0; shift < 32; shift += 8) {
                out.push_back(static_cast<u8>((value >> shift) & 0xFFU));
            }
        };
        put_le32(0x46546C67U);
        put_le32(2);
        put_le32(static_cast<u32>(28 + text.size() + bin.size()));
        put_le32(static_cast<u32>(text.size()));
        put_le32(0x4E4F534AU);
        out.insert(out.end(), text.begin(), text.end());
        put_le32(static_cast<u32>(bin.size()));
        put_le32(0x004E4942U);
        out.insert(out.end(), bin.begin(), bin.end());
        return out;
    }
};

std::string embedded(const Bytes& image, std::string_view name) {
    return R"({"name":")" + std::string(name) + R"(","uri":"data:image/png;base64,)" +
           base64(image) + R"("})";
}

/// Files by the path a document names them with, and what was asked for.
class Files final : public ImportResolver {
public:
    std::map<std::string, Bytes, std::less<>> held;
    std::vector<std::string> read_paths;
    std::vector<std::string> absent;

    cy::Expected<cy::Span<const u8>, cy::Error> read(std::string_view path) noexcept override {
        read_paths.emplace_back(path);
        const auto found = held.find(path);
        if (found == held.end()) {
            return cy::fail(cy::ErrorCode::NotFound, "not there");
        }
        return cy::Span<const u8>(found->second.data(), found->second.size());
    }
    cy::Status observe(std::string_view name, const cy::assets::ContentHash&) noexcept override {
        absent.emplace_back(name);
        return cy::ok();
    }
};

ImportResult imported(const Bytes& source, Files* files = nullptr,
                      const char* path = "models/panel.gltf") {
    GltfImporter importer;
    ImportRequest request;
    request.source = cy::assets::VirtualPath::normalise(path).value();
    request.bytes = {source.data(), source.size()};
    request.resolver = files;
    ImportResult result;
    CY_REQUIRE(importer.import(request, result).has_value());
    return result;
}

const SubAsset* find(const ImportResult& result, std::string_view name) {
    for (const SubAsset& produced : result.assets()) {
        if (produced.view() == name) {
            return &produced;
        }
    }
    return nullptr;
}

usize textures_in(const ImportResult& result) {
    usize count = 0;
    for (const SubAsset& produced : result.assets()) {
        count += produced.kind == cy::assets::AssetKind::Texture ? 1U : 0U;
    }
    return count;
}

const ImportDiagnostic* said(const ImportResult& result, std::string_view code) {
    for (const ImportDiagnostic& diagnostic : result.diagnostics()) {
        if (code == diagnostic.code) {
            return &diagnostic;
        }
    }
    return nullptr;
}

/// What the report with `code` is about, and what it says. Empty when there is none.
std::string subject_of(const ImportResult& result, std::string_view code) {
    const ImportDiagnostic* diagnostic = said(result, code);
    return diagnostic != nullptr ? diagnostic->subject : "";
}
std::string detail_of(const ImportResult& result, std::string_view code) {
    const ImportDiagnostic* diagnostic = said(result, code);
    return diagnostic != nullptr ? diagnostic->detail : "";
}

StandardMaterial material_of(const ImportResult& result, std::string_view name) {
    const SubAsset* produced = find(result, name);
    CY_REQUIRE(produced != nullptr);
    StandardMaterial material;
    CY_REQUIRE(read_cooked_material(produced->payload.span(), material).has_value());
    return material;
}

/// A cooked texture read back: its first level's texels.
struct Cooked {
    u32 width = 0;
    u32 height = 0;
    bool srgb = false;
    cy::Array<u8> texels;

    [[nodiscard]] Texel at(u32 x, u32 y) const {
        Texel texel{};
        std::memcpy(texel.data(), texels.data() + (((usize{y} * width) + x) * 4), 4);
        return texel;
    }
};

Cooked texture_of(const ImportResult& result, const StandardMapLink& map) {
    CY_REQUIRE_FALSE(map.name.empty());
    const SubAsset* produced = find(result, map.name);
    CY_REQUIRE(produced != nullptr);
    const cy::Span<const u8> payload = produced->payload.span();
    CY_REQUIRE(payload.size() > 20);
    CY_REQUIRE(payload[4] == static_cast<u8>(TextureFormat::BC7));
    CY_REQUIRE(payload[6] == 1);
    Cooked cooked;
    cooked.srgb = payload[7] != 0;
    std::memcpy(&cooked.width, payload.data() + 8, 4);
    std::memcpy(&cooked.height, payload.data() + 12, 4);
    CY_REQUIRE(decode_mip_chain({payload.data() + 20, payload.size() - 20}, cooked.width,
                                cooked.height, 1, 0, TextureFormat::BC7, cooked.texels)
                   .has_value());
    return cooked;
}

/// Within what one block of BC7 rounds away.
bool near(const Texel& actual, int red, int green, int blue, int spare = 3) {
    const bool close = std::abs(actual[0] - red) <= spare && std::abs(actual[1] - green) <= spare &&
                       std::abs(actual[2] - blue) <= spare;
    if (!close) {
        std::fprintf(stderr, "%d %d %d is not %d %d %d\n", actual[0], actual[1], actual[2], red,
                     green, blue);
    }
    return close;
}

MeshData mesh_of(const ImportResult& result) {
    const SubAsset* produced = find(result, "mesh/Panel");
    CY_REQUIRE(produced != nullptr);
    MeshData mesh;
    CY_REQUIRE(read_cooked_mesh(produced->payload.span(), mesh).has_value());
    return mesh;
}

constexpr const char* kBaseOnly =
    R"({"name":"Oak","pbrMetallicRoughness":{"baseColorTexture":{"index":0}}})";

}  // namespace

CY_TEST_CASE("gltf textures: every map is cooked in its own colour space and linked") {
    Model model;
    model.images = {embedded(solid(200, 100, 50), "wood"), embedded(solid(128, 128, 255), "bump"),
                    embedded(solid(7, 90, 210), "surface"), embedded(solid(10, 220, 30), "glow")};
    model.materials = {R"({"name":"Oak","pbrMetallicRoughness":{"baseColorFactor":[0.5,1,1,1],)"
                       R"("baseColorTexture":{"index":0},"metallicRoughnessTexture":{"index":2},)"
                       R"("roughnessFactor":0.7},"normalTexture":{"index":1},)"
                       R"("emissiveTexture":{"index":3},"emissiveFactor":[1,0.5,0.25]})"};
    const ImportResult result = imported(model.gltf());
    CY_CHECK_FALSE(result.has_errors());
    CY_CHECK(result.warning_count() == 0);
    CY_CHECK(textures_in(result) == 4);

    const StandardMaterial material = material_of(result, "material/Oak");
    CY_CHECK(material.base_colour[0] == 0.5F);
    CY_CHECK(cy::math::nearly_equal(material.roughness, 0.7F, 1e-6F));
    CY_CHECK(material.emissive[2] == 0.25F);

    const Cooked base = texture_of(result, material.map(StandardMap::BaseColor));
    CY_CHECK(base.srgb);
    CY_CHECK(near(base.at(3, 3), 200, 100, 50));
    const Cooked normal = texture_of(result, material.map(StandardMap::Normal));
    CY_CHECK_FALSE(normal.srgb);
    CY_CHECK(near(normal.at(3, 3), 128, 128, 255));
    const Cooked packed = texture_of(result, material.map(StandardMap::OcclusionRoughnessMetallic));
    CY_CHECK_FALSE(packed.srgb);
    // Red is not the material's: with no occlusion texture it is open, whatever the image holds.
    CY_CHECK(near(packed.at(3, 3), 255, 90, 210));
    const Cooked glow = texture_of(result, material.map(StandardMap::Emissive));
    CY_CHECK(glow.srgb);
    CY_CHECK(near(glow.at(3, 3), 10, 220, 30));
}

CY_TEST_CASE("gltf textures: a file, a data URI and a buffer view cook to the same bytes") {
    const Bytes image = png_of(16, 16, [](u32 x, u32 y) {
        return Texel{static_cast<u8>(x * 16U), static_cast<u8>(y * 16U), 80, 255};
    });
    Model beside;
    beside.materials = {kBaseOnly};
    beside.images = {R"({"name":"wood","uri":"textures/old%20wood.png"})"};
    Files files;
    files.held["textures/old wood.png"] = image;
    const ImportResult from_file = imported(beside.gltf(), &files);

    Model inside = beside;
    inside.images = {embedded(image, "wood")};
    const ImportResult from_uri = imported(inside.gltf());

    Model binary = beside;
    binary.kept = {image};
    binary.images = {R"({"name":"wood","mimeType":"image/png","bufferView":3})"};
    const ImportResult from_glb = imported(binary.glb(), nullptr, "models/panel.glb");

    for (const ImportResult* result : {&from_file, &from_uri, &from_glb}) {
        CY_CHECK_FALSE(result->has_errors());
        CY_CHECK(result->warning_count() == 0);
        const SubAsset* texture = find(*result, "texture/wood");
        const SubAsset* first = find(from_file, "texture/wood");
        CY_REQUIRE(texture != nullptr);
        CY_REQUIRE(texture->payload.size() == first->payload.size());
        CY_CHECK(std::memcmp(texture->payload.data(), first->payload.data(),
                             first->payload.size()) == 0);
        CY_CHECK(material_of(*result, "material/Oak").map(StandardMap::BaseColor).name ==
                 "texture/wood");
    }
}

CY_TEST_CASE("gltf textures: each material keeps its own, and a shared image is cooked once") {
    Model model;
    model.images = {embedded(solid(200, 0, 0), "red"), embedded(solid(0, 0, 200), "blue")};
    model.materials = {R"({"name":"A","pbrMetallicRoughness":{"baseColorTexture":{"index":0}}})",
                       R"({"name":"B","pbrMetallicRoughness":{"baseColorTexture":{"index":1}}})",
                       R"({"name":"Plain"})",
                       R"({"name":"C","pbrMetallicRoughness":{"baseColorTexture":{"index":0}},)"
                       R"("emissiveTexture":{"index":0}})"};
    const ImportResult result = imported(model.gltf());
    CY_CHECK(textures_in(result) == 2);
    const auto base = [&](std::string_view name) {
        return material_of(result, name).map(StandardMap::BaseColor);
    };
    CY_CHECK(near(texture_of(result, base("material/A")).at(0, 0), 200, 0, 0));
    CY_CHECK(near(texture_of(result, base("material/B")).at(0, 0), 0, 0, 200));
    CY_CHECK(base("material/Plain").name.empty());
    CY_CHECK(base("material/C").name == base("material/A").name);
    CY_CHECK(material_of(result, "material/C").map(StandardMap::Emissive).name == "texture/red");
}

CY_TEST_CASE("gltf textures: occlusion is packed with its strength, from an image of its own") {
    Model model;
    model.images = {embedded(solid(0, 60, 190), "surface"),
                    embedded(png_of(16, 4,
                                    [](u32 x, u32) {
                                        return x < 8 ? Texel{0, 9, 9, 255} : Texel{255, 9, 9, 255};
                                    }),
                             "shade")};
    model.materials = {R"({"name":"Both","pbrMetallicRoughness":)"
                       R"({"metallicRoughnessTexture":{"index":0}},)"
                       R"("occlusionTexture":{"index":1,"strength":0.5}})",
                       R"({"name":"Alone","occlusionTexture":{"index":1}})"};
    const ImportResult result = imported(model.gltf());
    CY_CHECK_FALSE(result.has_errors());
    const auto packed = [&](std::string_view name) {
        return texture_of(result,
                          material_of(result, name).map(StandardMap::OcclusionRoughnessMetallic));
    };
    const Cooked both = packed("material/Both");
    CY_CHECK(both.width == 16);
    CY_CHECK(both.height == 8);
    // Half the strength leaves half the light: 1 + 0.5 * (0 - 1).
    CY_CHECK(near(both.at(2, 2), 128, 60, 190));
    CY_CHECK(near(both.at(13, 2), 255, 60, 190));
    const Cooked alone = packed("material/Alone");
    CY_CHECK(near(alone.at(1, 1), 0, 255, 255));
    CY_CHECK(near(alone.at(14, 1), 255, 255, 255));
}

CY_TEST_CASE("gltf textures: a normal's scale is in its texels, and a scale is a texture") {
    // (1, -1, 1) of length one, left as it is, and its slopes halved.
    Model model;
    model.images = {embedded(solid(201, 54, 201), "bump")};
    model.materials = {R"({"name":"Half","normalTexture":{"index":0,"scale":0.5}})",
                       R"({"name":"Whole","normalTexture":{"index":0}})"};
    const ImportResult result = imported(model.gltf());
    CY_CHECK(textures_in(result) == 2);
    const auto normal = [&](std::string_view name) {
        return texture_of(result, material_of(result, name).map(StandardMap::Normal)).at(4, 4);
    };
    CY_CHECK(near(normal("material/Whole"), 201, 54, 201));
    CY_CHECK(near(normal("material/Half"), 180, 75, 232));
}

CY_TEST_CASE("gltf textures: cut-out, two sides and wrap are carried") {
    Model model;
    model.images = {embedded(
        png_of(8, 8,
               [](u32 x, u32) { return Texel{90, 160, 40, static_cast<u8>(x < 4 ? 255 : 0)}; }),
        "leaf")};
    model.samplers = R"({"wrapS":33071,"wrapT":33648})";
    model.materials = {R"({"name":"Leaf","alphaMode":"MASK","alphaCutoff":0.3,"doubleSided":true,)"
                       R"("pbrMetallicRoughness":{"baseColorTexture":{"index":0}}})",
                       kBaseOnly};
    const ImportResult result = imported(model.gltf());
    CY_CHECK_FALSE(result.has_errors());
    const StandardMaterial leaf = material_of(result, "material/Leaf");
    CY_CHECK(leaf.alpha_mode == 1);
    CY_CHECK(cy::math::nearly_equal(leaf.alpha_cutoff, 0.3F, 1e-6F));
    CY_CHECK(leaf.double_sided);
    const StandardMapLink& map = leaf.map(StandardMap::BaseColor);
    CY_CHECK(map.wrap[0] == TextureWrap::Clamp);
    CY_CHECK(map.wrap[1] == TextureWrap::Mirror);
    const Cooked cut = texture_of(result, map);
    CY_CHECK(cut.at(1, 1)[3] > 250);
    CY_CHECK(cut.at(6, 1)[3] < 5);
    // An opaque material's alpha means nothing in glTF, and is not kept to be mistaken for one.
    const StandardMapLink opaque = material_of(result, "material/Oak").map(StandardMap::BaseColor);
    CY_CHECK(opaque.name != map.name);
    CY_CHECK(texture_of(result, opaque).at(6, 1)[3] > 250);
}

CY_TEST_CASE(
    "gltf textures: a blended material keeps its opacity, and says that it is seen through") {
    Model model;
    model.images = {embedded(
        png_of(8, 8,
               [](u32 x, u32) { return Texel{90, 160, 40, static_cast<u8>(x < 4 ? 200 : 40)}; }),
        "pane")};
    model.materials = {R"({"name":"Pane","alphaMode":"BLEND","pbrMetallicRoughness":)"
                       R"({"baseColorFactor":[1,1,1,0.5],"baseColorTexture":{"index":0}}})",
                       kBaseOnly};
    const ImportResult result = imported(model.gltf());
    CY_CHECK_FALSE(result.has_errors());
    CY_CHECK(said(result, "blend-not-carried") == nullptr);
    const StandardMaterial pane = material_of(result, "material/Pane");
    CY_CHECK(pane.see_through);
    CY_CHECK(pane.alpha_mode == 2);
    CY_CHECK(pane.transmission == 0.0F);
    CY_CHECK(pane.base_colour[3] == 0.5F);
    const Cooked texture = texture_of(result, pane.map(StandardMap::BaseColor));
    CY_CHECK(std::abs(texture.at(1, 1)[3] - 200) < 6);
    CY_CHECK(std::abs(texture.at(6, 1)[3] - 40) < 6);
    CY_CHECK_FALSE(material_of(result, "material/Oak").see_through);
}

CY_TEST_CASE("gltf textures: transmission is carried, its map in the alpha of the colour") {
    Model model;
    model.images = {embedded(solid(200, 100, 50), "tint"),
                    embedded(png_of(8, 8,
                                    [](u32 x, u32) {
                                        return Texel{static_cast<u8>(x < 4 ? 255 : 0), 0, 0, 255};
                                    }),
                             "where")};
    model.materials = {
        R"({"name":"Clear","extensions":{"KHR_materials_transmission":{"transmissionFactor":0.75}}})",
        R"({"name":"Partly","pbrMetallicRoughness":{"baseColorTexture":{"index":0}},)"
        R"("extensions":{"KHR_materials_transmission":)"
        R"({"transmissionFactor":1,"transmissionTexture":{"index":1}}}})",
        R"({"name":"Solid","extensions":{"KHR_materials_transmission":{"transmissionFactor":0}}})",
        R"({"name":"Both","alphaMode":"MASK","extensions":{"KHR_materials_transmission":)"
        R"({"transmissionFactor":1,"transmissionTexture":{"index":1}}}})"};
    const ImportResult result = imported(model.gltf());
    CY_CHECK_FALSE(result.has_errors());
    CY_CHECK(said(result, "extension-not-carried") == nullptr);
    const StandardMaterial clear = material_of(result, "material/Clear");
    CY_CHECK(clear.see_through);
    CY_CHECK(clear.transmission == 0.75F);
    CY_CHECK(clear.map(StandardMap::BaseColor).name.empty());
    const StandardMaterial partly = material_of(result, "material/Partly");
    CY_CHECK(partly.transmission == 1.0F);
    const Cooked glass = texture_of(result, partly.map(StandardMap::BaseColor));
    CY_CHECK(near(glass.at(1, 1), 200, 100, 50));
    CY_CHECK(glass.at(1, 1)[3] > 250);
    CY_CHECK(glass.at(6, 1)[3] < 5);
    CY_CHECK_FALSE(material_of(result, "material/Solid").see_through);
    CY_CHECK(subject_of(result, "transmission-map-not-carried") == "Both");
}

CY_TEST_CASE("gltf textures: a blended record of before there was glass is drawn as it was") {
    StandardMaterial blended;
    blended.alpha_mode = 2;
    cy::Array<u8> bytes;
    CY_REQUIRE(write_cooked_material(blended, bytes).has_value());
    CY_CHECK(bytes[0] == 4);
    StandardMaterial back;
    CY_REQUIRE(read_cooked_material(bytes.span(), back).has_value());
    CY_CHECK(back.see_through);
    for (usize length = 0; length < bytes.size(); ++length) {
        CY_CHECK_FALSE(read_cooked_material({bytes.data(), length}, back).has_value());
    }
    // As it was written then: version 2, the same 13 words and one link.
    StandardMaterial solid;
    cy::Array<u8> old;
    CY_REQUIRE(write_cooked_material(solid, old).has_value());
    CY_CHECK(old[0] == 2);
    old[usize{10} * 4U] = 2;
    CY_REQUIRE(read_cooked_material(old.span(), back).has_value());
    CY_CHECK(back.alpha_mode == 2);
    CY_CHECK_FALSE(back.see_through);
}

CY_TEST_CASE("gltf textures: a transform the maps share moves the coordinates") {
    const std::string moved =
        R"("extensions":{"KHR_texture_transform":{"offset":[0.25,0.5],"scale":[2,3],)"
        R"("rotation":1.5707963267948966}})";
    Model model;
    model.images = {embedded(solid(1, 2, 3), "a"), embedded(solid(128, 128, 255), "b")};
    model.materials = {R"({"name":"Moved","pbrMetallicRoughness":{"baseColorTexture":{"index":0,)" +
                       moved + R"(}},"normalTexture":{"index":1,)" + moved + "}}"};
    const ImportResult result = imported(model.gltf());
    CY_CHECK(result.warning_count() == 0);
    const MeshData mesh = mesh_of(result);
    CY_REQUIRE(mesh.uvs.size() == 4);
    for (usize vertex = 0; vertex < 4; ++vertex) {
        // The quad's coordinates are its positions. A quarter turn: u becomes v, v becomes -u.
        const f32 u = mesh.positions[vertex].x * 2.0F;
        const f32 v = mesh.positions[vertex].y * 3.0F;
        CY_CHECK(cy::math::nearly_equal(mesh.uvs[vertex].x, v + 0.25F, 1e-5F));
        CY_CHECK(cy::math::nearly_equal(mesh.uvs[vertex].y, 0.5F - u, 1e-5F));
    }

    model.materials = {R"({"name":"Apart","pbrMetallicRoughness":{"baseColorTexture":{"index":0}},)"
                       R"("normalTexture":{"index":1,)" +
                       moved + "}}"};
    const ImportResult apart = imported(model.gltf());
    CY_CHECK(said(apart, "transform-not-carried") != nullptr);
    CY_CHECK(textures_in(apart) == 2);
}

CY_TEST_CASE("gltf textures: a primitive without coordinates does not cost the others theirs") {
    Model model;
    model.images = {embedded(solid(200, 0, 0), "red")};
    model.first_without_uvs = true;
    model.materials = {R"({"name":"Plain"})", kBaseOnly};
    const MeshData mesh = mesh_of(imported(model.gltf()));
    CY_REQUIRE(mesh.uvs.size() == mesh.positions.size());
    f32 furthest = 0.0F;
    for (const Vec2 uv : mesh.uvs.span()) {
        furthest = std::fmax(furthest, uv.x + uv.y);
    }
    CY_CHECK(furthest == 2.0F);
}

CY_TEST_CASE("gltf textures: an emissive strength multiplies the factor") {
    Model model;
    model.images = {embedded(solid(200, 0, 0), "red")};
    model.materials = {
        R"({"name":"Lamp","emissiveFactor":[1,0.5,0],"emissiveTexture":{"index":0},)"
        R"("extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":400}}})",
        R"({"name":"Dark","emissiveFactor":[1,1,1],)"
        R"("extensions":{"KHR_materials_emissive_strength":{"emissiveStrength":-3}}})"};
    const ImportResult result = imported(model.gltf());
    CY_CHECK(said(result, "extension-not-carried") == nullptr);
    const StandardMaterial lamp = material_of(result, "material/Lamp");
    CY_CHECK(lamp.emissive[0] == 400.0F);
    CY_CHECK(lamp.emissive[1] == 200.0F);
    CY_CHECK(material_of(result, "material/Dark").emissive[0] == 0.0F);
}

CY_TEST_CASE("gltf textures: what is not carried is said, and the rest is") {
    Model model;
    model.images = {embedded(solid(200, 0, 0), "red"), embedded(solid(1, 1, 1), "second"),
                    embedded(solid(1, 1, 1), "third")};
    model.textures[1] = R"({"extensions":{"KHR_texture_basisu":{"source":1}}})";
    model.materials = {
        R"({"name":"Glass","pbrMetallicRoughness":)"
        R"({"baseColorTexture":{"index":0}},"normalTexture":{"index":2,"texCoord":1},)"
        R"("emissiveTexture":{"index":1},"extensions":{"KHR_materials_clearcoat":{}}})"};
    const ImportResult result = imported(model.gltf());
    CY_CHECK_FALSE(result.has_errors());
    for (const char* code :
         {"uv-set-not-carried", "texture-without-image", "extension-not-carried"}) {
        CY_CHECK(subject_of(result, code) == "Glass");
    }
    CY_CHECK(detail_of(result, "extension-not-carried").find("KHR_materials_clearcoat") !=
             std::string::npos);
    const StandardMaterial glass = material_of(result, "material/Glass");
    CY_CHECK(glass.map(StandardMap::BaseColor).name == "texture/red");
    CY_CHECK(glass.map(StandardMap::Normal).name.empty());
    CY_CHECK(glass.map(StandardMap::Emissive).name.empty());
}

CY_TEST_CASE("gltf textures: a primitive without a material is said to take the first one") {
    Model model;
    model.materials = {kBaseOnly, R"({"name":"Ash"})"};
    model.images = {embedded(solid(200, 0, 0), "wood")};
    std::string text = model.json("data:application/octet-stream;base64," + base64(model.buffer()));
    CY_CHECK(said(imported({text.begin(), text.end()}), "no-material") == nullptr);
    const std::string named = R"("indices":2,"material":1)";
    const usize at = text.find(named);
    CY_REQUIRE(at != std::string::npos);
    text.replace(at, named.size(), R"("indices":2)");
    const ImportResult result = imported({text.begin(), text.end()});
    CY_CHECK(subject_of(result, "no-material") == "mesh/Panel");
    CY_CHECK(mesh_of(result).sections[1].material == 0U);
}

CY_TEST_CASE("gltf textures: hard texels and vertex colours are said to be left out") {
    Model model;
    model.materials = {kBaseOnly};
    model.images = {embedded(solid(200, 0, 0), "wood")};
    CY_CHECK(imported(model.gltf()).diagnostics().empty());
    model.samplers = R"({"magFilter":9728})";
    std::string text = model.json("data:application/octet-stream;base64," + base64(model.buffer()));
    const std::string position = R"("POSITION":0,)";
    text.insert(text.find(position), R"("COLOR_0":0,)");
    const ImportResult result = imported({text.begin(), text.end()});
    CY_CHECK(subject_of(result, "filter-not-carried") == "Oak");
    CY_CHECK(subject_of(result, "vertex-colours-not-carried") == "mesh/Panel");
}

CY_TEST_CASE("gltf textures: a path that leaves the project is refused and never read") {
    for (const char* uri : {"../../secret.png", "%2e%2e/%2E%2E/secret.png", "/etc/passwd",
                            "file:///etc/passwd", "http://example.com/a.png", "C:/secret.png",
                            "a/../../../secret.png", R"(..\\..\\secret.png)"}) {
        Model model;
        model.images = {std::string(R"({"uri":")") + uri + R"("})"};
        model.materials = {kBaseOnly};
        Files files;
        const ImportResult result = imported(model.gltf(), &files);
        CY_CHECK_FALSE(result.has_errors());
        CY_CHECK(files.read_paths.empty());
        CY_CHECK(files.absent.empty());
        CY_CHECK(result.warning_count() == 1);
        CY_CHECK((said(result, "texture-outside-project") != nullptr ||
                  said(result, "unreadable-texture") != nullptr));
        CY_CHECK(material_of(result, "material/Oak").map(StandardMap::BaseColor).name ==
                 "texture/missing");
    }
}

CY_TEST_CASE("gltf textures: a buffer outside the project is refused too") {
    Model model;
    model.materials = {R"({"name":"Oak"})"};
    const std::string text = model.json("../../panel.bin");
    Files files;
    const ImportResult result = imported(Bytes(text.begin(), text.end()), &files);
    CY_CHECK(result.has_errors());
    CY_CHECK(said(result, "buffer-outside-project") != nullptr);
    CY_CHECK(files.read_paths.empty());
}

CY_TEST_CASE("gltf textures: a missing base colour is a checker, other missing maps are left out") {
    Model model;
    model.images = {R"({"uri":"wood.png"})", R"({"uri":"bump.png"})"};
    model.materials = {R"({"name":"Oak","pbrMetallicRoughness":{"baseColorTexture":{"index":0}},)"
                       R"("normalTexture":{"index":1}})"};
    Files files;
    const ImportResult result = imported(model.gltf(), &files);
    CY_CHECK_FALSE(result.has_errors());
    CY_CHECK(result.warning_count() == 2);
    CY_CHECK(subject_of(result, "missing-texture") == "wood.png");
    // Recorded as they would be called if they were there, so the cache notices when they are.
    CY_CHECK(files.absent == std::vector<std::string>{"models/wood.png", "models/bump.png"});
    const StandardMaterial oak = material_of(result, "material/Oak");
    const Cooked checker = texture_of(result, oak.map(StandardMap::BaseColor));
    CY_CHECK(near(checker.at(2, 2), 255, 0, 255));
    CY_CHECK(near(checker.at(10, 2), 0, 0, 0));
    CY_CHECK(oak.map(StandardMap::Normal).name.empty());
}

CY_TEST_CASE("gltf textures: a damaged, truncated or absurd image is refused by name") {
    const Bytes whole = png_of(
        16, 16, [](u32 x, u32 y) { return Texel{static_cast<u8>(x), static_cast<u8>(y), 0, 255}; });
    Bytes truncated(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(whole.size() / 2));
    Bytes vast = whole;
    vast.at(16) = 0x7F;  // The width's first byte: over two thousand million texels.
    Bytes damaged = whole;
    damaged.at(whole.size() / 2) ^= 0xFFU;
    const Bytes webp = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'E', 'B', 'P'};
    for (const Bytes* image :
         std::initializer_list<const Bytes*>{&truncated, &vast, &damaged, &webp}) {
        Model model;
        model.images = {embedded(*image, "broken")};
        model.materials = {kBaseOnly};
        const ImportResult result = imported(model.gltf());
        CY_CHECK_FALSE(result.has_errors());
        CY_CHECK(subject_of(result, "unreadable-texture") == "broken");
        CY_CHECK(mesh_of(result).triangle_count() == 2);
    }
    Model model;
    model.images = {R"({"uri":"data:image/png;base64,@@@@"})", R"({"bufferView":99})",
                    R"({"bufferView":1e300})"};
    model.materials = {kBaseOnly, R"({"emissiveTexture":{"index":1}})",
                       R"({"emissiveTexture":{"index":2}})"};
    const ImportResult result = imported(model.gltf());
    CY_CHECK_FALSE(result.has_errors());
    CY_CHECK(result.warning_count() == 3);
}

CY_TEST_CASE("gltf textures: numbers no buffer has are refused, not read") {
    // Each is an offset, a length or a count that overflows once it is added or multiplied.
    const std::string good = R"({"bufferView":1,"componentType":5126,"count":4,"type":"VEC2"})";
    const char* const accessors[] = {
        R"({"bufferView":1,"componentType":5126,"count":4611686018427387905,"type":"VEC2"})",
        R"({"bufferView":1,"byteOffset":-8,"componentType":5126,"count":4,"type":"VEC2"})",
        R"({"bufferView":1,"componentType":5126,"count":-1,"type":"VEC2"})",
        R"({"bufferView":-1,"componentType":5126,"count":4,"type":"VEC2"})"};
    Model model;
    model.materials = {R"({"name":"Oak"})"};
    const std::string uri = "data:application/octet-stream;base64," + base64(model.buffer());
    for (const char* bad : accessors) {
        std::string text = model.json(uri);
        text.replace(text.find(good), good.size(), bad);
        // Coordinates that cannot be read are coordinates the mesh has not.
        CY_CHECK(mesh_of(imported(Bytes(text.begin(), text.end()))).positions.size() == 4);
    }
    const std::string view = R"({"buffer":0,"byteOffset":48,"byteLength":32})";
    for (const char* bad : {R"({"buffer":0,"byteOffset":-32,"byteLength":32})",
                            R"({"buffer":0,"byteOffset":48,"byteLength":9223372036854775000})",
                            R"({"buffer":-1,"byteOffset":48,"byteLength":32})"}) {
        std::string text = model.json(uri);
        text.replace(text.find(view), view.size(), bad);
        CY_CHECK(mesh_of(imported(Bytes(text.begin(), text.end()))).positions.size() == 4);
    }
}

CY_TEST_CASE("gltf textures: a material without maps is written as it always was") {
    // 13 words and one empty link: version 2, which the engine wrote before there were four maps.
    StandardMaterial plain;
    plain.base_colour[1] = 0.25F;
    plain.double_sided = true;
    cy::Array<u8> bytes;
    CY_REQUIRE(write_cooked_material(plain, bytes).has_value());
    CY_CHECK(bytes.size() == 72);
    CY_CHECK(bytes[0] == 2);

    Model model;
    model.materials = {R"({"name":"Oak","pbrMetallicRoughness":{"baseColorFactor":[1,0.25,1,1]},)"
                       R"("doubleSided":true})"};
    const ImportResult result = imported(model.gltf());
    CY_CHECK(textures_in(result) == 0);
    const SubAsset* produced = find(result, "material/Oak");
    CY_REQUIRE(produced != nullptr);
    CY_REQUIRE(produced->payload.size() == 72);
    CY_CHECK(std::memcmp(produced->payload.data(), bytes.data(), 72) == 0);
}

CY_TEST_CASE("gltf textures: the record keeps every map, and refuses what is cut short") {
    StandardMaterial whole;
    whole.map(StandardMap::BaseColor).name = "texture/a";
    whole.map(StandardMap::BaseColor).wrap[1] = TextureWrap::Mirror;
    whole.map(StandardMap::Normal).texture = cy::AssetId(1, 2);
    whole.map(StandardMap::Emissive).texture = cy::AssetId(3, 4);
    whole.map(StandardMap::Emissive).wrap[0] = TextureWrap::Clamp;
    cy::Array<u8> bytes;
    CY_REQUIRE(write_cooked_material(whole, bytes).has_value());
    CY_CHECK(bytes[0] == 3);
    StandardMaterial back;
    CY_REQUIRE(read_cooked_material(bytes.span(), back).has_value());
    for (usize index = 0; index < kStandardMapCount; ++index) {
        CY_CHECK(back.maps[index].texture == whole.maps[index].texture);
        CY_CHECK(back.maps[index].name == whole.maps[index].name);
        CY_CHECK(back.maps[index].wrap[0] == whole.maps[index].wrap[0]);
        CY_CHECK(back.maps[index].wrap[1] == whole.maps[index].wrap[1]);
    }
    for (usize length = 0; length < bytes.size(); ++length) {
        StandardMaterial cut;
        CY_CHECK_FALSE(read_cooked_material({bytes.data(), length}, cut).has_value());
    }
    CY_REQUIRE(bytes.push_back(0).has_value());
    CY_CHECK_FALSE(read_cooked_material(bytes.span(), back).has_value());
}

// --- On disk -------------------------------------------------------------------------------------

namespace {

namespace files = std::filesystem;

/// A project with one model in it, and the pipeline over it.
class Project {
public:
    explicit Project(const char* name) : root_(std::string("cy_gltf_textures_") + name) {
        files::remove_all(root_);
        files::create_directories(root_ + "/project/models");
    }
    ~Project() { files::remove_all(root_); }
    Project(const Project&) = delete;
    Project& operator=(const Project&) = delete;

    [[nodiscard]] std::string path(const char* below) const { return root_ + "/" + below; }

    void write(const char* below, const Bytes& bytes) const {
        CY_REQUIRE(cy::assets::fs::write_atomic(path(below).c_str(), bytes.data(), bytes.size())
                       .has_value());
    }

    /// Import `models/panel.gltf`, as `cy_import_cli` does.
    [[nodiscard]] AssetImportOutcome import() const {
        ImporterRegistry importers;
        CY_REQUIRE(register_builtin_importers(importers).has_value());
        cy::assets::DerivedCache cache;
        cy::assets::DerivedCacheTiers tiers;
        const std::string kept = path("cache");
        tiers.local = kept.c_str();
        CY_REQUIRE(cache.configure(tiers).has_value());
        ImportPipeline pipeline(importers, cache);
        CY_REQUIRE(pipeline.set_project_root(path("project")).has_value());
        CY_REQUIRE(pipeline.set_output_directory(path("cooked")).has_value());
        const auto outcome = pipeline.import_file(
            cy::assets::VirtualPath::normalise("models/panel.gltf").value(), {});
        CY_REQUIRE(outcome.has_value());
        return outcome.value();
    }

    /// The id the import record gives a sub-asset, or nothing.
    [[nodiscard]] std::string id_of(const std::string& name) const {
        cy::Array<u8> bytes;
        CY_REQUIRE(
            cy::assets::fs::read_whole(path("project/models/panel.gltf.import").c_str(), bytes)
                .has_value());
        const std::string text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        const std::string key = "sub_asset.\"" + name + "\" = \"";
        const usize at = text.find(key);
        return at == std::string::npos ? "" : text.substr(at + key.size(), 32);
    }

    [[nodiscard]] Bytes cooked(const std::string& id) const {
        cy::Array<u8> bytes;
        CY_REQUIRE(
            cy::assets::fs::read_whole(path("cooked/").append(id + ".cyasset").c_str(), bytes)
                .has_value());
        return {bytes.begin(), bytes.end()};
    }

    [[nodiscard]] StandardMaterial oak() const {
        const Bytes bytes = cooked(id_of("material/Oak"));
        const auto payload = cy::assets::read_cooked_payload(bytes.data(), bytes.size(), true);
        CY_REQUIRE(payload.has_value());
        StandardMaterial material;
        CY_REQUIRE(read_cooked_material(*payload, material).has_value());
        return material;
    }

private:
    std::string root_;
};

std::string id_text(cy::AssetId id) {
    char text[cy::AssetId::kTextLength + 1] = {};
    (void)id.format(text);
    return text;
}

Model one_file() {
    Model model;
    model.materials = {kBaseOnly};
    model.images = {R"({"uri":"wood.png"})"};
    return model;
}

}  // namespace

CY_TEST_CASE("gltf textures: a changed image is noticed, and keeps its identity") {
    const Project project("changed");
    project.write("project/models/panel.gltf", one_file().gltf());
    project.write("project/models/wood.png", solid(200, 0, 0));
    CY_CHECK(project.import().errors == 0);
    const std::string id = project.id_of("texture/wood");
    CY_REQUIRE(id.size() == 32);
    CY_CHECK(id_text(project.oak().map(StandardMap::BaseColor).texture) == id);
    const Bytes before = project.cooked(id);

    CY_CHECK(project.import().cache == cy::assets::CacheOutcome::Hit);
    CY_CHECK(project.cooked(id) == before);

    project.write("project/models/wood.png", solid(0, 200, 0));
    const AssetImportOutcome again = project.import();
    CY_CHECK(again.cache != cy::assets::CacheOutcome::Hit);
    CY_CHECK(std::string_view(again.cache_reason).find("wood.png") != std::string::npos);
    CY_CHECK(project.id_of("texture/wood") == id);
    CY_CHECK(project.cooked(id) != before);
}

CY_TEST_CASE("gltf textures: an image put there later is taken up without being forced") {
    const Project project("later");
    project.write("project/models/panel.gltf", one_file().gltf());
    CY_CHECK(project.import().warnings == 1);
    CY_CHECK(id_text(project.oak().map(StandardMap::BaseColor).texture) ==
             project.id_of("texture/missing"));
    project.write("project/models/wood.png", solid(200, 0, 0));
    CY_CHECK(project.import().warnings == 0);
    CY_CHECK(id_text(project.oak().map(StandardMap::BaseColor).texture) ==
             project.id_of("texture/wood"));
    CY_CHECK(project.import().cache == cy::assets::CacheOutcome::Hit);
}

#ifndef _WIN32
CY_TEST_CASE("gltf textures: a link out of the project is not followed") {
    const Project project("link");
    project.write("secret.png", solid(1, 2, 3));
    project.write("project/models/panel.gltf", one_file().gltf());
    files::create_symlink("../../secret.png", project.path("project/models/wood.png"));
    CY_CHECK(project.import().warnings == 1);
    CY_CHECK(project.id_of("texture/wood").empty());

    // One that stays inside is an ordinary file.
    files::remove(project.path("project/models/wood.png"));
    project.write("project/shared.png", solid(1, 2, 3));
    files::create_symlink("../shared.png", project.path("project/models/wood.png"));
    CY_CHECK(project.import().warnings == 0);
    CY_CHECK(project.id_of("texture/wood").size() == 32);
}
#endif
