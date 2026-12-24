// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_RTS_MAP_GROUND_H
#define CY_SAMPLE_RTS_MAP_GROUND_H
// map_ground.h — what the ground of the map is made of at a point: which layers and how much of
// each, and the detail each layer has. The cook's two outputs for the ground — the baked albedo
// (map_cook.cpp) and the layer set (map_layers.cpp) — both ask here, so they cannot disagree about
// where a road ends.

#include <cy/core/base/expected.h>

#include <string>
#include <vector>

#include "map_format.h"
#include "map_source.h"

namespace sample::rts::map {

/// A whole file's bytes.
[[nodiscard]] cy::Status read_file(const std::string& path, std::vector<u8>& out);

/// Value noise in [0, 1] with a smoothstep between lattice points, `metres` a feature.
[[nodiscard]] f32 value_noise(f32 x, f32 z, f32 metres, u32 seed) noexcept;
/// `value_noise`'s lattice repeating every `period` cells along both axes: at (u, v) in repeats.
[[nodiscard]] f32 periodic_noise(f32 u, f32 v, u32 period, u32 seed) noexcept;

[[nodiscard]] f32 luminance(Vec3 c) noexcept;

/// A decoded content texture as linear RGB, for the bake's detail and for the package.
struct Image {
    u32 width = 0;
    u32 height = 0;
    std::vector<Vec3> linear;
    f32 mean_luminance = 1.0F;

    /// Bilinear, wrapped, at `u, v` in repeats.
    [[nodiscard]] Vec3 sample(f32 u, f32 v) const noexcept;
};
/// `image` as the package holds it for `use`: colour as it is, normals turned to rise against the
/// row, data reordered to glTF's occlusion, roughness and metalness.
[[nodiscard]] TextureData content_texture(const Image& image, TextureUse use);
[[nodiscard]] cy::Status decode_image(const std::string& path, Image& out, std::string& detail);

/// RGBA8 with a full box-filtered mip chain, averaged in linear light. `srgb` encodes the colour;
/// alpha is linear either way.
[[nodiscard]] TextureData encode_mips(u32 width, u32 height, const std::vector<cy::Vec4>& linear,
                                      bool srgb);

/// How a layer's detail is made, resolved once.
struct LayerBake {
    Vec3 colour;
    const Image* texture = nullptr;
    bool rows = false;
    f32 metres = 2.0F;
    f32 contrast = 0.3F;
};

/// Every source layer resolved against the decoded content textures, in layer order.
[[nodiscard]] cy::Status resolve_layers(const MapSource& source, const std::vector<Image>& images,
                                        std::vector<LayerBake>& out);

/// One layer's colour at a point, with its detail.
[[nodiscard]] Vec3 layer_colour(const LayerBake& layer, u32 index, f32 x, f32 z, u32 seed) noexcept;

/// Each layer's weight at a point: the painted texels, their edges warped, then rock where the
/// ground is steep and sand round the shore. Keeps scratch, so a pass over an image allocates once.
class GroundWeights {
public:
    GroundWeights(const MapSource& source, const TerrainData& terrain);

    /// The weights at a world position, one a source layer. Valid until the next call.
    [[nodiscard]] const std::vector<f32>& at(f32 x, f32 z) noexcept;

private:
    const MapSource* source_;
    const TerrainData* terrain_;
    std::vector<f32> weights_;
    std::vector<f32> corner_;
};

}  // namespace sample::rts::map

#endif  // CY_SAMPLE_RTS_MAP_GROUND_H
