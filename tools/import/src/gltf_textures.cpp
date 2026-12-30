// SPDX-License-Identifier: MIT
#include "gltf_textures.h"

#include <cy/import/block_encode.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>

#include "gltf_source.h"
#include "image_ops.h"

namespace cy::import {
namespace {

constexpr i64 kWrapClampToEdge = 33071;
constexpr i64 kWrapMirroredRepeat = 33648;

/// Extensions that change nothing a texture is drawn with, or that this importer reads.
constexpr std::string_view kReadExtensions[] = {"KHR_texture_transform"};

[[nodiscard]] TextureWrap wrap_of(i64 value) noexcept {
    if (value == kWrapClampToEdge) {
        return TextureWrap::Clamp;
    }
    return value == kWrapMirroredRepeat ? TextureWrap::Mirror : TextureWrap::Repeat;
}

/// A number of the document as the engine's float, inside what one can sensibly be.
[[nodiscard]] f32 bounded(const JsonDocument& json, JsonRef value, f32 fallback) noexcept {
    constexpr f64 kLargest = 1.0e6;
    return static_cast<f32>(
        std::clamp(json.number_or(value, static_cast<f64>(fallback)), -kLargest, kLargest));
}

/// `textures/wood.png` as `wood`, and nothing for a data URI.
[[nodiscard]] std::string_view stem_of(std::string_view uri) noexcept {
    if (uri.starts_with("data:")) {
        return {};
    }
    const usize folder = uri.find_last_of("/\\");
    const std::string_view file = folder == std::string_view::npos ? uri : uri.substr(folder + 1);
    return file.substr(0, file.rfind('.'));
}

/// What a diagnostic calls an image: its path, but not the whole of a data URI.
[[nodiscard]] std::string subject_of(std::string_view uri, std::string_view name, i32 index) {
    if (!uri.empty() && !uri.starts_with("data:")) {
        return std::string(uri);
    }
    return name.empty() ? "image " + std::to_string(index) : std::string(name);
}

/// The value of one channel at (`x`, `y`) of an image scaled to `width` by `height`, 0 to 255.
/// Bilinear, and around the edge as a tiling map is.
[[nodiscard]] f32 sample(const ImageData& image, u32 x, u32 y, u32 width, u32 height,
                         u32 channel) noexcept {
    const u32 lane = image.channels < 3 ? 0U : channel;
    const auto texel = [&](i64 column, i64 row) noexcept {
        const auto wide = static_cast<i64>(image.width);
        const auto high = static_cast<i64>(image.height);
        const i64 at = (((row + high) % high) * wide) + ((column + wide) % wide);
        return static_cast<f32>(image.pixels[(static_cast<usize>(at) * image.channels) + lane]);
    };
    if (image.width == width && image.height == height) {
        return texel(x, y);
    }
    const f32 u =
        (((static_cast<f32>(x) + 0.5F) * static_cast<f32>(image.width)) / static_cast<f32>(width)) -
        0.5F;
    const f32 v = (((static_cast<f32>(y) + 0.5F) * static_cast<f32>(image.height)) /
                   static_cast<f32>(height)) -
                  0.5F;
    const auto column = static_cast<i64>(std::floor(u));
    const auto row = static_cast<i64>(std::floor(v));
    const f32 across = u - std::floor(u);
    const f32 down = v - std::floor(v);
    const f32 top = (texel(column, row) * (1.0F - across)) + (texel(column + 1, row) * across);
    const f32 bottom =
        (texel(column, row + 1) * (1.0F - across)) + (texel(column + 1, row + 1) * across);
    return (top * (1.0F - down)) + (bottom * down);
}

[[nodiscard]] u8 to_texel(f32 value) noexcept {
    return static_cast<u8>(std::lround(std::clamp(value, 0.0F, 255.0F)));
}

[[nodiscard]] Expected<ImageData, Error> blank(u32 width, u32 height, u32 channels) noexcept {
    ImageData image;
    image.width = width;
    image.height = height;
    image.channels = channels;
    if (Status sized = image.pixels.resize(static_cast<usize>(width) * height * channels); !sized) {
        return make_unexpected(sized.error());
    }
    return image;
}

/// The colours of an image, with its alpha or without.
[[nodiscard]] Expected<ImageData, Error> with_channels(const ImageData& source,
                                                       u32 channels) noexcept {
    Expected<ImageData, Error> made = blank(source.width, source.height, channels);
    if (!made) {
        return made;
    }
    const usize texels = static_cast<usize>(source.width) * source.height;
    const bool grey = source.channels < 3;
    const bool has_alpha = source.channels == 2 || source.channels == 4;
    for (usize index = 0; index < texels; ++index) {
        const u8* from = source.pixels.data() + (index * source.channels);
        u8* to = made.value().pixels.data() + (index * channels);
        for (usize lane = 0; lane < 3; ++lane) {
            to[lane] = from[grey ? 0 : lane];
        }
        if (channels == 4) {
            to[3] = has_alpha ? from[source.channels - 1] : u8{255};
        }
    }
    return made;
}

/// A normal map with its slopes scaled as the material says, each texel a unit vector again.
void scale_normals(ImageData& image, f32 scale) noexcept {
    const usize texels = static_cast<usize>(image.width) * image.height;
    for (usize index = 0; index < texels; ++index) {
        u8* texel = image.pixels.data() + (index * image.channels);
        f32 lanes[3] = {};
        for (usize lane = 0; lane < 3; ++lane) {
            lanes[lane] = (static_cast<f32>(texel[lane]) / 127.5F) - 1.0F;
        }
        lanes[0] *= scale;
        lanes[1] *= scale;
        const f32 length =
            std::sqrt((lanes[0] * lanes[0]) + (lanes[1] * lanes[1]) + (lanes[2] * lanes[2]));
        if (length <= 0.0F) {
            continue;
        }
        for (usize lane = 0; lane < 3; ++lane) {
            texel[lane] = to_texel(((lanes[lane] / length) + 1.0F) * 127.5F);
        }
    }
}

/// Occlusion in red, roughness in green, metallic in blue. A map that is not there says 1.
[[nodiscard]] Expected<ImageData, Error> packed(const ImageData* surface,
                                                const ImageData* occlusion, f32 strength) noexcept {
    const u32 width = std::max(surface != nullptr ? surface->width : 1U,
                               occlusion != nullptr ? occlusion->width : 1U);
    const u32 height = std::max(surface != nullptr ? surface->height : 1U,
                                occlusion != nullptr ? occlusion->height : 1U);
    Expected<ImageData, Error> made = blank(width, height, 3);
    if (!made) {
        return made;
    }
    u8* to = made.value().pixels.data();
    for (u32 y = 0; y < height; ++y) {
        for (u32 x = 0; x < width; ++x, to += 3) {
            const f32 open =
                occlusion != nullptr ? sample(*occlusion, x, y, width, height, 0) : 255.0F;
            to[0] = to_texel(255.0F + (strength * (open - 255.0F)));
            to[1] = surface != nullptr ? to_texel(sample(*surface, x, y, width, height, 1)) : 255U;
            to[2] = surface != nullptr ? to_texel(sample(*surface, x, y, width, height, 2)) : 255U;
        }
    }
    return made;
}

[[nodiscard]] std::string key_of(const char* role, i32 image, i32 second, f32 amount) {
    char text[96] = {};
    (void)std::snprintf(text, sizeof(text), "%s %d %d %a", role, image, second,
                        static_cast<f64>(amount));
    return text;
}

}  // namespace

Vec2 GltfTransform::place(Vec2 uv) const noexcept {
    // Scaled, turned, then moved, which is the extension's own order.
    const f32 x = uv.x * scale[0];
    const f32 y = uv.y * scale[1];
    const f32 cosine = std::cos(rotation);
    const f32 sine = std::sin(rotation);
    return Vec2{(cosine * x) + (sine * y) + offset[0], (cosine * y) - (sine * x) + offset[1]};
}

GltfTransform GltfTextures::transform_of(usize material) const noexcept {
    return material < materials_.size() ? materials_[material].transform : GltfTransform{};
}

Status GltfTextures::report(const char* code, std::string_view detail,
                            std::string_view subject) noexcept {
    return out_->report(ImportSeverity::Warning, code, detail, subject);
}

Status GltfTextures::read() noexcept {
    images_.resize(json_->size(json_->member(json_->root(), "images")));
    const usize count = json_->size(json_->member(json_->root(), "materials"));
    materials_.resize(count);
    for (usize index = 0; index < count; ++index) {
        if (Status read = read_material(index); !read) {
            return read;
        }
    }
    return ok();
}

Status GltfTextures::read_material(usize index) noexcept {
    const JsonRef material = json_->at(json_->member(json_->root(), "materials"), index);
    std::string name(json_->string_or(json_->member(material, "name"), ""));
    if (name.empty()) {
        name = "material " + std::to_string(index);
    }
    GltfMaterialMaps& maps = materials_[index];
    const JsonRef surface = json_->member(material, "pbrMetallicRoughness");
    const JsonRef normal = json_->member(material, "normalTexture");
    const JsonRef occlusion = json_->member(material, "occlusionTexture");
    const std::pair<JsonRef, GltfMap*> named[] = {
        {json_->member(surface, "baseColorTexture"), &maps.base_color},
        {normal, &maps.normal},
        {json_->member(surface, "metallicRoughnessTexture"), &maps.metallic_roughness},
        {occlusion, &maps.occlusion},
        {json_->member(material, "emissiveTexture"), &maps.emissive}};
    for (const auto& [reference, map] : named) {
        if (Status read = read_map(reference, name, *map); !read) {
            return read;
        }
        any_ = any_ || map->present();
    }
    maps.normal.amount = bounded(*json_, json_->member(normal, "scale"), 1.0F);
    maps.occlusion.amount = bounded(*json_, json_->member(occlusion, "strength"), 1.0F);
    if (Status read = read_transmission(material, name, maps); !read) {
        return read;
    }
    if (Status said = report_extensions(material, name); !said) {
        return said;
    }
    return agree_on_transform(name, maps);
}

Status GltfTextures::read_transmission(JsonRef material, std::string_view name,
                                       GltfMaterialMaps& maps) noexcept {
    const JsonRef extension =
        json_->member(json_->member(material, "extensions"), kTransmissionExtension);
    const f32 factor = std::clamp(
        bounded(*json_, json_->member(extension, "transmissionFactor"), 0.0F), 0.0F, 1.0F);
    const JsonRef texture = json_->member(extension, "transmissionTexture");
    if (factor <= 0.0F) {
        return ok();
    }
    maps.transmission_factor = factor;
    if (texture == JsonDocument::kNone) {
        return ok();
    }
    // It is kept in the base colour's alpha, which is in use where the material has an alpha mode.
    if (json_->string_or(json_->member(material, "alphaMode"), "OPAQUE") != "OPAQUE") {
        return report("transmission-map-not-carried",
                      "a transmission map beside an alpha mode is left out: all of the material "
                      "lets through what its factor says",
                      name);
    }
    if (Status read = read_map(texture, name, maps.transmission); !read) {
        return read;
    }
    any_ = any_ || maps.transmission.present();
    return ok();
}

f32 GltfTextures::transmission_of(usize index) const noexcept {
    return materials_[index].transmission_factor;
}

Status GltfTextures::report_extensions(JsonRef material, std::string_view name) noexcept {
    const JsonRef extensions = json_->member(material, "extensions");
    std::string list;
    for (usize index = 0; index < json_->size(extensions); ++index) {
        const std::string_view key = json_->key_at(extensions, index);
        if (key != kEmissiveStrengthExtension && key != kTransmissionExtension) {
            list.append(list.empty() ? "" : ", ").append(key);
        }
    }
    if (list.empty()) {
        return ok();
    }
    return report("extension-not-carried", "material extensions with no counterpart here: " + list,
                  name);
}

Status GltfTextures::read_map(JsonRef reference, std::string_view material, GltfMap& map) noexcept {
    if (reference == JsonDocument::kNone) {
        return ok();
    }
    const JsonRef transform =
        json_->member(json_->member(reference, "extensions"), kReadExtensions[0]);
    const i64 set = json_->integer_or(json_->member(transform, "texCoord"),
                                      json_->integer_or(json_->member(reference, "texCoord"), 0));
    if (set != 0) {
        return report("uv-set-not-carried",
                      "a texture on a UV set above the first is left out: models are textured by "
                      "TEXCOORD_0, and the second set is the lightmap's",
                      material);
    }
    const i64 index = json_->integer_or(json_->member(reference, "index"), -1);
    const JsonRef textures = json_->member(json_->root(), "textures");
    const JsonRef texture =
        index < 0 ? JsonDocument::kNone : json_->at(textures, static_cast<usize>(index));
    const i64 source = json_->integer_or(json_->member(texture, "source"), -1);
    if (source < 0 || std::cmp_greater_equal(source, images_.size())) {
        return report("texture-without-image",
                      "a texture that names no PNG or JPEG image of this file is left out; an "
                      "extension's image format needs a fallback `source` beside it",
                      material);
    }
    map.image = static_cast<i32>(source);
    const JsonRef sampler =
        json_->at(json_->member(json_->root(), "samplers"),
                  static_cast<usize>(json_->integer_or(json_->member(texture, "sampler"), -1)));
    map.wrap[0] = wrap_of(json_->integer_or(json_->member(sampler, "wrapS"), 0));
    map.wrap[1] = wrap_of(json_->integer_or(json_->member(sampler, "wrapT"), 0));
    constexpr i64 kNearest = 9728;
    if (json_->integer_or(json_->member(sampler, "magFilter"), 0) == kNearest) {
        if (Status said = out_->report(ImportSeverity::Info, "filter-not-carried",
                                       "a texture asks for hard texels; every texture is drawn "
                                       "filtered",
                                       material);
            !said) {
            return said;
        }
    }
    const JsonRef offset = json_->member(transform, "offset");
    const JsonRef scale = json_->member(transform, "scale");
    for (usize lane = 0; lane < 2; ++lane) {
        map.transform.offset[lane] = bounded(*json_, json_->at(offset, lane), 0.0F);
        map.transform.scale[lane] = bounded(*json_, json_->at(scale, lane), 1.0F);
    }
    map.transform.rotation = bounded(*json_, json_->member(transform, "rotation"), 0.0F);
    return ok();
}

Status GltfTextures::agree_on_transform(std::string_view material,
                                        GltfMaterialMaps& maps) noexcept {
    const GltfMap* const all[] = {&maps.base_color, &maps.normal,   &maps.metallic_roughness,
                                  &maps.occlusion,  &maps.emissive, &maps.transmission};
    const auto* const first =
        std::ranges::find_if(all, [](const GltfMap* map) { return map->present(); });
    if (first == std::end(all)) {
        return ok();
    }
    maps.transform = (*first)->transform;
    const bool agree = std::ranges::all_of(all, [&](const GltfMap* map) {
        return !map->present() || map->transform == maps.transform;
    });
    if (!agree) {
        if (Status said = report("transform-not-carried",
                                 "the maps of a material are placed by different texture "
                                 "transforms; all are drawn with the first one's",
                                 material);
            !said) {
            return said;
        }
    }
    const GltfMap& surface = maps.metallic_roughness;
    if (surface.present() && maps.occlusion.present() &&
        !std::ranges::equal(surface.wrap, maps.occlusion.wrap)) {
        return report("wrap-not-carried",
                      "occlusion and metallic-roughness are one texture here, and theirs wrap "
                      "differently; both wrap as metallic-roughness does",
                      material);
    }
    return ok();
}

Status GltfTextures::refuse(const Error& error, std::string_view subject) noexcept {
    switch (error.code) {
        case ErrorCode::PermissionDenied:
            return report("texture-outside-project", error.message, subject);
        case ErrorCode::NotFound:
            return report("missing-texture",
                          "a texture this model references is not beside it. Put it there and "
                          "import again",
                          subject);
        default:
            return report("unreadable-texture", error.message, subject);
    }
}

Expected<ImageData, Error> GltfTextures::decode(JsonRef image, std::string_view uri) noexcept {
    std::vector<u8> held;
    Span<const u8> bytes;
    if (uri.empty()) {
        Expected<Span<const u8>, Error> view = gltf_buffer_view(
            *json_, *buffers_, json_->integer_or(json_->member(image, "bufferView"), -1));
        if (!view) {
            return make_unexpected(view.error());
        }
        bytes = view.value();
    } else {
        Expected<std::vector<u8>, Error> read = gltf_uri_bytes(*request_, uri);
        if (!read) {
            return make_unexpected(read.error());
        }
        held = std::move(read.value());
        bytes = Span<const u8>(held.data(), held.size());
    }
    // By what the bytes are and not by what they are called: exporters mislabel one as the other.
    constexpr u8 kPng[4] = {137, 80, 78, 71};
    if (bytes.size() >= 4 && std::memcmp(bytes.data(), kPng, sizeof(kPng)) == 0) {
        return decode_png(bytes);
    }
    if (bytes.size() >= 2 && bytes[0] == 0xFF && bytes[1] == 0xD8) {
        return decode_jpeg(bytes);
    }
    return fail(ErrorCode::Unsupported, "neither a PNG nor a JPEG");
}

Expected<const GltfTextures::Image*, Error> GltfTextures::image(i32 index) noexcept {
    Image& held = images_[static_cast<usize>(index)];
    if (held.state == ImageState::Read) {
        return &held;
    }
    if (held.state == ImageState::Refused) {
        return nullptr;
    }
    const JsonRef source =
        json_->at(json_->member(json_->root(), "images"), static_cast<usize>(index));
    const std::string_view uri = json_->string_or(json_->member(source, "uri"), "");
    const std::string_view name = json_->string_or(json_->member(source, "name"), "");
    held.name = name.empty() ? stem_of(uri) : name;
    Expected<ImageData, Error> pixels = decode(source, uri);
    if (!pixels) {
        held.state = ImageState::Refused;
        if (Status said = refuse(pixels.error(), subject_of(uri, name, index)); !said) {
            return make_unexpected(said.error());
        }
        return nullptr;
    }
    held.pixels = std::move(pixels.value());
    held.state = ImageState::Read;
    return &held;
}

Expected<std::string, Error> GltfTextures::add(const std::string& key, std::string_view name,
                                               i32 image, ImageData pixels, bool srgb,
                                               Alpha alpha) noexcept {
    TextureCook cook;
    cook.srgb = srgb;
    cook.preserve_alpha_coverage = alpha == Alpha::CutOut;
    cook.format = select_format(TextureUsage::Colour, alpha != Alpha::None,
                                platform_family_of(request_->variant.view()));
    if (!can_encode(cook.format) && pixels.channels != 4) {
        // What has no encoder is kept as RGBA8, whatever the source had.
        Expected<ImageData, Error> wide = with_channels(pixels, 4);
        if (!wide) {
            return make_unexpected(wide.error());
        }
        pixels = std::move(wide.value());
    }
    Array<u8> payload;
    if (Status cooked = cook_texture(std::move(pixels), cook, payload); !cooked) {
        return make_unexpected(cooked.error());
    }
    std::string stable = names_->unique("texture/", name, static_cast<usize>(std::max(image, 0)));
    if (Status added = out_->add(assets::AssetKind::Texture, stable, std::move(payload), false);
        !added) {
        return make_unexpected(added.error());
    }
    cooked_.emplace(key, stable);
    return stable;
}

/// A checker nobody takes for the model: what stands for a base colour that could not be read.
Expected<std::string, Error> GltfTextures::missing_texture() noexcept {
    constexpr const char* kKey = "missing";
    if (const auto found = cooked_.find(kKey); found != cooked_.end()) {
        return found->second;
    }
    constexpr u32 kEdge = 64;
    constexpr u32 kSquare = 8;
    Expected<ImageData, Error> checker = blank(kEdge, kEdge, 3);
    if (!checker) {
        return make_unexpected(checker.error());
    }
    for (u32 index = 0; index < kEdge * kEdge; ++index) {
        const bool lit = ((((index % kEdge) / kSquare) + ((index / kEdge) / kSquare)) % 2U) == 0;
        u8* texel = checker.value().pixels.data() + (static_cast<usize>(index) * 3U);
        texel[0] = lit ? 255U : 0U;
        texel[1] = 0;
        texel[2] = lit ? 255U : 0U;
    }
    return add(kKey, kKey, 0, std::move(checker.value()), true, Alpha::None);
}

Expected<std::string, Error> GltfTextures::colour_texture(const GltfMap& map,
                                                          Alpha alpha) noexcept {
    constexpr const char* kRoles[] = {"colour", "cut-out", "blend"};
    constexpr const char* kSuffixes[] = {"", "-cutout", "-blend"};
    const auto kind = static_cast<usize>(alpha);
    const std::string key = key_of(kRoles[kind], map.image, -1, 1.0F);
    if (const auto found = cooked_.find(key); found != cooked_.end()) {
        return found->second;
    }
    Expected<const Image*, Error> source = image(map.image);
    if (!source || source.value() == nullptr) {
        return source ? Expected<std::string, Error>(std::string{})
                      : make_unexpected(source.error());
    }
    Expected<ImageData, Error> pixels =
        with_channels(source.value()->pixels, alpha == Alpha::None ? 3U : 4U);
    if (!pixels) {
        return make_unexpected(pixels.error());
    }
    const std::string name =
        source.value()->name.empty() ? std::string{} : source.value()->name + kSuffixes[kind];
    return add(key, name, map.image, std::move(pixels.value()), true, alpha);
}

Expected<std::string, Error> GltfTextures::glass_texture(const GltfMap& colour,
                                                         const GltfMap& through) noexcept {
    const std::string key = key_of("glass", colour.image, through.image, 1.0F);
    if (const auto found = cooked_.find(key); found != cooked_.end()) {
        return found->second;
    }
    const Image* read[2] = {nullptr, nullptr};
    const GltfMap* const maps[2] = {&colour, &through};
    for (usize slot = 0; slot < 2; ++slot) {
        if (!maps[slot]->present()) {
            continue;
        }
        Expected<const Image*, Error> source = image(maps[slot]->image);
        if (!source) {
            return make_unexpected(source.error());
        }
        read[slot] = source.value();
    }
    if (read[1] == nullptr) {
        // The map is refused, and that is reported: the colour alone, and the factor everywhere.
        return colour.present() ? colour_texture(colour, Alpha::None)
                                : Expected<std::string, Error>(std::string{});
    }
    Expected<ImageData, Error> pixels =
        read[0] != nullptr ? with_channels(read[0]->pixels, 4)
                           : blank(read[1]->pixels.width, read[1]->pixels.height, 4);
    if (!pixels) {
        return make_unexpected(pixels.error());
    }
    ImageData& glass = pixels.value();
    u8* to = glass.pixels.data();
    for (u32 y = 0; y < glass.height; ++y) {
        for (u32 x = 0; x < glass.width; ++x, to += 4) {
            if (read[0] == nullptr) {
                std::fill_n(to, 3, u8{255});
            }
            to[3] = to_texel(sample(read[1]->pixels, x, y, glass.width, glass.height, 0));
        }
    }
    const std::string& base = read[0] != nullptr ? read[0]->name : read[1]->name;
    const std::string name = base.empty() ? std::string{} : base + "-glass";
    return add(key, name, std::max(colour.image, through.image), std::move(glass), true,
               Alpha::Blend);
}

Expected<std::string, Error> GltfTextures::normal_texture(const GltfMap& map) noexcept {
    const std::string key = key_of("normal", map.image, -1, map.amount);
    if (const auto found = cooked_.find(key); found != cooked_.end()) {
        return found->second;
    }
    Expected<const Image*, Error> source = image(map.image);
    if (!source || source.value() == nullptr) {
        return source ? Expected<std::string, Error>(std::string{})
                      : make_unexpected(source.error());
    }
    Expected<ImageData, Error> pixels = with_channels(source.value()->pixels, 3);
    if (!pixels) {
        return make_unexpected(pixels.error());
    }
    if (map.amount != 1.0F) {
        scale_normals(pixels.value(), map.amount);
    }
    const std::string name =
        source.value()->name.empty() ? std::string{} : source.value()->name + "-normal";
    return add(key, name, map.image, std::move(pixels.value()), false, Alpha::None);
}

Expected<std::string, Error> GltfTextures::packed_texture(const GltfMap& surface,
                                                          const GltfMap& occlusion) noexcept {
    const std::string key = key_of("orm", surface.image, occlusion.image, occlusion.amount);
    if (const auto found = cooked_.find(key); found != cooked_.end()) {
        return found->second;
    }
    const Image* read[2] = {nullptr, nullptr};
    const GltfMap* const maps[2] = {&surface, &occlusion};
    for (usize slot = 0; slot < 2; ++slot) {
        if (!maps[slot]->present()) {
            continue;
        }
        Expected<const Image*, Error> source = image(maps[slot]->image);
        if (!source) {
            return make_unexpected(source.error());
        }
        read[slot] = source.value();
    }
    const Image* const named = read[0] != nullptr ? read[0] : read[1];
    if (named == nullptr) {
        return std::string{};
    }
    Expected<ImageData, Error> pixels =
        packed(read[0] != nullptr ? &read[0]->pixels : nullptr,
               read[1] != nullptr ? &read[1]->pixels : nullptr, occlusion.amount);
    if (!pixels) {
        return make_unexpected(pixels.error());
    }
    const std::string name = named->name.empty() ? std::string{} : named->name + "-orm";
    return add(key, name, std::max(surface.image, occlusion.image), std::move(pixels.value()),
               false, Alpha::None);
}

Status GltfTextures::link(usize index, StandardMaterial& record) noexcept {
    const GltfMaterialMaps& maps = materials_[index];
    const auto place = [&record](StandardMap map, const GltfMap& from,
                                 Expected<std::string, Error> texture) noexcept {
        if (!texture) {
            return Status(make_unexpected(texture.error()));
        }
        StandardMapLink& link = record.maps[static_cast<usize>(map)];
        link.name = std::move(texture.value());
        if (!link.name.empty()) {
            link.wrap[0] = from.wrap[0];
            link.wrap[1] = from.wrap[1];
        }
        return ok();
    };
    Status linked = ok();
    if (maps.transmission.present()) {
        const GltfMap& from = maps.base_color.present() ? maps.base_color : maps.transmission;
        linked =
            place(StandardMap::BaseColor, from, glass_texture(maps.base_color, maps.transmission));
    } else if (maps.base_color.present()) {
        constexpr Alpha kKept[] = {Alpha::None, Alpha::CutOut, Alpha::Blend};
        Expected<std::string, Error> texture =
            colour_texture(maps.base_color, kKept[record.alpha_mode]);
        if (texture && texture.value().empty()) {
            texture = missing_texture();
        }
        linked = place(StandardMap::BaseColor, maps.base_color, std::move(texture));
    }
    if (linked && maps.normal.present()) {
        linked = place(StandardMap::Normal, maps.normal, normal_texture(maps.normal));
    }
    if (linked && (maps.metallic_roughness.present() || maps.occlusion.present())) {
        const GltfMap& from =
            maps.metallic_roughness.present() ? maps.metallic_roughness : maps.occlusion;
        linked = place(StandardMap::OcclusionRoughnessMetallic, from,
                       packed_texture(maps.metallic_roughness, maps.occlusion));
    }
    if (linked && maps.emissive.present()) {
        linked =
            place(StandardMap::Emissive, maps.emissive, colour_texture(maps.emissive, Alpha::None));
    }
    // An image is decoded again for the next material that uses it otherwise: a model's images
    // together are more memory than any one of its materials needs.
    for (Image& held : images_) {
        if (held.state == ImageState::Read) {
            held.pixels.pixels = Array<u8>();
            held.state = ImageState::Unread;
        }
    }
    return linked;
}

}  // namespace cy::import
