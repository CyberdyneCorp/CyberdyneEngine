// SPDX-License-Identifier: MIT
#include "terrain_ground.h"

#include "ground_images.h"
#include "ground_materials.h"
#include "shared_workers.h"

#include <cy/core/memory/array.h>
#include <cy/core/memory/hash.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <utility>

namespace cy::sample::editor_window {
namespace {

namespace layered = rendering::layered;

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
        release(layer);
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

void TerrainGround::release(LayerTextures& layer) noexcept {
    release(layer.colour);
    release(layer.normal);
    release(layer.data);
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

Expected<render::TextureHandle, Error> TerrainGround::upload(const Pixels& pixels) noexcept {
    render::TextureRecord record;
    record.name = Name::intern(pixels.name);
    record.format = pixels.format;
    record.usage_class = render::TextureUsageClass::Color;
    record.width = pixels.width;
    record.height = pixels.height;
    record.mip_levels = static_cast<u8>(pixels.mips);
    Expected<render::TextureHandle, Error> handle = server_->create_texture(record);
    if (!handle) {
        return handle;
    }
    const rendering::pipeline::TextureUpload sending{*handle, pixels.bytes};
    if (Status sent = textures_->upload(*server_, {&sending, 1}); !sent) {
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
    Expected<render::TextureHandle, Error> index_map = upload(
        {.name = "terrain layer indices", .bytes = indices.span(), .width = edge, .height = edge});
    if (!index_map) {
        return make_unexpected(index_map.error());
    }
    indices_ = *index_map;
    Expected<render::TextureHandle, Error> weight_map = upload(
        {.name = "terrain layer weights", .bytes = weights.span(), .width = edge, .height = edge});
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
    if (workers_ == nullptr) {
        Expected<std::shared_ptr<jobs::JobSystem>, Error> workers = shared_workers();
        if (!workers) {
            return make_unexpected(workers.error());
        }
        workers_ = std::move(*workers);
    }
    GroundImages images(*allocator_);
    const std::string& root =
        content_root_.empty() ? GroundMaterials::installed().root() : content_root_;
    const GroundRequest request{
        .path = grain ? root + kGrainImage : image,
        .grain = grain,
        .blocks = !uncompressed_ && layered::samples_layer_blocks(device_->capabilities())};
    Status read = load_ground_images(*allocator_, *workers_, request, images);
    if (!read && grain) {
        read = plain_ground_images(images);
    }
    if (!read) {
        return make_unexpected(read.error());
    }
    LayerTextures made;
    made.image = image;
    made.mean = images.mean;
    const struct {
        const char* name;
        const GroundPlane* plane;
        render::TextureHandle* to;
    } sending[3] = {{"terrain layer colour", &images.colour, &made.colour},
                    {"terrain layer normal", &images.normal, &made.normal},
                    {"terrain layer data", &images.data, &made.data}};
    u64 bytes = 0;
    for (const auto& [name, plane, to] : sending) {
        Expected<render::TextureHandle, Error> sent = upload(
            {name, plane->bytes.span(), plane->width, plane->height, plane->mips, plane->format});
        if (!sent) {
            release(made);
            return make_unexpected(sent.error());
        }
        *to = *sent;
        bytes += plane->bytes.size();
    }
    texture_bytes_ += bytes;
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
    layer.colour_slot = textures_->slot_of((*held)->colour);
    layer.normal_slot = textures_->slot_of((*held)->normal);
    layer.data_slot = textures_->slot_of((*held)->data);
    layer.tint = look.colour;
    if (look.colour_is_average) {
        const Vec3 mean = (*held)->mean;
        layer.tint = Vec3{look.colour.x / std::max(mean.x, 1.0e-4F),
                          look.colour.y / std::max(mean.y, 1.0e-4F),
                          look.colour.z / std::max(mean.z, 1.0e-4F)};
    }
    if (look.image.empty() && look.texture != rhi::kInvalidBindlessIndex) {
        layer.colour_slot = look.texture;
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
