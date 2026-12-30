// SPDX-License-Identifier: MIT
#pragma once
// Shadow maps of the point lamps, and which of the maps a frame draws again.
// `rendering-lighting-and-shadows` — "Point and spot shadow projection": a point light's is a cube
// of six faces, each with casters of its own.
//
// SIX TILES OF THE SPOTS' ATLAS, and not a cube array or two paraboloids. A tile is drawn by the
// pipelines that draw a spot's and the sun's, so a material's cut-outs, a plant's wind and a
// skinned mesh are in it as they are in those; it is read through the one texture the surfaces and
// the fog already read a spot's from. A cube array would be a binding of another kind in every
// program that is lit. Paraboloids bend a straight edge between two vertices: a wall of one quad
// would leave the place it stands in.
//
// WHICH LAMPS. A lamp that has a map keeps it, and where it is, for as long as it casts: with no
// more lamps than there is room for, nothing depends on the camera at all. Past that the ones that
// matter most by `light_importance` have them, a newcomer has to matter a good part more than the
// one it puts out, and the shadow of either fades: it does not go or come from one frame to the
// next.
//
// WHICH TILES ARE DRAWN. Only those something has changed in: the lamp, or what casts where the
// tile looks. The rest are KEPT, so a room of lamps that nothing moves in costs what reading the
// maps costs. `CasterWatch` says what changed. What moves by itself, a plant in the wind, has its
// tiles drawn in turns.
//
//     LampShadowMaps maps(allocator);
//     maps.plan(lights, {spots, count}, watch.changed(), watch.restless(), moment);
//     view.spot_shadow_casters = maps.casters();  upload.spot_shadows = maps.clips();
//     for (lamp : maps.lamps()) assembly.set_light_shadow_slot(lamp.light, lamp.cell);
//     write_lamp_shadows(slot, maps, upload.view);
//     map = atlas.declare(graph, recorder, maps, vertex_reads);

#include <cy/backends/rhi/types.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/shapes.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/culling/cull.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/spot_shadows.h>
#include <cy/servers/render/model.h>

