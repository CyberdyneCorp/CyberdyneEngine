// SPDX-License-Identifier: MIT
// integration.rts_map — the RTS test map of samples/13-rts-api: its source cooks, its package loads
// through the asset system, and what loads is the map the source describes.
//
//   the cook is a pure function   two cooks of tests/small_map/small.cymap, which has every kind of
//                                 statement and layer, write byte-identical packages, and one loads
//                                 back to the content it was cooked from, digest for digest; and a
//                                 cook of content/rts/frontier.cymap here is what the build's own
//                                 process cooked, all but the parts its smaller images change
//   the build's package           the package the build cooked (`cy_rts_map_cook`) mounts, every
//                                 asset is served by id by `AssetSystem`, and it holds a map: the
//                                 level square flat at zero, hills and a lake round it, painted
//                                 layers, roads, buildings standing on the ground, resources,
//                                 a forest kept off the level and the roads, the skinned worker
//   the fog covers the map        the fog of war's grid a run on the map builds covers the cooked
//                                 terrain and the level, and a unit of another side far from
//                                 blue's sight, or off the grid, is not drawn
//   the battle's ground           ABI 1.16's battle stands on the company's field where the map
//                                 places it, and its minimap covers the map's whole terrain
//   the topographic minimap       baked from the cooked heights, every contour line on a texel the
//                                 interval's level crosses and none elsewhere, the lake drawn as
//                                 water and its shore lined, roads laid; and through blue's fog of
//                                 war, the ground a worker sees drawn as baked, what it saw grey,
//                                 and the rest black
//                                 (docs/design/images/rts-topographic-minimap.png is the bake)
//   the ground's layers           a road's dirt, rock on steep ground and sand at the shore lead
//   the
//                                 layer map where the terrain puts them, and the mean colour of
//                                 each layer's ground, evaluated from the layers, is the bake's;
//                                 a fifth layer at a point is reported with its place; every
//                                 layer's normals slope the way its height does, and a layer's
//                                 photographed art keeps its hues and leaves the bake alone
//   refusals                      a damaged payload, an asset loaded as the wrong kind, a newer
//                                 format, a truncated payload and a malformed source each fail and
//                                 say why
//
// The albedo of the cooks this test runs itself is 256 texels a side and its layers 64: the
// claims are about the cook's determinism and the package's round trip, which the size of one
// texture does not change.

#include <cy/core/assets/cooked.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <cy/rendering/fog_of_war/visibility_field.h>
#include <cy/rendering/layered_surface/layered_surface.h>

#include "battle.h"
#include "fog_grid.h"
#include "golden.h"
#include "map_blocks.h"
#include "map_cook.h"
#include "map_layers.h"
#include "map_load.h"
#include "map_meshes.h"
#include "map_minimap.h"
#include "map_source.h"

namespace {

using namespace sample::rts::map;
namespace layered = cy::rendering::layered;

[[nodiscard]] std::vector<u8> file_bytes(const std::string& path) {
    std::vector<u8> out;
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return out;
    }
    bool read = std::fseek(file, 0, SEEK_END) == 0;
    const long size = read ? std::ftell(file) : -1L;
    read = read && size >= 0 && std::fseek(file, 0, SEEK_SET) == 0;
    if (read) {
        out.resize(static_cast<std::size_t>(size));
        if (!out.empty() && std::fread(out.data(), 1, out.size(), file) != out.size()) {
            out.clear();
        }
    }
    (void)std::fclose(file);
    return out;
}

[[nodiscard]] std::string binary(const char* name) {
    return std::string(CY_TEST_BINARY_DIR) + "/" + name;
}

[[nodiscard]] std::string refusal(const cy::Status& status) {
    return status.has_value() ? std::string{} : std::string(status.error().message);
}

[[nodiscard]] std::string read_text(const std::string& path) {
    const std::vector<u8> bytes = file_bytes(path);
    return {bytes.begin(), bytes.end()};
}

/// A cook of `source` with a 256-texel albedo and 64-texel layers.
[[nodiscard]] CookRequest quick_cook(const std::string& source, const char* package) {
    CookRequest request;
    request.source = source;
    request.content_root = CY_RTS_MAP_CONTENT_ROOT;
    request.package = package == nullptr ? std::string{} : binary(package);
    request.albedo_edge = 256;
    request.layer_map_edge = 64;
    request.layer_texture_edge = 64;
    return request;
}

/// The cook, its refusal printed.
[[nodiscard]] bool cooks(const CookRequest& request, MapContent& out) {
    CookReport report;
    std::string detail;
    const cy::Status cooked = cook_map(request, out, report, detail);
    if (!cooked.has_value()) {
        std::fprintf(stderr, "%s (%s)\n", refusal(cooked).c_str(), detail.c_str());
    }
    return cooked.has_value();
}

/// The cooked bytes of one asset, wrapped as the cook wraps them, from a payload.
[[nodiscard]] std::vector<u8> wrap(cy::assets::AssetKind kind, const std::vector<u8>& payload) {
    cy::Array<u8> cooked(cy::system_allocator(cy::MemoryDomain::Assets));
    const cy::Status wrapped = cy::assets::write_cooked_asset(
        kind, cy::assets::VariantKey{}, cy::Span<const u8>(payload.data(), payload.size()), cooked);
    CY_REQUIRE(wrapped.has_value());
    return {cooked.begin(), cooked.end()};
}

}  // namespace

CY_TEST_CASE("samples/13-rts-api map: two cooks of a source are byte-identical and load back") {
    // A small map with every kind of statement and layer in it. The next case has the real one.
    MapContent first;
    MapContent second;
    CY_REQUIRE(cooks(quick_cook(CY_RTS_SMALL_MAP_SOURCE, "rts-map-a.cypak"), first));
    CY_REQUIRE(cooks(quick_cook(CY_RTS_SMALL_MAP_SOURCE, "rts-map-b.cypak"), second));
    const std::vector<u8> a = file_bytes(binary("rts-map-a.cypak"));
    const std::vector<u8> b = file_bytes(binary("rts-map-b.cypak"));
    CY_REQUIRE(a.size() > static_cast<std::size_t>(100000U));
    CY_CHECK(a == b);
    CY_CHECK_EQ(content_digest(first), content_digest(second));
    CY_CHECK_GT(first.foliage.plants.size(), static_cast<std::size_t>(10U));
    CY_CHECK_EQ(first.layers.layers.size(), static_cast<std::size_t>(4U));

    MapContent loaded;
    LoadReport load;
    std::string detail;
    const cy::Status read = load_map(cy::system_allocator(cy::MemoryDomain::Assets),
                                     binary("rts-map-a.cypak"), loaded, load, detail);
    if (!read.has_value()) {
        std::fprintf(stderr, "%s (%s)\n", refusal(read).c_str(), detail.c_str());
    }
    CY_REQUIRE(read.has_value());
    CY_CHECK_EQ(load.assets, 10U + static_cast<u32>(first.layout.textures.size() +
                                                    first.layers.textures.size()));
    CY_CHECK_EQ(load.digest, content_digest(first));
}

CY_TEST_CASE("samples/13-rts-api map: a second cook of the map is what the build's package holds") {
    // Cooked in this process, against what another process cooked. How a layer or a rock looks is
    // taken out of the source, its photographs and its images: only their textures and the albedo
    // read that, and those are left out of the comparison. The small map's cooks answer for them.
    std::istringstream text(read_text(CY_RTS_MAP_SOURCE));
    std::string plain;
    for (std::string line; std::getline(text, line);) {
        if (line.starts_with("art ")) {
            continue;
        }
        if (line.starts_with("texture rocks ")) {
            line = "texture rocks";
            for (const char* image : {"albedo", "normal", "data"}) {
                line.append(" samples/13-rts-api/tests/small_map/turf_").append(image) += ".png";
            }
        }
        for (const std::string image : {" stone ", " gravel "}) {
            const std::size_t at = line.starts_with("layer ") ? line.rfind(image) : line.npos;
            if (at != line.npos && at > line.find('.')) {
                line.replace(at, image.size(), " noise ");
            }
        }
        plain += line + "\n";
    }
    const std::string source = binary("frontier-plain.cymap");
    std::FILE* file = std::fopen(source.c_str(), "wb");
    CY_REQUIRE(file != nullptr);
    const bool written = std::fwrite(plain.data(), 1, plain.size(), file) == plain.size();
    const bool closed = std::fclose(file) == 0;
    CY_REQUIRE(written);
    CY_REQUIRE(closed);

    MapContent cooked;
    CookRequest request = quick_cook(source, nullptr);
    request.albedo_edge = 16;
    request.layer_map_edge = 16;
    request.layer_texture_edge = 16;
    CY_REQUIRE(cooks(request, cooked));
    MapContent package;
    LoadReport load;
    std::string detail;
    CY_REQUIRE(load_map(cy::system_allocator(cy::MemoryDomain::Assets), CY_RTS_MAP_PACKAGE, package,
                        load, detail, LayerTexels::Blocks)
                   .has_value());
    for (MapContent* content : {&cooked, &package}) {
        content->albedo = TextureData{};
        content->layers = LayerSet{};
        const u32 rock = content->layout.material("rock");
        CY_REQUIRE(rock < content->layout.materials.size());
        const MapMaterial& look = content->layout.materials[rock];
        for (const u32 texture : {look.texture, look.normal, look.data}) {
            CY_REQUIRE(texture < content->textures.size());
            content->textures[texture] = TextureData{};
        }
    }
    CY_REQUIRE(package.foliage.plants.size() > 100U);
    CY_CHECK_EQ(content_digest(cooked), content_digest(package));
    std::printf("rts map cook digest=%016llx foliage=%zu\n",
                static_cast<unsigned long long>(load.digest), cooked.foliage.plants.size());
}

