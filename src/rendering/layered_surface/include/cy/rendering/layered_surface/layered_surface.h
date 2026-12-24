// SPDX-License-Identifier: MIT
#pragma once
// A ground of many layers, at most four at a pixel: the table a shader reads it from, and the
// processor's own evaluation of it.
//
// `terrain` — "Terrain material layers" and "Material frequency separation". The shader half is
// `cy/layered_surface.slang`, function for function and in this file's order; its header states the
// table's words, what a pixel costs and why. `render.layered_surface` runs both over the same
// bytes.
//
// It is named for what it shades and not for terrain because `terrain` forbids a terrain-specific
// renderer: this is a surface function any mesh with a region-local position can use, and it links
// nothing of `cy::terrain`.
//
// WHY THE PROCESSOR EVALUATES IT AT ALL. It is the reference the device is held to, and it is how a
// cook, a test or a tool asks what a point of ground looks like without a device.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>

namespace cy::rendering::layered {

inline constexpr u32 kLayerTableMagic = 0x534C'5943U;  // "CYLS"
inline constexpr u32 kLayerTableVersion = 4;
inline constexpr u32 kLayerTableHeaderWords = 28;
inline constexpr u32 kLayerRecordWords = 9;
/// The most layers one region may declare, and the most one pixel samples.
inline constexpr u32 kMaxRegionLayers = 16;
inline constexpr u32 kLayersPerPixel = 4;
/// The most heights along an edge of the ground a table carries.
inline constexpr u32 kMaxGroundEdge = 4097;

/// What a quality tier switches off.
inline constexpr u32 kLayerNormalMaps = 1U << 0U;
inline constexpr u32 kLayerTilingBreak = 1U << 1U;
inline constexpr u32 kLayerSideProjection = 1U << 2U;
inline constexpr u32 kLayerWetShore = 1U << 3U;
inline constexpr u32 kLayerMeetsMeshes = 1U << 4U;
inline constexpr u32 kLayerAllFeatures = kLayerNormalMaps | kLayerTilingBreak |
                                         kLayerSideProjection | kLayerWetShore | kLayerMeetsMeshes;

/// `SurfaceReceiver::water` for ground with no water beside it.
inline constexpr f32 kNoWater = -1.0e9F;

/// A layer whose texture has a direction, such as furrows: the tiling break leaves it alone.
inline constexpr u32 kLayerKeepsPattern = 1U << 0U;

/// One layer of a region.
struct SurfaceLayer {
    /// Slots of the texture table: colour; a tangent normal's x and y; and roughness, occlusion
    /// and height.
    u32 colour_slot = 0;
    u32 normal_slot = 0;
    u32 data_slot = 0;
    /// Metres one repeat of the textures covers.
    f32 metres = 2.0F;
    f32 normal_strength = 1.0F;
    Vec3 tint{1.0F, 1.0F, 1.0F};
    u32 flags = 0;
};

/// The water beside a ground, and how far it wets it.
struct ShoreLook {
    /// How far above the water the ground is wet, in metres, where nothing makes the edge stray.
    f32 reach_metres = 0.35F;
    /// For water drawn as an opaque surface: how far below its own height the caller draws it. The
    /// ground between turns into the colour and roughness below, so the two meet without a line.
    /// Zero for water that shows the ground through it.
    f32 shallows_metres = 0.0F;
    Vec3 water_colour{0.05F, 0.17F, 0.22F};
    f32 water_roughness = 0.06F;
};

/// The ground's own heights, for a mesh that stands on it, and how the two meet.
struct GroundHeights {
    /// `edge * edge` heights over the region's square, row after row along x; empty for a ground no
    /// mesh meets. Read while the table is packed, and not after.
    Span<const u16> samples;
    u32 edge = 0;
    /// Metres between two of them.
    f32 spacing = 1.0F;
    /// What a stored zero and a stored 65535 stand for, in metres above the region's corner.
    f32 lowest = 0.0F;
    f32 highest = 1.0F;
    /// How far up a mesh the ground's look climbs, in metres, where nothing makes the edge stray.
    f32 reach_metres = 0.3F;
};

/// A region: its layer map and how its layers combine.
struct SurfaceRegion {
    /// Slots of the two layer-map textures, `Rgba8Unorm` and unfiltered: indices, and weights.
    u32 index_slot = 0;
    u32 weight_slot = 0;
    /// Texels along an edge of both maps, and metres along an edge of the square they cover.
    u32 map_edge = 0;
    f32 metres = 0.0F;
    /// How strongly height decides where two layers meet. Zero is a linear blend.
    f32 height_sharpness = 6.0F;
    u32 features = kLayerAllFeatures;
    /// How many repeats of a layer's textures lie between the centres of two cells of the tiling
    /// break. Smaller hides the repeat better and cuts what the texture draws into smaller pieces.
    f32 tiling_break_repeats = 0.75F;
    /// The two broad variations. The periods share no common multiple, for `FrequencyStack`'s
    /// reason.
    f32 macro_metres = 61.0F;
    f32 macro_amplitude = 0.10F;
    f32 meso_metres = 17.0F;
    f32 meso_amplitude = 0.06F;
    ShoreLook shore;
    GroundHeights ground;
};

/// Write the table `cy/layered_surface.slang` reads. Refuses a region with no layers, more than
/// `kMaxRegionLayers`, a layer map under two texels, a size or period that is not positive and
/// finite, or heights that are not a square of the edge they declare.
[[nodiscard]] Status pack_layer_table(const SurfaceRegion& region, Span<const SurfaceLayer> layers,
                                      Array<u32>& out) noexcept;

/// True when `words` is a table this version packed, whole.
[[nodiscard]] bool layer_table_valid(Span<const u32> words) noexcept;

/// Whether a valid table says where its ground meets a mesh: it has heights and the feature is on.
[[nodiscard]] bool layer_table_meets(Span<const u32> table) noexcept;

/// Where the processor's evaluation reads textures: `ICyLayerSource`'s two reads.
class LayerTextures {
public:
    LayerTextures() = default;
    LayerTextures(const LayerTextures&) = delete;
    LayerTextures& operator=(const LayerTextures&) = delete;
    virtual ~LayerTextures() = default;