namespace cy::rendering::pipeline {

/// The atlas: the spots' eight tiles in its first corner, where `SpotShadowAtlas` has them, and the
/// lamps' cells beside and below them, three tiles by two each.
inline constexpr u32 kLampAtlasWidth = 8192;
inline constexpr u32 kLampAtlasRow = 1024;
/// The lamps that matter most have the larger tiles.
inline constexpr u32 kLargeLampCells = 8;
inline constexpr u32 kLargeLampTile = 512;
inline constexpr u32 kSmallLampTile = 256;
/// A tile sees this many texels past its own quarter of the sphere on each side, so that a filter
/// at the edge between two tiles finds in the one what stands in the other. `kCyLampShadowGuard`.
inline constexpr u32 kLampShadowGuard = 4;
/// What stands nearer a lamp than this is its own housing. `kCyLampShadowNear`.
inline constexpr f32 kLampShadowNear = 0.1F;

/// Where a lamp's six tiles are.
struct LampCell {
    u32 x = 0;
    u32 y = 0;
    /// A tile's side, texels.
    u32 side = 0;
};

[[nodiscard]] constexpr LampCell lamp_cell(u32 cell) noexcept {
    constexpr u32 kSpots = kSpotShadowAtlasWidth;
    if (cell < kLargeLampCells) {
        return {kSpots + ((cell % 4U) * 3U * kLargeLampTile), (cell / 4U) * kLampAtlasRow,
                kLargeLampTile};
    }
    // Four beside the second row of large ones, and the rest in a row of their own.
    const u32 small = cell - kLargeLampCells;
    const u32 across = small < 4U ? 2U : 10U;
    const u32 at = small < 4U ? small : small - 4U;
    return {
        (at % across) * 3U * kSmallLampTile,
        (small < 4U ? kLampAtlasRow : 2U * kLampAtlasRow) + ((at / across) * 2U * kSmallLampTile),
        kSmallLampTile};
}

/// Face `face` of a cell: +x, -x, +y, -y, +z, -z.
[[nodiscard]] constexpr rhi::Rect2D lamp_tile(const LampCell& cell, u32 face) noexcept {
    return rhi::Rect2D{static_cast<i32>(cell.x + ((face % 3U) * cell.side)),
                       static_cast<i32>(cell.y + ((face / 3U) * cell.side)), cell.side, cell.side};
}

/// How many cells an atlas for `lamps` lamps has: 0, 4, 12 or 32.
[[nodiscard]] constexpr u32 lamp_cells_for(u32 lamps) noexcept {
    if (lamps == 0U) {
        return 0U;
    }
    if (lamps <= 4U) {
        return 4U;
    }
    return lamps <= 12U ? 12U : kMaxLampShadows;
}
[[nodiscard]] constexpr u32 lamp_atlas_height(u32 cells) noexcept {
    if (cells <= 4U) {
        return kLampAtlasRow;
    }
    return cells <= 12U ? 2U * kLampAtlasRow : 3U * kLampAtlasRow;
}

/// Whether a light is one of those that share the maps: a point light that casts and HAS A SIZE. A
/// point light without one is a point light as it was before there were maps, and shines through
/// everything.
[[nodiscard]] bool casts_lamp_shadow(const render::LightDescription& light) noexcept;

/// The lamps that cast into the picture and are not among `placed`: indices into `lights`, in its
/// order. They shine through what stands in their way.
struct LampShadow;
[[nodiscard]] Status lamps_without_map(Span<const render::LightDescription> lights,
                                       const Frustum& view, Span<const LampShadow> placed,
                                       Array<u32>& out) noexcept;

/// From space about the lamp (`origin` is where the lamp is in the space asked for) to face
/// `face`'s clip space, for tiles of `side` texels. Mirrored, as a spot's: `spot_shadow_of`.
[[nodiscard]] Mat4 lamp_face_clip(Vec3 origin, f32 range, u32 face, u32 side) noexcept;

/// One thing that casts, as `CasterWatch` compares it with the frame before.
struct Caster {
    /// Which it is. Two of the same are told apart by their content.
    u64 key = 0;
    /// What it is and how it stands: anything that changes when its shadow does.
    u64 content = 0;
    Aabb bounds = Aabb::empty();
    /// Moves by itself, all the time and a little.
    bool restless = false;
};

/// What changed among the things that cast since the frame before.
class CasterWatch {
public:
    explicit CasterWatch(Allocator& allocator) noexcept
        : now_(allocator),
          before_(allocator),
          came_(allocator),
          went_(allocator),
          changed_(allocator),
          restless_(allocator) {}

    void begin() noexcept;
    [[nodiscard]] Status add(const Caster& caster) noexcept;
    /// Compare. `changed` and `restless` are good until the next `begin`.
    [[nodiscard]] Status finish() noexcept;
    /// Where something was that is not now, or is that was not.
    [[nodiscard]] Span<const Aabb> changed() const noexcept { return changed_.span(); }
    [[nodiscard]] Span<const Aabb> restless() const noexcept { return restless_.span(); }

private:
    [[nodiscard]] Status note(const Caster& caster) noexcept;

    Array<Caster> now_;
    Array<Caster> before_;
    /// What is left of the two when what they begin with alike is taken away, sorted.
    Array<Caster> came_;
    Array<Caster> went_;
    Array<Aabb> changed_;
    Array<Aabb> restless_;
};

/// When and from where a frame is drawn.
struct ShadowMoment {
    Vec3 eye;
    Frustum view;
    /// Since the frame before. Zero or less for a frame that has none before it.
    f32 seconds = 0.0F;
    /// Whether the frame follows from the one before it. A shadow does not fade across a cut.
    bool cut = false;
};

/// A lamp that has a cell.
struct LampShadow {
    /// Its index in the light list of the plan.
    u32 light = 0;
    u32 cell = 0;
    Vec3 position;
    f32 range = 0.0F;
    /// The lamp's diameter, metres.
    f32 size = 0.0F;
    /// How much of the shadow is used.
    f32 strength = 1.0F;
};

/// Which lamps have maps, and which tiles of the atlas are drawn this frame.
class LampShadowMaps {
public:
    /// How many tiles with nothing in them but what moves by itself are drawn again in one frame.
    static constexpr u32 kRestlessTiles = 8;