CY_TEST_CASE("samples/13-rts-api map: the build's package is a map, read by id") {
    MapContent map;
    LoadReport load;
    std::string detail;
    const cy::Status read = load_map(cy::system_allocator(cy::MemoryDomain::Assets),
                                     CY_RTS_MAP_PACKAGE, map, load, detail, LayerTexels::Blocks);
    if (!read.has_value()) {
        std::fprintf(stderr, "%s (%s)\n", refusal(read).c_str(), detail.c_str());
    }
    CY_REQUIRE(read.has_value());
    const MapLayout& layout = map.layout;
    CY_CHECK_EQ(layout.name, std::string("The Frontier"));
    CY_CHECK_EQ(map.albedo.width, 2048U);
    CY_CHECK_EQ(map.albedo.mips, 12U);
    CY_CHECK_EQ(map.textures.size(), static_cast<std::size_t>(6U));

    // THE LEVEL IS FLAT AT ZERO: the gameplay of the sample runs on its square unchanged.
    const TerrainData& terrain = map.terrain;
    f32 level_low = 1e9F;
    f32 level_high = -1e9F;
    const auto steps = static_cast<u32>((layout.base_max_x - layout.base_min_x) * 2.0F);
    for (u32 j = 0; j <= steps; ++j) {
        for (u32 i = 0; i <= steps; ++i) {
            const f32 x = layout.base_min_x + (0.5F * static_cast<f32>(i));
            const f32 z = layout.base_min_z + (0.5F * static_cast<f32>(j));
            level_low = std::min(level_low, terrain.height_at(x, z));
            level_high = std::max(level_high, terrain.height_at(x, z));
        }
    }
    CY_CHECK_LT(std::fabs(level_low), 0.05F);
    CY_CHECK_LT(std::fabs(level_high), 0.05F);
    // Hills round it and a lake beside it.
    f32 highest = -1e9F;
    f32 lowest = 1e9F;
    for (u32 j = 0; j < terrain.edge; ++j) {
        for (u32 i = 0; i < terrain.edge; ++i) {
            highest = std::max(highest, terrain.sample(i, j));
            lowest = std::min(lowest, terrain.sample(i, j));
        }
    }
    CY_CHECK_GT(highest, 6.0F);
    CY_CHECK_LT(lowest, layout.water_level - 1.5F);
    CY_CHECK_LT(terrain.height_at(-32.0F, 14.0F), layout.water_level);

    // PAINTED: every declared layer the stack writes is somewhere in the texels, and the roads'.
    std::vector<u32> dominant(16, 0);
    for (std::size_t texel = 0; texel < terrain.texel_layers.size(); texel += 4) {
        dominant[std::min<u32>(terrain.texel_layers[texel], 15U)] += 1;
    }
    for (const u32 painted : {1U, 4U, 5U, 6U}) {
        CY_CHECK_GT(dominant[painted], 10U);
    }
    CY_CHECK_EQ(terrain.layer_at(44.0F, 12.0F), 1U);

    // BUILDINGS STAND ON THE GROUND, and the level's barracks is where the GI's box is.
    u32 buildings = 0;
    u32 resources = 0;
    bool barracks = false;
    for (const Placement& placement : layout.placements) {
        buildings += placement.kind == PlacementKind::Building ? 1U : 0U;
        resources += placement.kind == PlacementKind::Resource ? 1U : 0U;
        if (placement.kind != PlacementKind::Water) {
            CY_CHECK_LT(std::fabs(placement.position.y -
                                  terrain.height_at(placement.position.x, placement.position.z)),
                        0.01F);
        }
        if (placement.tag == "Barracks") {
            barracks = std::fabs(placement.position.x - 8.0F) < 1e-4F &&
                       std::fabs(placement.position.z - 27.0F) < 1e-4F;
        }
    }
    CY_CHECK_GE(buildings, 6U);
    CY_CHECK_GE(resources, 6U);
    CY_CHECK(barracks);

    // THE FOREST: thousands of plants, none on the level, none on a road, every species placed.
    const FoliageData& foliage = map.foliage;
    CY_CHECK_GT(foliage.plants.size(), static_cast<std::size_t>(500U));
    std::vector<u32> per_species(foliage.species.size(), 0);
    u32 on_level = 0;
    u32 on_road = 0;
    for (const FoliagePlant& plant : foliage.plants) {
        per_species[plant.species] += 1;
        on_level += plant.position.x > 0.0F && plant.position.x < 32.0F &&
                            plant.position.z > 0.0F && plant.position.z < 32.0F
                        ? 1U
                        : 0U;
        on_road += terrain.layer_at(plant.position.x, plant.position.z) == 1U ? 1U : 0U;
        CY_CHECK_LT(
            std::fabs(plant.position.y - terrain.height_at(plant.position.x, plant.position.z)),
            0.25F);
    }
    for (const u32 count : per_species) {
        CY_CHECK_GT(count, 10U);
    }
    CY_CHECK_EQ(on_level, 0U);
    CY_CHECK_EQ(on_road, 0U);

    // THE SKINNED WORKER: eight joints, every one of them carrying vertices.
    CY_CHECK_EQ(map.worker.joint_count, 8U);
    std::vector<u32> per_joint(8, 0);
    for (const u8 joint : map.worker.joints) {
        per_joint[joint] += 1;
    }
    for (u32 joint = 1; joint < 8U; ++joint) {
        CY_CHECK_GT(per_joint[joint], 0U);
    }
    std::printf(
        "rts map package assets=%u bytes=%llu load_ms=%.1f plants=%zu placements=%zu "
        "triangles=%zu digest=%016llx\n",
        load.assets, static_cast<unsigned long long>(load.bytes), load.load_ms,
        foliage.plants.size(), layout.placements.size(), map.ground.indices.size() / 3U,
        static_cast<unsigned long long>(load.digest));
}