    [[nodiscard]] virtual Vec4 map_texel(u32 slot, u32 x, u32 y) const noexcept = 0;
    [[nodiscard]] virtual Vec4 sample_grad(u32 slot, Vec2 uv, Vec2 ddx,
                                           Vec2 ddy) const noexcept = 0;
};

/// One RGBA8 texture with its mip chain, level 0 first and tightly packed. Non-owning.
struct TexelImage {
    Span<const u8> pixels;
    u32 width = 0;
    u32 height = 0;
    u32 mips = 0;
    bool srgb = false;
};

/// `LayerTextures` over images in memory: wrapping, trilinear, isotropic. Slot is the index.
class ImageLayerTextures final : public LayerTextures {
public:
    explicit ImageLayerTextures(Span<const TexelImage> images) noexcept : images_(images) {}

    [[nodiscard]] Vec4 map_texel(u32 slot, u32 x, u32 y) const noexcept override;
    [[nodiscard]] Vec4 sample_grad(u32 slot, Vec2 uv, Vec2 ddx, Vec2 ddy) const noexcept override;

private:
    Span<const TexelImage> images_;
};

/// The point to shade: metres from the region's corner, y up, and its screen derivatives.
struct SurfaceReceiver {
    Vec3 position;
    Vec3 normal{0.0F, 1.0F, 0.0F};
    Vec3 position_ddx;
    Vec3 position_ddy;
    /// The height of the water beside the ground, in `position`'s space.
    f32 water = kNoWater;
};

struct LayeredSurface {
    Vec3 albedo;
    f32 roughness = 1.0F;
    f32 occlusion = 1.0F;
    Vec3 normal;
    /// The layers' own height where they were sampled, in [0, 1].
    f32 height = 0.0F;
};

/// The planes a point is projected onto: 0 reads (z, y), 1 reads (x, z), 2 reads (x, y).
struct SurfaceProjection {
    u32 axis[2] = {1, 1};
    f32 weight[2] = {1.0F, 0.0F};
};

/// Each region layer's weight at a point, before the bound.
void layer_weights(Span<const u32> table, const LayerTextures& textures, Vec2 position,
                   f32 (&weights)[kMaxRegionLayers]) noexcept;

/// Keep the four strongest, summing to one, with no step where the fourth and fifth change places.
void bound_weights(f32 (&weights)[kMaxRegionLayers]) noexcept;

[[nodiscard]] SurfaceProjection project_surface(Vec3 normal, bool sides) noexcept;

/// The surface at a point. `table` must be valid (`layer_table_valid`).
[[nodiscard]] LayeredSurface evaluate_layered_surface(Span<const u32> table,
                                                      const LayerTextures& textures,
                                                      const SurfaceReceiver& receiver) noexcept;

/// The ground under a point: its height, and the way it faces.
struct GroundUnder {
    f32 height = 0.0F;
    Vec3 normal{0.0F, 1.0F, 0.0F};
};

/// `table` must carry heights (`layer_table_meets`).
[[nodiscard]] GroundUnder ground_under(Span<const u32> table, Vec2 position) noexcept;

/// A mesh's surface where it stands on the ground, and how much of it is the ground's.
struct MetSurface {
    LayeredSurface surface;
    f32 share = 0.0F;
};

/// `standing`, the mesh's own surface at the receiver, turning into the ground's toward its foot.
[[nodiscard]] MetSurface meet_ground(Span<const u32> table, const LayerTextures& textures,
                                     const SurfaceReceiver& receiver,
                                     const LayeredSurface& standing) noexcept;

}  // namespace cy::rendering::layered