    explicit LampShadowMaps(Allocator& allocator) noexcept
        : ranked_(allocator),
          lamps_(allocator),
          views_(allocator),
          casters_(allocator),
          clips_(allocator),
          drawn_(allocator) {}

    /// How many cells the atlas has. A change forgets what the tiles hold.
    void set_cells(u32 cells) noexcept;
    [[nodiscard]] u32 cells() const noexcept { return cells_; }
    /// The tiles hold nothing: the texture was made again, or a frame that drew them failed.
    void forget() noexcept;

    /// Give the lamps their cells and say which tiles to draw. `spots` are the frame's spot maps,
    /// tile for tile; theirs are kept in the same way.
    [[nodiscard]] Status plan(Span<const render::LightDescription> lights,
                              Span<const SpotShadow> spots, Span<const Aabb> changed,
                              Span<const Aabb> restless, const ShadowMoment& moment) noexcept;

    /// The lamps that have cells, in the order of the light list.
    [[nodiscard]] Span<const LampShadow> lamps() const noexcept { return lamps_.span(); }
    /// The tiles to draw: what each one takes, from camera-relative space to its clip space, and
    /// where it is in the atlas.
    [[nodiscard]] Span<const ShadowCullView> casters() const noexcept { return casters_.span(); }
    [[nodiscard]] Span<const Mat4> clips() const noexcept { return clips_.span(); }
    [[nodiscard]] Span<const rhi::Rect2D> tiles() const noexcept { return drawn_.span(); }
    /// Whether the atlas holds anything yet that a frame may read.
    [[nodiscard]] bool holds_anything() const noexcept { return holds_; }

private:
    struct Owner {
        u64 light = 0;
        bool taken = false;
        /// Going: the cell is another's as soon as the shadow has faded.
        bool leaving = false;
        f32 rank = 0.0F;
        f32 strength = 1.0F;
        u32 index = 0;
    };
    struct Tile {
        u64 content = 0;
        bool stale = true;
        bool restless = false;
        /// Whether somebody has it this frame. One that nobody has is not watched, so it is stale.
        bool held = false;
    };
    struct Ranked {
        u32 light = 0;
        f32 rank = 0.0F;
        bool seen = false;
        bool placed = false;
    };
    /// One tile somebody has this frame.
    struct View {
        u32 tile = 0;
        rhi::Rect2D rect;
        /// What it depends on besides what casts.
        u64 content = 0;
        Mat4 relative_to_clip;
        Frustum frustum;
        /// Whether anything it sees may be in the picture.
        bool wanted = false;
    };

    [[nodiscard]] Status rank(Span<const render::LightDescription> lights,
                              const ShadowMoment& moment) noexcept;
    void keep_owners(Span<const render::LightDescription> lights) noexcept;
    void place_newcomers(Span<const render::LightDescription> lights,
                         const ShadowMoment& moment) noexcept;
    void put_out_the_least(const ShadowMoment& moment) noexcept;
    void trade_sizes() noexcept;
    void fade(const ShadowMoment& moment) noexcept;
    [[nodiscard]] Status list_lamps(Span<const render::LightDescription> lights) noexcept;
    [[nodiscard]] Status list_views(Span<const render::LightDescription> lights,
                                    Span<const SpotShadow> spots,
                                    const ShadowMoment& moment) noexcept;
    void find_stale(const View& view, Span<const Aabb> changed, Span<const Aabb> restless) noexcept;
    [[nodiscard]] Status draw(const View& view) noexcept;
    [[nodiscard]] Status draw_stale(Span<const Aabb> changed, Span<const Aabb> restless) noexcept;
    [[nodiscard]] bool drawn_this_frame(const View& view) const noexcept;
    [[nodiscard]] Status draw_restless() noexcept;