CY_TEST_CASE("samples/13-rts-api map: the layers are the ground the bake painted") {
    MapContent map;
    LoadReport load;
    std::string detail;
    CY_REQUIRE(load_map(cy::system_allocator(cy::MemoryDomain::Assets), CY_RTS_MAP_PACKAGE, map,
                        load, detail, LayerTexels::Blocks)
                   .has_value());
    LayerSet& set = map.layers;
    CY_REQUIRE_EQ(set.layers.size(), static_cast<std::size_t>(7U));
    CY_REQUIRE_EQ(set.textures.size(), std::size_t{7U} * kTexturesPerLayer);
    CY_CHECK_EQ(set.indices.width, 512U);
    for (std::size_t index = 0; index < set.textures.size(); ++index) {
        // Colour and normal at the photographs' own size, roughness, occlusion and height at half.
        const bool data = index % kTexturesPerLayer == 2U;
        CY_CHECK_EQ(set.textures[index].width, data ? 512U : 1024U);
        CY_CHECK_EQ(set.textures[index].mips, data ? 10U : 11U);
        CY_CHECK(set.textures[index].format != PixelFormat::Rgba8);
        // Colour is encoded and the rest is not: read the wrong way a normal map is a slope.
        CY_CHECK_EQ(set.textures[index].srgb, index % kTexturesPerLayer == 0U);
    }
    for (std::size_t texel = 0; texel < set.weights.pixels.size(); texel += 4) {
        const u8* weight = set.weights.pixels.data() + texel;
        CY_REQUIRE_EQ(weight[0] + weight[1] + weight[2] + weight[3], 255);
    }

    // The strongest layer where the map puts one: a road's dirt, rock on the steepest ground and
    // sand at the water's edge.
    const TerrainData& terrain = map.terrain;
    const auto strongest = [&](f32 x, f32 z) {
        const f32 scale = static_cast<f32>(set.indices.width) / set.metres;
        const auto u = static_cast<u32>((x - set.origin_x) * scale);
        const auto v = static_cast<u32>((z - set.origin_z) * scale);
        return static_cast<u32>(
            set.indices.pixels[((static_cast<std::size_t>(v) * set.indices.width) + u) * 4U]);
    };
    CY_CHECK_EQ(strongest(44.0F, 12.0F), 1U);
    u32 steep = 0;
    u32 steep_rock = 0;
    u32 shore = 0;
    u32 shore_sand = 0;
    for (u32 j = 2; j < 126U; ++j) {
        for (u32 i = 2; i < 126U; ++i) {
            const f32 x = terrain.origin_x + static_cast<f32>(i);
            const f32 z = terrain.origin_z + static_cast<f32>(j);
            const f32 dx = terrain.height_at(x + 1.0F, z) - terrain.height_at(x - 1.0F, z);
            const f32 dz = terrain.height_at(x, z + 1.0F) - terrain.height_at(x, z - 1.0F);
            const f32 h = terrain.height_at(x, z);
            const f32 rise = std::sqrt((dx * dx) + (dz * dz)) * 0.5F;
            if (rise > 0.9F) {
                steep += 1;
                steep_rock += strongest(x, z) == 2U ? 1U : 0U;
            } else if (rise < 0.4F && std::fabs(h - map.layout.water_level) < 0.1F) {
                shore += 1;
                shore_sand += strongest(x, z) == 3U ? 1U : 0U;
            }
        }
    }
    CY_CHECK_GT(steep, 20U);
    CY_CHECK_EQ(steep_rock, steep);
    CY_CHECK_GT(shore, 20U);
    CY_CHECK_EQ(shore_sand, shore);

    // THE SAME GROUND AS THE BAKE: over the ground each layer leads on, the mean colour evaluated
    // from the layers is the baked image's. Where the light and dark patches fall is each path's.
    // Sampled a metre apart, no texture is read above its 16-texel level: the largest are left out.
    CY_REQUIRE(uncompress_layers(3, set).has_value());
    std::vector<layered::TexelImage> images;
    const auto view = [](const TextureData& texture) {
        return layered::TexelImage{cy::Span<const u8>(texture.pixels.data(), texture.pixels.size()),
                                   texture.width, texture.height, texture.mips, texture.srgb};
    };
    images.push_back(view(set.indices));
    images.push_back(view(set.weights));
    for (const TextureData& texture : set.textures) {
        images.push_back(view(texture));
    }
    images.push_back(view(map.albedo));
    const auto albedo_slot = static_cast<u32>(images.size() - 1U);
    const layered::ImageLayerTextures textures(
        cy::Span<const layered::TexelImage>(images.data(), images.size()));
    cy::Array<u32> table(cy::system_allocator(cy::MemoryDomain::Assets));
    CY_REQUIRE(pack_layers(set, LayerSlots{0, 1, 2}, layered::kLayerAllFeatures,
                           layered::ShoreLook{}, map.terrain, table)
                   .has_value());
    CY_CHECK(layered::layer_table_valid(table.span()));
    // The heights a mesh meets the ground by are the terrain's own.
    CY_REQUIRE(layered::layer_table_meets(table.span()));
    for (u32 at = 0; at < 64U; ++at) {
        const cy::Vec2 from_corner{static_cast<f32>((at * 37U) % 127U) + 0.3F,
                                   static_cast<f32>((at * 53U) % 127U) + 0.6F};
        CY_CHECK_NEAR(
            layered::ground_under(table.span(), from_corner).height,
            map.terrain.height_at(set.origin_x + from_corner.x, set.origin_z + from_corner.y),
            1.0e-3F);
    }
    // Each path has a broad variation of its own; the bake's is put on both, and the table's off.
    table[13] = 0;
    table[15] = 0;
    const auto seed = static_cast<u32>(map.layout.seed);
    struct Mean {
        Vec3 layers{};
        Vec3 bake{};
        u32 count = 0;
    };
    std::vector<Mean> means(set.layers.size());
    const auto metres = static_cast<u32>(set.metres);
    for (u32 at = 0; at < metres * metres; ++at) {
        const u32 column = at % metres;
        const u32 row = at / metres;
        layered::SurfaceReceiver receiver;
        receiver.position =
            Vec3{static_cast<f32>(column) + 0.5F, 0.0F, static_cast<f32>(row) + 0.5F};
        receiver.position_ddx = Vec3{1.0F, 0.0F, 0.0F};
        receiver.position_ddy = Vec3{0.0F, 0.0F, 1.0F};
        const f32 x = set.origin_x + receiver.position.x;
        const f32 z = set.origin_z + receiver.position.z;
        // Under the lake the bake darkens the bed, which the layers do not.
        if (terrain.height_at(x, z) < map.layout.water_level) {
            continue;
        }
        const f32 broad = 0.9F + (0.2F * value_noise(x, z, 24.0F, seed + 7U));
        const Vec2 uv{receiver.position.x / set.metres, receiver.position.z / set.metres};
        const cy::Vec4 baked = textures.sample_grad(albedo_slot, uv, Vec2{1.0F / set.metres, 0.0F},
                                                    Vec2{0.0F, 1.0F / set.metres});
        const layered::LayeredSurface surface =
            layered::evaluate_layered_surface(table.span(), textures, receiver);
        Mean& mean = means[strongest(x, z)];
        mean.layers = mean.layers + (surface.albedo * broad);
        mean.bake = mean.bake + Vec3{baked.x, baked.y, baked.z};
        mean.count += 1;
    }
    for (std::size_t layer = 0; layer < means.size(); ++layer) {
        const Mean& mean = means[layer];
        CY_REQUIRE(mean.count > 10U);
        const Vec3 apart = (mean.layers - mean.bake) * (1.0F / static_cast<f32>(mean.count));
        const f32 worst = std::max({std::fabs(apart.x), std::fabs(apart.y), std::fabs(apart.z)});
        std::printf("rts map layer %s: %u m2, mean colour %.4f from the bake's\n",
                    set.layers[layer].name.c_str(), mean.count, static_cast<double>(worst));
        CY_CHECK_LT(worst, 0.03F);
    }
}

CY_TEST_CASE("samples/13-rts-api map: the layers' blocks are what the decoded textures were") {
    std::string detail;
    LoadReport kept_report;
    LoadReport decoded_report;
    MapContent kept;
    MapContent decoded;
    CY_REQUIRE(cooks(quick_cook(CY_RTS_SMALL_MAP_SOURCE, "rts-map-blocks.cypak"), kept));
    const std::string package = binary("rts-map-blocks.cypak");
    cy::Allocator& allocator = cy::system_allocator(cy::MemoryDomain::Assets);
    CY_REQUIRE(
        load_map(allocator, package, kept, kept_report, detail, LayerTexels::Blocks).has_value());
    CY_REQUIRE(load_map(allocator, package, decoded, decoded_report, detail).has_value());
    // One map, however its ground is sampled: online play compares these.
    CY_CHECK_EQ(kept_report.digest, decoded_report.digest);

    std::size_t blocks = 0;
    std::size_t texels = 0;
    for (std::size_t index = 0; index < kept.layers.textures.size(); ++index) {
        const PixelFormat formats[kTexturesPerLayer] = {PixelFormat::Bc7, PixelFormat::Bc5,
                                                        PixelFormat::Bc7};
        CY_CHECK(kept.layers.textures[index].format == formats[index % kTexturesPerLayer]);
        blocks += kept.layers.textures[index].pixels.size();
        texels += decoded.layers.textures[index].pixels.size();
    }
    std::printf("rts map layers blocks=%zu rgba8=%zu decode_ms=%.1f\n", blocks, texels,
                decoded_report.load_ms - kept_report.load_ms);
    CY_CHECK_LT(blocks * 39U, texels * 10U);

    // Without the blocks a device takes the next level down, in no more than their memory by half.
    CY_REQUIRE(uncompress_layers(1, kept.layers).has_value());
    std::size_t fallback = 0;
    for (std::size_t index = 0; index < kept.layers.textures.size(); ++index) {
        const TextureData& small = kept.layers.textures[index];
        const TextureData& full = decoded.layers.textures[index];
        CY_CHECK_EQ(small.width, full.width / 2U);
        CY_CHECK_EQ(small.mips, full.mips - 1U);
        CY_REQUIRE(small.pixels.size() < full.pixels.size());
        CY_CHECK(std::equal(small.pixels.rbegin(), small.pixels.rend(), full.pixels.rbegin()));
        fallback += small.pixels.size();
    }
    CY_CHECK_LT(fallback, blocks + (blocks / 50U));
}

