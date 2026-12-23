// SPDX-License-Identifier: MIT
#include "terrain_ground.h"

#include "ground_materials.h"

#include <cy/core/assets/file.h>
#include <cy/core/memory/array.h>
#include <cy/core/memory/hash.h>
#include <cy/import/image_codecs.h>
#include <cy/import/texture.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <string_view>

namespace cy::sample::editor_window {
namespace {

namespace layered = rendering::layered;

constexpr std::string_view kAlbedoSuffix = "_albedo.png";
/// The relief of a layer that is only a colour: this content set's, its brightness as a grain.
constexpr const char* kGrainImage = "/content/beauty/textures/gravel_albedo.png";
/// How much of the grain's brightness a plain colour takes. All of it hides the colour.
constexpr f32 kGrainContrast = 0.5F;
/// The grain is stored at half brightness, which leaves its highlights room; the tint doubles it.
constexpr f32 kGrainScale = 0.5F;

[[nodiscard]] f32 to_linear(f32 encoded) noexcept {
    return encoded <= 0.04045F ? encoded / 12.92F : std::pow((encoded + 0.055F) / 1.055F, 2.4F);
}

[[nodiscard]] u8 to_srgb_byte(f32 linear) noexcept {
    const f32 value = std::clamp(linear, 0.0F, 1.0F);
    const f32 encoded =
        value <= 0.0031308F ? value * 12.92F : (1.055F * std::pow(value, 1.0F / 2.4F)) - 0.055F;
    return static_cast<u8>(std::lround(encoded * 255.0F));
}

[[nodiscard]] Vec3 from_srgb(u8 red, u8 green, u8 blue) noexcept {
    return Vec3{to_linear(static_cast<f32>(red) / 255.0F),
                to_linear(static_cast<f32>(green) / 255.0F),
                to_linear(static_cast<f32>(blue) / 255.0F)};
}

[[nodiscard]] Expected<import::ImageData, Error> read_image(Allocator& allocator,
                                                            const std::string& path) noexcept {
    Array<u8> bytes(allocator);
    if (Status read = assets::fs::read_whole(path.c_str(), bytes); !read) {
        return make_unexpected(read.error());
    }
    return import::decode_png(bytes.span());
}

[[nodiscard]] f32 luminance(const u8* rgb) noexcept {
    const Vec3 linear = from_srgb(rgb[0], rgb[1], rgb[2]);
    return (0.2126F * linear.x) + (0.7152F * linear.y) + (0.0722F * linear.z);
}

/// The mean of an RGBA image's colour, linear.
[[nodiscard]] Vec3 mean_colour(Span<const u8> rgba) noexcept {
    f64 totals[3] = {};
    for (usize at = 0; at < rgba.size(); at += 4U) {
        const Vec3 linear = from_srgb(rgba[at], rgba[at + 1U], rgba[at + 2U]);
        totals[0] += static_cast<f64>(linear.x);
        totals[1] += static_cast<f64>(linear.y);
        totals[2] += static_cast<f64>(linear.z);
    }
    const usize count = rgba.size() / 4U;
    const f64 texels = std::max(static_cast<f64>(count), 1.0);
    return Vec3{static_cast<f32>(totals[0] / texels), static_cast<f32>(totals[1] / texels),
                static_cast<f32>(totals[2] / texels)};
}

/// Replace a colour image with its brightness about its own mean, for a tint to colour.
void make_grain(Span<u8> rgba) noexcept {
    const usize texels = rgba.size() / 4U;
    f64 total = 0.0;
    for (usize at = 0; at < rgba.size(); at += 4U) {
        total += static_cast<f64>(luminance(&rgba[at]));
    }
    const auto mean = static_cast<f32>(total / static_cast<f64>(texels));
    for (usize at = 0; at < rgba.size(); at += 4U) {
        const f32 relative = luminance(&rgba[at]) / std::max(mean, 1.0e-4F);
        const u8 grain = to_srgb_byte(kGrainScale * (1.0F + (kGrainContrast * (relative - 1.0F))));
        rgba[at] = grain;
        rgba[at + 1U] = grain;
        rgba[at + 2U] = grain;
    }
}

/// A layer's texels before their mips: sRGB colour with height, and normal, roughness, occlusion.
struct LayerTexels {
    explicit LayerTexels(Allocator& allocator) noexcept
        : colour_height(allocator), surface(allocator) {}
    u32 width = 0;
    u32 height = 0;
    Array<u8> colour_height;
    Array<u8> surface;
};

/// One flat texel: what a colour is drawn with where the grain's files are not on this machine.
[[nodiscard]] Status flat_texels(LayerTexels& out) noexcept {
    const u8 half = to_srgb_byte(kGrainScale);
    const u8 colour[4] = {half, half, half, 128};
    const u8 surface[4] = {128, 128, 230, 255};
    out.width = 1;
    out.height = 1;
    Status made = out.colour_height.append(Span<const u8>(colour));
    return made ? out.surface.append(Span<const u8>(surface)) : made;
}

[[nodiscard]] bool companion(const import::ImageData& image, const LayerTexels& texels,
                             u32 channels) noexcept {
    return image.width == texels.width && image.height == texels.height &&
           image.channels >= channels;
}

/// Read an image set. The colour has to be there; without its companions of the same size the layer
/// is flat, rough and unoccluded.
[[nodiscard]] Status read_texels(Allocator& allocator, const std::string& path,
                                 LayerTexels& out) noexcept {
    Expected<import::ImageData, Error> colour = read_image(allocator, path);
    if (!colour) {
        return make_unexpected(colour.error());
    }
    if (colour->channels < 3U) {
        return fail(ErrorCode::Unsupported, "a terrain layer's image has no colour");
    }
    out.width = colour->width;
    out.height = colour->height;
    // A name without the suffix has no companions: an empty path reads nothing.
    const bool in_set = path.ends_with(kAlbedoSuffix);
    const std::string stem = in_set ? path.substr(0, path.size() - kAlbedoSuffix.size()) : path;
    const Expected<import::ImageData, Error> normal =
        read_image(allocator, in_set ? stem + "_normal.png" : std::string());
    const Expected<import::ImageData, Error> data =
        read_image(allocator, in_set ? stem + "_data.png" : std::string());
    const bool has_normal = normal.has_value() && companion(*normal, out, 3U);
    const bool has_data = data.has_value() && companion(*data, out, 4U);
    const usize texels = static_cast<usize>(out.width) * out.height;
    for (usize texel = 0; texel < texels; ++texel) {
        const u8* c = colour->pixels.data() + (texel * colour->channels);
        const u8* n = has_normal ? normal->pixels.data() + (texel * normal->channels) : nullptr;
        const u8* d = has_data ? data->pixels.data() + (texel * data->channels) : nullptr;
        // The cavity is the nearest thing to a height these sets record, as the RTS cook has it.
        const u8 height = d != nullptr ? d[3] : u8{128};
        const u8 pixel[4] = {c[0], c[1], c[2], height};
        const u8 surface[4] = {n != nullptr ? n[0] : u8{128}, n != nullptr ? n[1] : u8{128},
                               d != nullptr ? d[0] : u8{230}, d != nullptr ? d[1] : u8{255}};
        Status kept = out.colour_height.append(Span<const u8>(pixel));
        kept = kept ? out.surface.append(Span<const u8>(surface)) : kept;
        if (!kept) {
            return kept;
        }
    }
    return ok();
}

[[nodiscard]] u64 hash_look(u64 seed, const GroundLook& look) noexcept {
    const f32 colour[3] = {look.colour.x, look.colour.y, look.colour.z};
    seed = hash_combine(seed, hash_bytes(colour, sizeof(colour)));
    seed = hash_combine(seed, hash_bytes(look.image.data(), look.image.size()));
    seed = hash_combine(seed, hash_bytes(&look.metres, sizeof(look.metres)));
    seed = hash_combine(seed, (look.keeps_pattern ? 1U : 0U) | (look.colour_is_average ? 2U : 0U));
    return hash_combine(seed, hash_bytes(&look.texture, sizeof(look.texture)));
}

}  // namespace

Vec3 unassigned_layer_colour(u32 order) noexcept {
    // LAYER_TINTS in editor/crates/cy-editor-shell/src/panels/terrain_ground.rs.
    const Vec3 tints[] = {from_srgb(58, 157, 143), from_srgb(139, 127, 209),
                          from_srgb(192, 105, 78), from_srgb(127, 163, 90)};
    return tints[order % std::size(tints)];
}

Vec3 base_layer_colour() noexcept {
    return Vec3{0.42F, 0.42F, 0.42F};
}

TerrainGround::TerrainGround(Allocator& allocator, rhi::Device& device,
                             render::RenderServer& server,
                             rendering::pipeline::MaterialTextureTable& textures,
                             const rendering::pipeline::FramePipelines& pipelines,
                             u32 slot_limit) noexcept
    : allocator_(&allocator),
      device_(&device),
      server_(&server),
      textures_(&textures),
      pipelines_(&pipelines),
      slot_limit_(slot_limit) {}

TerrainGround::~TerrainGround() {
    release(indices_);
    release(weights_);
    for (LayerTextures& layer : layer_textures_) {
        release(layer.colour_height);
        release(layer.surface);
    }
    ground_.destroy();
}

void TerrainGround::release(render::TextureHandle& texture) noexcept {
    if (!texture.is_null()) {
        (void)textures_->release(*server_, texture);
        server_->destroy_texture(texture);
    }
    texture = {};
}

void TerrainGround::set_tier(layered::GroundTier tier) noexcept {
    wanted_ = tier;
}

void TerrainGround::refuse(const char* reason) noexcept {
    drawn_ = {layered::GroundTier::Baked, reason};
    built_from_ = 0;
    signature_ = 0;
    if (reason != nullptr && reason != reported_) {
        std::fprintf(stderr, "editor terrain: drawn without its layers: %s\n", reason);
    }
    reported_ = reason;
}

Expected<render::TextureHandle, Error> TerrainGround::upload(const char* name, Span<const u8> rgba,
                                                             u32 edge_x, u32 edge_y, bool srgb,
                                                             bool mips) noexcept {
    import::ImageData image;
    image.width = edge_x;
    image.height = edge_y;
    image.channels = 4;
    if (Status copied = image.pixels.append(rgba); !copied) {
        return make_unexpected(copied.error());
    }
    Array<u8> chain(*allocator_);
    u32 levels = 1;
    if (mips) {
        Expected<u32, Error> made = import::generate_mips(image, srgb, false, chain);
        if (!made) {
            return make_unexpected(made.error());
        }
        levels = *made;
    }
    render::TextureRecord record;
    record.name = Name::intern(name);
    record.format = srgb ? render::TextureFormat::Rgba8Srgb : render::TextureFormat::Rgba8Unorm;
    record.usage_class = render::TextureUsageClass::Color;
    record.width = edge_x;
    record.height = edge_y;
    record.mip_levels = static_cast<u8>(levels);
    Expected<render::TextureHandle, Error> handle = server_->create_texture(record);
    if (!handle) {
        return handle;
    }
    const rendering::pipeline::TextureUpload pixels{*handle, mips ? chain.span() : rgba};
    if (Status sent = textures_->upload(*server_, {&pixels, 1}); !sent) {
        server_->destroy_texture(*handle);
        return make_unexpected(sent.error());
    }
    // The frame binds its own targets from `slot_limit_` up, and refuses a material there.
    if (textures_->slot_of(*handle) >= slot_limit_) {
        render::TextureHandle refused = *handle;
        release(refused);
        return make_unexpected(
            Error{ErrorCode::OutOfRange, "the frame's texture table has no room for the layers"});
    }
    return handle;
}

Status TerrainGround::set_region(const terrain::RegionSnapshot& snapshot, f32 metres) noexcept {
    const u32 edge = snapshot.edge - 1U;
    Array<u8> indices(*allocator_);
    Array<u8> weights(*allocator_);
    for (const terrain::MaterialTexel& texel : snapshot.texels.span()) {
        Status kept = indices.append({texel.layer, terrain::kMaxTexelLayers});
        kept = kept ? weights.append({texel.weight, terrain::kMaxTexelLayers}) : kept;
        if (!kept) {
            return kept;
        }
    }
    (void)device_->wait_idle();
    release(indices_);
    release(weights_);
    metres_ = metres;
    map_edge_ = 0;
    ++map_generation_;
    Expected<render::TextureHandle, Error> index_map =
        upload("terrain layer indices", indices.span(), edge, edge, false, false);
    if (!index_map) {
        return make_unexpected(index_map.error());
    }
    indices_ = *index_map;
    Expected<render::TextureHandle, Error> weight_map =
        upload("terrain layer weights", weights.span(), edge, edge, false, false);
    if (!weight_map) {
        return make_unexpected(weight_map.error());
    }
    weights_ = *weight_map;
    map_edge_ = edge;
    return ok();
}

Expected<const TerrainGround::LayerTextures*, Error> TerrainGround::textures_of(
    const std::string& image, bool grain) noexcept {
    const auto known = std::ranges::find_if(
        layer_textures_, [&](const LayerTextures& held) { return held.image == image; });
    if (known != layer_textures_.end()) {
        return &*known;
    }
    LayerTexels texels(*allocator_);
    Status read = read_texels(
        *allocator_, grain ? GroundMaterials::installed().root() + kGrainImage : image, texels);
    if (read && grain) {
        make_grain(Span<u8>(texels.colour_height.data(), texels.colour_height.size()));
    } else if (grain) {
        texels.colour_height.clear();
        texels.surface.clear();
        read = flat_texels(texels);
    }
    if (!read) {
        return make_unexpected(read.error());
    }
    LayerTextures made;
    made.image = image;
    made.mean = mean_colour(texels.colour_height.span());
    Expected<render::TextureHandle, Error> colour =
        upload("terrain layer colour", texels.colour_height.span(), texels.width, texels.height,
               true, true);
    if (!colour) {
        return make_unexpected(colour.error());
    }
    made.colour_height = *colour;
    Expected<render::TextureHandle, Error> surface = upload(
        "terrain layer surface", texels.surface.span(), texels.width, texels.height, false, true);
    if (!surface) {
        release(made.colour_height);
        return make_unexpected(surface.error());
    }
    made.surface = *surface;
    layer_textures_.push_back(std::move(made));
    ++texture_uploads_;
    return &layer_textures_.back();
}

Expected<layered::SurfaceLayer, Error> TerrainGround::layer_of(const GroundLook& look) noexcept {
    // The grain is kept under the empty name, which no layer's image has.
    Expected<const LayerTextures*, Error> held = textures_of(look.image, look.image.empty());
    if (!held) {
        return make_unexpected(held.error());
    }
    layered::SurfaceLayer layer;
    layer.metres = look.metres;
    layer.flags = look.keeps_pattern ? layered::kLayerKeepsPattern : 0U;
    layer.colour_height_slot = textures_->slot_of((*held)->colour_height);
    layer.normal_roughness_slot = textures_->slot_of((*held)->surface);
    layer.tint = look.colour;
    if (look.colour_is_average) {
        const Vec3 mean = (*held)->mean;
        layer.tint = Vec3{look.colour.x / std::max(mean.x, 1.0e-4F),
                          look.colour.y / std::max(mean.y, 1.0e-4F),
                          look.colour.z / std::max(mean.z, 1.0e-4F)};
    }
    if (look.image.empty() && look.texture != rhi::kInvalidBindlessIndex) {
        layer.colour_height_slot = look.texture;
    } else if (look.image.empty()) {
        layer.tint = look.colour * (1.0F / kGrainScale);
    }
    return layer;
}

void TerrainGround::report_image(const std::string& image, const char* why) noexcept {
    if (std::ranges::find(reported_images_, image) != reported_images_.end()) {
        return;
    }
    std::fprintf(stderr, "editor terrain layer '%s': %s\n", image.c_str(), why);
    reported_images_.push_back(image);
}

Status TerrainGround::build(Span<const GroundLook> looks) noexcept {
    layered::SurfaceLayer layers[layered::kMaxRegionLayers];
    const usize count = std::min<usize>(looks.size(), layered::kMaxRegionLayers);
    for (usize index = 0; index < count; ++index) {
        Expected<layered::SurfaceLayer, Error> layer = layer_of(looks[index]);
        if (!layer && !looks[index].image.empty()) {
            // A file that is missing or is not an image costs that layer its texture, not the
            // ground its layers.
            report_image(looks[index].image, layer.error().message);
            GroundLook plain;
            plain.colour = index == 0 ? base_layer_colour()
                                      : unassigned_layer_colour(static_cast<u32>(index) - 1U);
            layer = layer_of(plain);
        }
        if (!layer) {
            return make_unexpected(layer.error());
        }
        layers[index] = *layer;
    }
    layered::SurfaceRegion region;
    region.index_slot = textures_->slot_of(indices_);
    region.weight_slot = textures_->slot_of(weights_);
    region.map_edge = map_edge_;
    region.metres = metres_;
    region.features = layered::ground_tier_features(wanted_);
    Array<u32> table(*allocator_);
    if (Status packed = layered::pack_layer_table(region, {layers, count}, table); !packed) {
        return packed;
    }
    return ground_.ready() ? ground_.set_table(table.span())
                           : ground_.create(*device_, *pipelines_, table.span());
}

bool TerrainGround::set_layers(Span<const GroundLook> looks) noexcept {
    if (device_->capabilities().backend() != rhi::BackendKind::Vulkan) {
        refuse("the layered ground has only run on Vulkan");
        return false;
    }
    const layered::GroundChoice choice = layered::choose_ground(
        wanted_, 0, slot_limit_, device_->capabilities().limits().max_bound_descriptor_sets);
    if (choice.tier == layered::GroundTier::Baked) {
        refuse(choice.reason);
        return false;
    }
    if (map_edge_ == 0) {
        refuse("its layer map is not on the device");
        return false;
    }
    u64 from = hash_combine(map_generation_, static_cast<u64>(wanted_) + 1U);
    for (const GroundLook& look : looks) {
        from = hash_look(from, look);
    }
    if (from == built_from_) {
        return true;
    }
    (void)device_->wait_idle();
    if (Status built = build(looks); !built) {
        refuse(built.error().message);
        return false;
    }
    drawn_ = choice;
    reported_ = nullptr;
    built_from_ = from;
    signature_ = from;
    return true;
}

}  // namespace cy::sample::editor_window