    Array<Ranked> ranked_;
    Array<LampShadow> lamps_;
    Array<View> views_;
    Array<ShadowCullView> casters_;
    Array<Mat4> clips_;
    Array<rhi::Rect2D> drawn_;
    Owner owners_[kMaxLampShadows];
    Tile tiles_[kMaxLocalShadowViews];
    u32 cells_ = 0;
    /// The tile the turns of the restless ones go on from.
    u32 turn_ = 0;
    bool holds_ = false;
};

/// Have the frame's shaders read the maps, from the atlas bound at `texture_slot`.
void write_lamp_shadows(rhi::BindlessIndex texture_slot, const LampShadowMaps& maps,
                        FrameViewData& view) noexcept;

/// The texture the spots' and the lamps' maps are kept in.
class LampShadowAtlas {
public:
    LampShadowAtlas() = default;
    ~LampShadowAtlas();
    LampShadowAtlas(const LampShadowAtlas&) = delete;
    LampShadowAtlas& operator=(const LampShadowAtlas&) = delete;
    LampShadowAtlas(LampShadowAtlas&&) = delete;
    LampShadowAtlas& operator=(LampShadowAtlas&&) = delete;

    void destroy() noexcept;
    /// What it holds is not to be kept: the frame that drew into it failed.
    void forget() noexcept { written_ = false; }
    [[nodiscard]] bool created() const noexcept { return !view_.is_null(); }
    /// Hold `cells` lamps from now on: a texture of the size for them, made again when it is
    /// another. True when it was, and holds nothing then. With no frame in flight, before the view
    /// is bound.
    [[nodiscard]] Expected<bool, Error> make_room(rhi::Device& device, u32 cells) noexcept;
    [[nodiscard]] rhi::TextureViewHandle view() const noexcept { return view_; }
    [[nodiscard]] u32 height() const noexcept { return height_; }
    /// Device memory of the two targets, bytes.
    [[nodiscard]] u64 bytes() const noexcept;

    /// Declare the pass that draws the planned tiles, if there are any, and give the atlas to read.
    /// `maps` lives until the graph has run. As `SpotShadowAtlas::declare` otherwise.
    [[nodiscard]] ResourceId declare(RenderGraph& graph, FrameRecorder& recorder,
                                     const LampShadowMaps& maps,
                                     Span<const ResourceId> vertex_reads) noexcept;
    /// Device time of the newest frame known to have ended, milliseconds: 0 for one that drew no
    /// tile.
    [[nodiscard]] f64 device_ms() const noexcept;

private:
    [[nodiscard]] Status create_clear() noexcept;
    [[nodiscard]] Status create_targets(u32 height) noexcept;
    void destroy_targets() noexcept;
    static void record(const PassContext& context, void* user) noexcept;
    void draw(const PassContext& context) const noexcept;

    rhi::Device* device_ = nullptr;
    rhi::TextureHandle color_;
    rhi::TextureHandle depth_;
    rhi::TextureViewHandle view_;
    /// What empties a tile.
    rhi::ShaderModuleHandle clear_modules_[2];
    rhi::PipelineLayoutHandle clear_layout_;
    rhi::GraphicsPipelineHandle clear_;
    u32 height_ = 0;
    /// Whether the texture has been drawn into since it was made.
    bool written_ = false;
    bool first_ = false;
    bool idle_ = true;
    FrameTimestamps timer_;
    FrameRecorder* recorder_ = nullptr;
    const LampShadowMaps* maps_ = nullptr;
    ResourceId color_target_ = kInvalidResource;
    ResourceId depth_target_ = kInvalidResource;
};

}  // namespace cy::rendering::pipeline