CY_TEST_CASE("samples/13-rts-api map: a layer's textures are the same bytes on every machine") {
    // No golden of this test's is a file: the numbers are what the cook makes from arithmetic every
    // compiler and C library agrees on (map_math.h), so one that differs is a machine whose map
    // another would refuse to play against.
    MapSource source;
    u32 line = 0;
    const std::vector<u8> text = file_bytes(CY_RTS_SMALL_MAP_SOURCE);
    CY_REQUIRE(parse_map_source(std::string(text.begin(), text.end()), source, line).has_value());
    std::vector<Image> images(source.textures.size());
    MapContent content;
    content.terrain.edge = 65;
    content.terrain.heights.assign(static_cast<std::size_t>(65U) * 65U, 0);
    content.terrain.texel_layers.assign(static_cast<std::size_t>(64U) * 64U * 4U, 0);
    content.terrain.texel_weights.assign(content.terrain.texel_layers.size(), 0);
    DroppedLayers dropped;
    std::string detail;
    for (std::size_t index = 0; index < images.size(); ++index) {
        CY_REQUIRE(
            decode_image(std::string(CY_RTS_MAP_CONTENT_ROOT) + "/" + source.textures[index].path,
                         images[index], detail)
                .has_value());
    }
    CY_REQUIRE(cook_layers(source, images, CY_RTS_MAP_CONTENT_ROOT, LayerEdges{64, 64}, content,
                           dropped, detail)
                   .has_value());
    u64 digest = 0xCBF2'9CE4'8422'2325U;
    for (const TextureData& texture : content.layers.textures) {
        for (const u8 byte : texture.pixels) {
            digest = (digest ^ byte) * 0x0000'0100'0000'01B3U;
        }
    }
    std::printf("rts map layer textures digest=%016llx\n", static_cast<unsigned long long>(digest));
    CY_CHECK_EQ(digest, 0x2B19'E763'4B23'95C4U);
}

CY_TEST_CASE("samples/13-rts-api map: a layer's normals slope the way its height does") {
    MapContent map;
    LoadReport load;
    std::string detail;
    CY_REQUIRE(load_map(cy::system_allocator(cy::MemoryDomain::Assets), CY_RTS_MAP_PACKAGE, map,
                        load, detail, LayerTexels::Blocks)
                   .has_value());
    // The relief is as plain at a quarter of the size, for a sixteenth of the decoding.
    CY_REQUIRE(uncompress_layers(2, map.layers).has_value());
    const LayerSet& set = map.layers;
    for (std::size_t layer = 0; layer < set.layers.size(); ++layer) {
        // Both at the data's size, which is the normal's second level.
        const TextureData& data = set.textures[(layer * kTexturesPerLayer) + 2U];
        const TextureData& normals = set.textures[(layer * kTexturesPerLayer) + 1U];
        const u32 edge = data.width;
        CY_REQUIRE_EQ(normals.width, edge * 2U);
        const u8* leans =
            normals.pixels.data() + (static_cast<std::size_t>(normals.width) * normals.height * 4U);
        const auto height = [&](u32 x, u32 y) {
            const std::size_t texel = (static_cast<std::size_t>(y % edge) * edge) + (x % edge);
            return static_cast<f64>(data.pixels[(texel * 4U) + 2U]);
        };
        // The slope along each axis against the normal's lean on it. A normal leans away from
        // rising ground, so both sums are negative; a flipped channel or an inverted height is not.
        f64 across = 0.0;
        f64 down = 0.0;
        for (u32 y = 0; y < edge; ++y) {
            for (u32 x = 0; x < edge; ++x) {
                const std::size_t texel = ((static_cast<std::size_t>(y) * edge) + x) * 4U;
                across += (height(x + 1U, y) - height(x + edge - 1U, y)) *
                          (static_cast<f64>(leans[texel]) - 127.5);
                down += (height(x, y + 1U) - height(x, y + edge - 1U)) *
                        (static_cast<f64>(leans[texel + 1U]) - 127.5);
            }
        }
        std::printf("rts map layer %s relief across=%.0f down=%.0f\n",
                    set.layers[layer].name.c_str(), across, down);
        CY_CHECK_LT(across, 0.0);
        CY_CHECK_LT(down, 0.0);
    }
}

CY_TEST_CASE("samples/13-rts-api map: art keeps a photograph's hues, and the bake does not move") {
    MapSource source;
    u32 line = 0;
    const std::vector<u8> text = file_bytes(CY_RTS_MAP_SOURCE);
    CY_REQUIRE(parse_map_source(std::string(text.begin(), text.end()), source, line).has_value());
    std::vector<Image> images(source.textures.size());
    std::string detail;
    for (std::size_t index = 0; index < images.size(); ++index) {
        CY_REQUIRE(
            decode_image(std::string(CY_RTS_MAP_CONTENT_ROOT) + "/" + source.textures[index].path,
                         images[index], detail)
                .has_value());
    }
    std::vector<LayerBake> with_art;
    CY_REQUIRE(resolve_layers(source, images, with_art).has_value());
    MapSource plain = source;
    for (SourceLayer& layer : plain.layers) {
        layer.art_path.clear();
        layer.normal_path.clear();
        layer.data_path.clear();
    }
    std::vector<LayerBake> without;
    CY_REQUIRE(resolve_layers(plain, images, without).has_value());
    for (std::size_t layer = 0; layer < with_art.size(); ++layer) {
        const auto index = static_cast<u32>(layer);
        const Vec3 a = layer_colour(with_art[layer], index, 3.7F, 9.1F, 5U);
        const Vec3 b = layer_colour(without[layer], index, 3.7F, 9.1F, 5U);
        CY_CHECK_EQ(a.x, b.x);
        CY_CHECK_EQ(a.y, b.y);
        CY_CHECK_EQ(a.z, b.z);
    }

    // The spread of red over green across grass: nothing but shades of one colour without art.
    const auto spread = [&](MapSource from) {
        from.layers.resize(1);
        // The shore and the steep ground name layers by index, and only the first is left.
        from.shore_layer = 0;
        from.slope_layer = 0;
        MapContent content;
        content.terrain.edge = 65;
        content.terrain.heights.assign(static_cast<std::size_t>(65U) * 65U, 0);
        content.terrain.texel_layers.assign(static_cast<std::size_t>(64U) * 64U * 4U, 0);
        content.terrain.texel_weights.assign(content.terrain.texel_layers.size(), 0);
        for (std::size_t texel = 0; texel < content.terrain.texel_weights.size(); texel += 4) {
            content.terrain.texel_weights[texel] = 255;
        }
        DroppedLayers dropped;
        CY_REQUIRE(cook_layers(from, images, CY_RTS_MAP_CONTENT_ROOT, LayerEdges{64, 64}, content,
                               dropped, detail)
                       .has_value());
        CY_REQUIRE(uncompress_layers(0, content.layers).has_value());
        const TextureData& grass = content.layers.textures[0];
        CY_CHECK_EQ(grass.width, 64U);
        const std::size_t texels = static_cast<std::size_t>(grass.width) * grass.height;
        f64 least = 1.0e9;
        f64 most = 0.0;
        for (std::size_t texel = 0; texel < texels; ++texel) {
            const u8* pixel = grass.pixels.data() + (texel * 4U);
            const f64 ratio = static_cast<f64>(pixel[0]) / std::max<f64>(pixel[1], 1.0);
            least = std::min(least, ratio);
            most = std::max(most, ratio);
        }
        return most - least;
    };
    // Both are cooked at the 64 texels asked for, the photograph's 1024 averaged down.
    const f64 computed = spread(plain);
    const f64 photographed = spread(source);
    std::printf("rts map grass red over green: computed %.3f photographed %.3f\n", computed,
                photographed);
    CY_CHECK_LT(computed, 0.05);
    CY_CHECK_GT(photographed, 4.0 * computed);
}

CY_TEST_CASE("samples/13-rts-api map: a fifth layer at a point is reported with its place") {
    MapSource source;
    source.size = 64.0F;
    source.slope_from = 90.0F;
    source.layers.resize(5);
    MapContent content;
    TerrainData& terrain = content.terrain;
    terrain.edge = 65;
    terrain.heights.assign(static_cast<std::size_t>(65U) * 65U, 0);
    terrain.texel_layers.assign(static_cast<std::size_t>(64U) * 64U * 4U, 0);
    terrain.texel_weights.assign(terrain.texel_layers.size(), 0);
    for (std::size_t texel = 0; texel < terrain.texel_weights.size(); texel += 4) {
        terrain.texel_weights[texel] = 255;
    }
    // Quad (32, 32) holds layers 1 to 4, and every quad round it layer 0.
    const std::size_t middle = ((std::size_t{32} * 64U) + 32U) * 4U;
    for (u32 slot = 0; slot < 4U; ++slot) {
        terrain.texel_layers[middle + slot] = static_cast<u8>(slot + 1U);
        terrain.texel_weights[middle + slot] = static_cast<u8>(90U - (slot * 20U));
    }
    DroppedLayers dropped;
    std::string detail;
    CY_REQUIRE(
        cook_layers(source, {}, "", LayerEdges{128, 64}, content, dropped, detail).has_value());
    CY_CHECK_GT(dropped.texels, 0U);
    CY_CHECK_GT(dropped.weight, 0.05F);
    CY_CHECK_LT(std::fabs(dropped.x - 32.5F), 2.0F);
    CY_CHECK_LT(std::fabs(dropped.z - 32.5F), 2.0F);

    // And a ground of four layers or fewer drops nothing.
    terrain.texel_weights[middle + 3U] = 0;
    CY_REQUIRE(
        cook_layers(source, {}, "", LayerEdges{128, 64}, content, dropped, detail).has_value());
    CY_CHECK_EQ(dropped.texels, 0U);
}

CY_TEST_CASE("samples/13-rts-api map: the fog of war's grid covers the whole map") {
    // The regression: the grid was the level's 32 m square while the frame drew 128 m of terrain,
    // and everything off the square was drawn as seen.
    MapContent map;
    LoadReport load;
    std::string detail;
    CY_REQUIRE(load_map(cy::system_allocator(cy::MemoryDomain::Assets), CY_RTS_MAP_PACKAGE, map,
                        load, detail, LayerTexels::Blocks)
                   .has_value());
    const TerrainData& terrain = map.terrain;
    CY_REQUIRE(terrain.edge >= 2U);
    const f32 terrain_max_x =
        terrain.origin_x + (terrain.spacing * static_cast<f32>(terrain.edge - 1U));
    const f32 terrain_max_z =
        terrain.origin_z + (terrain.spacing * static_cast<f32>(terrain.edge - 1U));

    // The grid the host builds for a run on this map (main.cpp: HostOptions::fog_bounds).
    const cy::gameplay::fog::FogGridDescription grid = sample::rts::fog_grid_over(map_bounds(map));
    const cy::Aabb covered = sample::rts::fog_grid_bounds(grid);
    std::fprintf(stderr,
                 "fog grid %u x %u from (%.1f, %.1f); terrain (%.1f, %.1f) to (%.1f, %.1f)\n",
                 grid.width, grid.height, static_cast<double>(covered.min.x),
                 static_cast<double>(covered.min.z), static_cast<double>(terrain.origin_x),
                 static_cast<double>(terrain.origin_z), static_cast<double>(terrain_max_x),
                 static_cast<double>(terrain_max_z));
    CY_CHECK_LE(covered.min.x, terrain.origin_x);
    CY_CHECK_LE(covered.min.z, terrain.origin_z);
    CY_CHECK_GE(covered.max.x, terrain_max_x);
    CY_CHECK_GE(covered.max.z, terrain_max_z);
    // And the level's square, whose cells stay the metre cells they were.
    CY_CHECK_LE(covered.min.x, map.layout.base_min_x);
    CY_CHECK_LE(covered.min.z, map.layout.base_min_z);
    CY_CHECK_GE(covered.max.x, map.layout.base_max_x);
    CY_CHECK_GE(covered.max.z, map.layout.base_max_z);
    CY_CHECK_EQ(grid.cell_size_raw, cy::gameplay::fog::kOneMetreRaw);
    CY_CHECK_EQ(grid.origin_x_raw % cy::gameplay::fog::kOneMetreRaw, 0);
    CY_CHECK_EQ(grid.origin_z_raw % cy::gameplay::fog::kOneMetreRaw, 0);
    cy::gameplay::fog::FogOfWar fog(cy::system_allocator(cy::MemoryDomain::World));
    CY_CHECK(fog.create(grid).has_value());
}

CY_TEST_CASE("samples/13-rts-api map: a unit of another side far from blue's sight is not drawn") {
    MapContent map;
    LoadReport load;
    std::string detail;
    CY_REQUIRE(load_map(cy::system_allocator(cy::MemoryDomain::Assets), CY_RTS_MAP_PACKAGE, map,
                        load, detail, LayerTexels::Blocks)
                   .has_value());
    namespace gfog = cy::gameplay::fog;
    constexpr cy::gameplay::TeamId kBlue = 1;
    constexpr cy::gameplay::TeamId kRival = 3;
    gfog::FogOfWar fog(cy::system_allocator(cy::MemoryDomain::World));
    CY_REQUIRE(fog.create(sample::rts::fog_grid_over(map_bounds(map))).has_value());
    // Blue's worker in the level, seeing 7 m, as game/Fog.swift gives it.
    gfog::FogUnit worker;
    worker.id = 1;
    worker.team = kBlue;
    worker.x_raw = sample::rts::fog_raw(16.0F);
    worker.z_raw = sample::rts::fog_raw(16.0F);
    worker.reveal_radius_raw = sample::rts::fog_raw(7.0F);
    CY_REQUIRE(fog.update({&worker, 1}, 1).has_value());

    // The company's field, north of the level: far from any blue sight, and never drawn.
    const Vec3 company{map.layout.company_x + 24.0F, 0.0F, map.layout.company_z + 24.0F};
    CY_CHECK_FALSE(sample::rts::shown_by_fog(fog, kBlue, kRival, company));
    // The map's far corners, on the grid but never seen, and a point off the grid altogether.
    CY_CHECK_FALSE(sample::rts::shown_by_fog(fog, kBlue, kRival, Vec3{-40.0F, 0.0F, 60.0F}));
    CY_CHECK_FALSE(sample::rts::shown_by_fog(fog, kBlue, kRival, Vec3{70.0F, 0.0F, -60.0F}));
    CY_CHECK_FALSE(sample::rts::shown_by_fog(fog, kBlue, kRival, Vec3{-500.0F, 0.0F, 0.0F}));
    // Beside the worker, it is; and blue's own units always are.
    CY_CHECK(sample::rts::shown_by_fog(fog, kBlue, kRival, Vec3{18.0F, 0.0F, 17.0F}));
    CY_CHECK(sample::rts::shown_by_fog(fog, kBlue, kBlue, company));
}

CY_TEST_CASE("samples/13-rts-api map: the battle stands on the company's field, its map whole") {
    MapContent map;
    LoadReport load;
    std::string detail;
    CY_REQUIRE(load_map(cy::system_allocator(cy::MemoryDomain::Assets), CY_RTS_MAP_PACKAGE, map,
                        load, detail, LayerTexels::Blocks)
                   .has_value());
    // host/battle.h places the field and sizes a headless battle's fog by these numbers, and
    // game/Battle.swift and game/Contract.swift state them again: they are the map's.
    CY_CHECK_EQ(map.layout.company_x, sample::rts::battle::kFieldX);
    CY_CHECK_EQ(map.layout.company_z, sample::rts::battle::kFieldZ);
    const cy::Aabb whole = map_bounds(map);
    CY_CHECK_EQ(whole.min.x, sample::rts::battle::kMapMinX);
    CY_CHECK_EQ(whole.min.z, sample::rts::battle::kMapMinZ);
    CY_CHECK_EQ(whole.max.x - whole.min.x, sample::rts::battle::kMapSize);
    CY_CHECK_EQ(whole.max.z - whole.min.z, sample::rts::battle::kMapSize);
    // The battle is fought on the field's flattened ground.
    for (const sample::rts::battle::Squad& squad : sample::rts::battle::kSquads) {
        const Vec3 at{sample::rts::battle::kFieldX + (static_cast<f32>(squad.x_quarters) * 0.25F),
                      0.0F,
                      sample::rts::battle::kFieldZ + (static_cast<f32>(squad.z_quarters) * 0.25F)};
        CY_CHECK_LT(std::fabs(map.terrain.height_at(at.x, at.z)), 0.05F);
    }
}

namespace {

namespace mm = cy::rendering::minimap;
namespace fow = cy::rendering::fog_of_war;

constexpr cy::u32 kMinimapTexels = 256;

[[nodiscard]] mm::MinimapRegion whole_map(const MapContent& map) noexcept {
    const cy::Aabb whole = map_bounds(map);
    return mm::MinimapRegion{whole.min.x, whole.max.x, whole.min.z, whole.max.z};
}

[[nodiscard]] cy::Status save_rgba(const std::string& path, const std::vector<cy::u32>& texels,
                                   cy::u32 extent) {
    cy::render_test::Image image(cy::system_allocator(cy::MemoryDomain::Renderer));
    if (cy::Status adopted = cy::render_test::adopt(
            image, cy::Span<const cy::u32>(texels.data(), texels.size()), extent, extent);
        !adopted) {
        return adopted;
    }
    return cy::render_test::write_png(path.c_str(), image);
}

}  // namespace

CY_TEST_CASE("samples/13-rts-api map: the minimap's contours lie where the map's heights cross") {
    // THE CONTOUR PLACEMENT, AGAINST THE MAP. The bake's heights under each texel are the cooked
    // terrain's, read here through the map's own `height_at`; for every pair of neighbouring
    // texels a level of the interval lies between, the higher one carries a line (an index line
    // when the level is a fifth), and no texel carries one that no level crosses.
    MapContent map;
    LoadReport load;
    std::string detail;
    CY_REQUIRE(load_map(cy::system_allocator(cy::MemoryDomain::Assets), CY_RTS_MAP_PACKAGE, map,
                        load, detail, LayerTexels::Blocks)
                   .has_value());
    const mm::MinimapRegion region = whole_map(map);
    const MinimapBake bake = minimap_bake(map, region, kMinimapTexels);
    const std::size_t count = static_cast<std::size_t>(kMinimapTexels) * kMinimapTexels;
    std::vector<f32> heights(count);
    for (cy::u32 row = 0; row < kMinimapTexels; ++row) {
        for (cy::u32 column = 0; column < kMinimapTexels; ++column) {
            const cy::Vec2 at =
                mm::texel_point(region, kMinimapTexels, kMinimapTexels, column, row);
            heights[(static_cast<std::size_t>(row) * kMinimapTexels) + column] =
                map.terrain.height_at(at.x, at.y);
        }
    }
    std::vector<mm::Contour> contours(count);
    CY_REQUIRE(mm::classify_contours({heights.data(), heights.size()}, kMinimapTexels,
                                     kMinimapTexels, bake.style, {contours.data(), contours.size()})
                   .has_value());
    const f32 interval = bake.style.contour_interval;
    const auto level = [interval](f32 h) {
        return static_cast<cy::i64>(
            std::floor(static_cast<double>(h) / static_cast<double>(interval)));
    };
    const f32 water = map.layout.water_level;
    cy::u32 lines = 0;
    cy::u32 shore = 0;
    cy::u32 misplaced = 0;
    for (cy::u32 row = 0; row < kMinimapTexels; ++row) {
        for (cy::u32 column = 0; column < kMinimapTexels; ++column) {
            const f32 here = heights[(static_cast<std::size_t>(row) * kMinimapTexels) + column];
            bool crossed = false;
            bool wet_beside = false;
            const int steps[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
            for (const auto& step : steps) {
                const int c = static_cast<int>(column) + step[0];
                const int r = static_cast<int>(row) + step[1];
                if (c < 0 || r < 0 || !std::cmp_less(c, kMinimapTexels) ||
                    !std::cmp_less(r, kMinimapTexels)) {
                    continue;
                }
                const f32 there = heights[(static_cast<std::size_t>(r) * kMinimapTexels) +
                                          static_cast<std::size_t>(c)];
                wet_beside = wet_beside || there < water;
                crossed = crossed || level(there) < level(here);
            }
            const mm::Contour got =
                contours[(static_cast<std::size_t>(row) * kMinimapTexels) + column];
            if (here < water) {
                misplaced += got != mm::Contour::None ? 1U : 0U;
                continue;
            }
            if (wet_beside) {
                misplaced += got != mm::Contour::Shore ? 1U : 0U;
                ++shore;
                continue;
            }
            misplaced += (got != mm::Contour::None) != crossed ? 1U : 0U;
            lines += got != mm::Contour::None ? 1U : 0U;
        }
    }
    std::fprintf(stderr, "minimap contours: %u line texels, %u shore texels, %u misplaced\n", lines,
                 shore, misplaced);
    CY_CHECK_EQ(misplaced, 0U);
    // The map's hills give it contours, and its lake a shore.
    CY_CHECK_GT(lines, 1000U);
    CY_CHECK_GT(shore, 50U);

    // THE BAKE draws them: a line is darker than the ground beside it, the lake is water.
    std::vector<cy::u32> baked(count);
    CY_REQUIRE(
        mm::bake_topographic(bake.input, bake.style, {baked.data(), baked.size()}).has_value());
    CY_CHECK(save_rgba(binary("rts-topographic-minimap.png"), baked, kMinimapTexels).has_value());
    const cy::Vec2 lake = {-31.0F, 24.0F};  // the lake's two lobes meet near here
    const auto lake_column = static_cast<cy::u32>(
        (lake.x - region.left_x) / (region.right_x - region.left_x) * kMinimapTexels);
    const auto lake_row = static_cast<cy::u32>((lake.y - region.top_z) /
                                               (region.bottom_z - region.top_z) * kMinimapTexels);
    CY_REQUIRE(map.terrain.height_at(lake.x, lake.y) < water);
    const cy::u32 lake_texel =
        baked[(static_cast<std::size_t>(lake_row) * kMinimapTexels) + lake_column];
    CY_CHECK_GT((lake_texel >> 16U) & 0xFFU, lake_texel & 0xFFU);  // blue over red
}

CY_TEST_CASE("samples/13-rts-api map: the minimap is blue's fog over the map, black where unseen") {
    MapContent map;
    LoadReport load;
    std::string detail;
    CY_REQUIRE(load_map(cy::system_allocator(cy::MemoryDomain::Assets), CY_RTS_MAP_PACKAGE, map,
                        load, detail, LayerTexels::Blocks)
                   .has_value());
    const mm::MinimapRegion region = whole_map(map);
    const MinimapBake bake = minimap_bake(map, region, kMinimapTexels);
    mm::TopographicMinimap minimap(cy::system_allocator(cy::MemoryDomain::Renderer));
    CY_REQUIRE(minimap.bake(bake.input, bake.style).has_value());

    // Blue's worker at the level's centre, seeing 7 m, walked there from (8, 16): the grid a run
    // on the map builds, as the frame's field packs it.
    namespace gfog = cy::gameplay::fog;
    const gfog::FogGridDescription grid = sample::rts::fog_grid_over(map_bounds(map));
    gfog::FogOfWar fog(cy::system_allocator(cy::MemoryDomain::World));
    CY_REQUIRE(fog.create(grid).has_value());
    gfog::FogUnit worker;
    worker.id = 1;
    worker.team = 1;
    worker.x_raw = sample::rts::fog_raw(8.0F);
    worker.z_raw = sample::rts::fog_raw(16.0F);
    worker.reveal_radius_raw = sample::rts::fog_raw(7.0F);
    CY_REQUIRE(fog.update({&worker, 1}, 1).has_value());
    worker.x_raw = sample::rts::fog_raw(24.0F);
    CY_REQUIRE(fog.update({&worker, 1}, 2).has_value());
    std::vector<cy::u8> states(static_cast<std::size_t>(grid.width) * grid.height);
    CY_REQUIRE(fog.write_states(1, {states.data(), states.size()}).has_value());
    fow::VisibilityField field(cy::system_allocator(cy::MemoryDomain::Renderer));
    CY_REQUIRE(field.create(grid.width, grid.height).has_value());
    CY_REQUIRE(field.set_states({states.data(), states.size()}).has_value());
    field.snap();
    const cy::Aabb covered = sample::rts::fog_grid_bounds(grid);
    const fow::FogGridPlacement placement{covered.min.x, covered.min.z, 1.0F};
    CY_REQUIRE(minimap.compose(field.texels(), grid.width, grid.height, placement, {}).has_value());

    const auto texel_at = [&](f32 x, f32 z) {
        const auto column = static_cast<cy::u32>((x - region.left_x) /
                                                 (region.right_x - region.left_x) * kMinimapTexels);
        const auto row = static_cast<cy::u32>((z - region.top_z) /
                                              (region.bottom_z - region.top_z) * kMinimapTexels);
        return (static_cast<std::size_t>(row) * kMinimapTexels) + column;
    };
    // Where the worker stands now: the bake itself.
    const std::size_t seen = texel_at(24.25F, 16.25F);
    CY_CHECK_EQ(minimap.fogged()[seen], minimap.base()[seen]);
    // Where it stood: grey, its channels equal, darker than the bake.
    const std::size_t remembered = texel_at(8.25F, 16.25F);
    const cy::u32 grey = minimap.fogged()[remembered];
    CY_CHECK_EQ(grey & 0xFFU, (grey >> 8U) & 0xFFU);
    CY_CHECK_EQ(grey & 0xFFU, (grey >> 16U) & 0xFFU);
    CY_CHECK_GT(grey & 0xFFU, 0U);
    // The far corners, never seen: black.
    CY_CHECK_EQ(minimap.fogged()[texel_at(-40.0F, 60.0F)], 0xFF00'0000U);
    CY_CHECK_EQ(minimap.fogged()[texel_at(70.0F, -60.0F)], 0xFF00'0000U);
}

CY_TEST_CASE("samples/13-rts-api map: damaged, mistyped, newer and truncated assets are refused") {
    MapContent content;
    CY_REQUIRE(cooks(quick_cook(CY_RTS_SMALL_MAP_SOURCE, nullptr), content));
    std::vector<u8> layout_payload;
    encode_layout(content.layout, layout_payload);
    const std::vector<u8> cooked = wrap(cy::assets::AssetKind::Binary, layout_payload);

    MapContent out;
    CY_REQUIRE(decode_asset(kLayoutAsset, cy::Span<const u8>(cooked.data(), cooked.size()), out)
                   .has_value());
    CY_CHECK_EQ(out.layout.placements.size(), content.layout.placements.size());

    // A byte of the payload changed: the header's hash refuses it before a decoder reads it.
    std::vector<u8> damaged = cooked;
    damaged[damaged.size() - 7] ^= 0x5AU;
    CY_CHECK_FALSE(
        decode_asset(kLayoutAsset, cy::Span<const u8>(damaged.data(), damaged.size()), out)
            .has_value());

    // The layout's bytes asked for as the terrain: the cooked kind says what they are.
    const std::string mistyped =
        refusal(decode_asset(kTerrainAsset, cy::Span<const u8>(cooked.data(), cooked.size()), out));
    CY_CHECK_NE(mistyped.find("kind"), std::string::npos);

    // A newer map format, correctly wrapped: the decoder refuses the version, by name.
    std::vector<u8> newer = layout_payload;
    newer[4] = static_cast<u8>(kFormatVersion + 1U);
    const std::vector<u8> newer_cooked = wrap(cy::assets::AssetKind::Binary, newer);
    const std::string version = refusal(decode_asset(
        kLayoutAsset, cy::Span<const u8>(newer_cooked.data(), newer_cooked.size()), out));
    CY_CHECK_NE(version.find("newer"), std::string::npos);

    // A payload cut short, correctly wrapped: the decoder runs out and says so.
    std::vector<u8> cut(layout_payload.begin(), layout_payload.end() - 9);
    const std::vector<u8> cut_cooked = wrap(cy::assets::AssetKind::Binary, cut);
    const std::string truncated = refusal(
        decode_asset(kLayoutAsset, cy::Span<const u8>(cut_cooked.data(), cut_cooked.size()), out));
    CY_CHECK_NE(truncated.find("truncated"), std::string::npos);

    // A layer that repeats every zero metres would divide the ground by it.
    LayerSet flat = content.layers;
    flat.layers[0].metres = 0.0F;
    std::vector<u8> flat_payload;
    encode_layers(flat, flat_payload);
    const std::vector<u8> flat_cooked = wrap(cy::assets::AssetKind::Binary, flat_payload);
    const std::string sizeless = refusal(decode_asset(
        kLayersAsset, cy::Span<const u8>(flat_cooked.data(), flat_cooked.size()), out));
    CY_CHECK_NE(sizeless.find("metres"), std::string::npos);
}

CY_TEST_CASE("samples/13-rts-api map: a texture's relief reaches the materials drawn in it") {
    MapSource source;
    u32 line = 0;
    CY_REQUIRE(parse_map_source("map \"x\"\nlayer 0 a 1 1 1 noise 1 0\ntexture plain p.png\n"
                                "texture stone c.png n.png d.png\n"
                                "layer 1 b 1 1 1 stone 1 0\npattern 1\n"
                                "material wall 1 1 1 1 0 texture stone\n"
                                "material flat 1 1 1 1 0 texture plain\n",
                                source, line)
                   .has_value());
    CY_REQUIRE_EQ(source.textures.size(), std::size_t{4});
    CY_CHECK_FALSE(source.textures[0].blocks);
    CY_CHECK(source.textures[1].blocks);
    CY_CHECK_FALSE(source.textures[2].blocks);
    CY_CHECK(source.textures[3].blocks);
    CY_CHECK_FALSE(source.layers[0].pattern);
    CY_CHECK(source.layers[1].pattern);
    CY_CHECK_EQ(source.materials[0].texture, 1U);
    CY_CHECK_EQ(source.materials[0].normal, 2U);
    CY_CHECK_EQ(source.materials[0].data, 3U);
    CY_CHECK_EQ(source.materials[1].texture, 0U);
    CY_CHECK_EQ(source.materials[1].normal, kNoTexture);
    CY_CHECK_EQ(source.materials[1].data, kNoTexture);

    // One texel of bytes 51, 102, 204, as `decode_image` hands it on: read as sRGB.
    const auto linear = [](u32 byte) {
        const f32 value = static_cast<f32>(byte) / 255.0F;
        return value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
    };
    Image image;
    image.width = 1;
    image.height = 1;
    image.linear.assign(1, Vec3{linear(51), linear(102), linear(204)});
    const auto bytes = [&](TextureUse use) { return content_texture(image, use).pixels; };
    CY_CHECK((bytes(TextureUse::Colour) == std::vector<u8>{51, 102, 204, 255}));
    // REGRESSION: the ground's normals hold 255 for z, which a mesh material read as no slope. It
    // is worked out from the two that are kept, whatever the image says: sqrt(1 - 0.6^2 - 0.2^2).
    CY_CHECK((bytes(TextureUse::Normal) == std::vector<u8>{51, 153, 226, 255}));
    CY_CHECK((bytes(TextureUse::Data) == std::vector<u8>{102, 51, 204, 255}));
    CY_CHECK(content_texture(image, TextureUse::Colour).srgb);
    CY_CHECK_FALSE(content_texture(image, TextureUse::Data).srgb);

    // A material that meets the ground says so in the source, and the package keeps it.
    MapSource meeting;
    CY_REQUIRE(parse_map_source("map \"x\"\nlayer 0 a 1 1 1 noise 1 0\n"
                                "material rock 1 1 1 1 0 meets-ground\nmaterial wall 1 1 1 1 0\n",
                                meeting, line)
                   .has_value());
    MapLayout standing;
    standing.materials = meeting.materials;
    std::vector<u8> kept;
    encode_layout(standing, kept);
    MapLayout read;
    CY_REQUIRE(decode_layout(cy::Span<const u8>(kept.data(), kept.size()), read).has_value());
    CY_REQUIRE_EQ(read.materials.size(), std::size_t{2});
    CY_CHECK(read.materials[0].meets_ground);
    CY_CHECK_FALSE(read.materials[1].meets_ground);

    // A layout naming a normal the package lacks is refused.
    MapLayout layout;
    layout.materials.resize(1);
    layout.materials[0].normal = 0;
    std::vector<u8> payload;
    encode_layout(layout, payload);
    MapLayout out;
    CY_CHECK_FALSE(decode_layout(cy::Span<const u8>(payload.data(), payload.size()), out));
}

CY_TEST_CASE("samples/13-rts-api map: scanned rocks keep the bounds of the shapes they replace") {
    // The bounds are what collides, bounces light and clears the grass: a map takes the scans up
    // without moving any of it.
    MapLayout layout;
    for (const char* name :
         {"terrain",  "stone_wall", "plaster", "roof_copper", "roof_wood",   "thatch",
          "wood",     "wood_dark",  "bark",    "leaves_oak",  "leaves_pine", "bush",
          "rock",     "gold",       "iron",    "cloth",       "team",        "skin",
          "trousers", "straw",      "crop",    "beacon",      "water"}) {
        MapMaterial material;
        material.name = name;
        layout.materials.push_back(material);
    }
    const std::vector<u8> bytes =
        file_bytes(std::string(CY_RTS_MAP_CONTENT_ROOT) + "/content/rocks/rocks.rockset");
    RockSet rocks;
    CY_REQUIRE(decode_rock_set(cy::Span<const u8>(bytes.data(), bytes.size()), rocks).has_value());
    MapContent small;
    CY_REQUIRE(cooks(quick_cook(CY_RTS_SMALL_MAP_SOURCE, nullptr), small));
    MeshLibrary shapes;
    MeshLibrary scans;
    const Vec3 water{0.0F, -1.0F, 0.0F};
    CY_REQUIRE(build_mesh_library(layout, small.terrain, water, nullptr, shapes).has_value());
    CY_REQUIRE(build_mesh_library(layout, small.terrain, water, &rocks, scans).has_value());

    CY_REQUIRE_EQ(shapes.meshes.size(), scans.meshes.size());
    for (std::size_t index = 0; index < shapes.meshes.size(); ++index) {
        const MeshRange& shape = shapes.meshes[index];
        const MeshRange& scan = scans.meshes[index];
        CY_CHECK_LT(cy::length(shape.min - scan.min), 1e-3F);
        CY_CHECK_LT(cy::length(shape.max - scan.max), 1e-3F);
        CY_CHECK_EQ(shapes.parts[shape.first_part].material, scans.parts[scan.first_part].material);
        const bool rock = shape.name == "gold_mine" || shape.name == "gold_rock" ||
                          shape.name == "rock_pile" || shape.name == "outcrop" ||
                          shape.name == "boulder";
        CY_CHECK_EQ(rock, shape.vertex_count != scan.vertex_count);
    }
    // The pile is all rock, so all of it can meet the ground.
    const MeshRange& pile = scans.meshes[scans.find("rock_pile")];
    CY_REQUIRE_EQ(pile.part_count, 1U);
    CY_CHECK_EQ(scans.parts[pile.first_part].material, layout.material("rock"));

    // Whole, facing out and shared: every index inside its mesh, every normal a unit one on its
    // triangle's own side for all but the odd sliver.
    const MeshRange& outcrop = scans.meshes[scans.find("outcrop")];
    const MeshPart& part = scans.parts[outcrop.first_part];
    CY_CHECK_LT(outcrop.vertex_count, part.index_count / 2U);
    u32 facing = 0;
    for (u32 at = 0; at < part.index_count; at += 3) {
        Vec3 corner[3];
        Vec3 normal{0.0F, 0.0F, 0.0F};
        for (u32 k = 0; k < 3U; ++k) {
            const u32 vertex = scans.indices[part.first_index + at + k];
            CY_REQUIRE(vertex < outcrop.vertex_count);
            corner[k] = scans.positions[outcrop.first_vertex + vertex];
            normal = normal + scans.normals[outcrop.first_vertex + vertex];
        }
        facing += cy::dot(cy::cross(corner[1] - corner[0], corner[2] - corner[0]), normal) > 0.0F
                      ? 1U
                      : 0U;
    }
    CY_CHECK_GT(facing * 100U, part.index_count / 3U * 98U);

    // A set without a rock the kit uses is refused.
    rocks.rocks.pop_back();
    CY_CHECK_NE(
        refusal(build_mesh_library(layout, small.terrain, water, &rocks, scans)).find("rock set"),
        std::string::npos);
}

CY_TEST_CASE("samples/13-rts-api map: a damaged rock set is refused") {
    const std::vector<u8> whole =
        file_bytes(std::string(CY_RTS_MAP_CONTENT_ROOT) + "/content/rocks/rocks.rockset");
    const auto refuses = [](const std::vector<u8>& bytes, const char* says) {
        RockSet out;
        const cy::Status read =
            decode_rock_set(cy::Span<const u8>(bytes.data(), bytes.size()), out);
        return refusal(read).find(says) != std::string::npos;
    };
    CY_REQUIRE(whole.size() > 100U);
    const auto with = [&](std::size_t at, u8 value) {
        std::vector<u8> changed = whole;
        changed.at(at) = value;
        return changed;
    };
    CY_CHECK(refuses(with(0, 'X'), "not a rock set"));
    CY_CHECK(refuses({}, "not a rock set"));
    CY_CHECK(refuses(with(8, 0xFF), "past its bound"));
    for (const std::size_t size : {std::size_t{20}, std::size_t{40}}) {
        CY_CHECK(refuses({whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size)},
                         "truncated"));
    }
    std::vector<u8> bytes = whole;
    bytes.pop_back();
    CY_CHECK(refuses(bytes, "truncated"));
    bytes = whole;
    bytes.push_back(0);
    CY_CHECK(refuses(bytes, "after its end"));
    // The first rock's first level: its range is at 32, after the magic, the count, the name and
    // the number of levels.
    CY_CHECK(refuses(with(35, 0xFF), "outside its set"));
    CY_CHECK(refuses(with(44, 1), "not made of triangles"));
    CY_CHECK(refuses(with(whole.size() - 1U, 0xFF), "past its vertices"));
}

CY_TEST_CASE("samples/13-rts-api map: a malformed source fails at its line") {
    struct Case {
        const char* text;
        u32 line;
        const char* says;
    };
    const Case cases[] = {
        {"map \"x\"\nlayer 0 grass 0.3 0.4 0.2 noise 3 0.3\nbogus 1\n", 3, "unknown statement"},
        {"map \"x\"\nlayer 1 grass 0.3 0.4 0.2 noise 3 0.3\n", 2, "index order"},
        {"map \"x\"\nlayer 0 grass 0.3 0.4 0.2 noise 3 0.3\nroad 4 3 : 0 0 1 1\n", 3,
         "layer is not declared"},
        {"map \"x\"\nlayer 0 grass 0.3 0.4 0.2 noise 3 0.3\nmound 1 2 zero 4\n", 3, "number"},
        {"map \"x\"\nlayer 0 a 1 1 1 noise 1 0\nmaterial m 1 1 1 0.5 0 texture none\n", 3,
         "texture that is not declared"},
        {"map \"x\"\nlayer 0 a 1 1 1 noise 1 0\nmaterial m 1 1.5 1 0.5 0\n", 3, "above one"},
        {"map \"x\"\ntexture a c.png n.png\n", 2, ""},
        {"map \"x\"\nlayer 0 a 1 1 1 noise 1 0\nsurface 1 n.png d.png\n", 3,
         "layer is not declared"},
        {"map \"x\"\nlayer 0 a 1 1 1 noise 1 0\nsurface 0 n.png d.png\n", 3, "has no image"},
        {"map \"x\"\nart 0 2 1 c.png n.png d.png\n", 2, "layer is not declared"},
        {"map \"x\"\nrocks a.rockset\nrocks b.rockset\n", 3, "one rock set"},
        {"map \"x\"\npattern 0\n", 2, "layer is not declared"},
        {"map \"x\"\nlayer 0 a 1 1 1 noise 1 0\nart 0 0 1 c.png n.png d.png\n", 3, "above zero"},
        {"map \"x\"\nlayer 0 a 1 1 1 noise 1 0\nart 0 2 1 c.png n.png d.png\n"
         "art 0 2 1 c.png n.png d.png\n",
         4, "relief twice"},
    };
    for (const Case& item : cases) {
        MapSource source;
        u32 line = 0;
        const cy::Status parsed = parse_map_source(item.text, source, line);
        CY_CHECK_FALSE(parsed.has_value());
        CY_CHECK_EQ(line, item.line);
        CY_CHECK_NE(refusal(parsed).find(item.says), std::string::npos);
    }
}
