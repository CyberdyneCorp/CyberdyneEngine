// SPDX-License-Identifier: MIT
#pragma once
// The engine frame drawn from the editor's authoritative .cyworld.

#include "graph_surface.h"
#include "surface_programs.h"

#include <cy/backends/rhi/device.h>
#include <cy/core/assets/hash.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/core/values/asset_id.h>
#include <cy/rendering/assembly/frame_assembly.h>
#include <cy/rendering/gi/system.h>
#include <cy/rendering/graph/frame_timestamps.h>
#include <cy/rendering/lightmaps/gi_debug_overlay.h>
#include <cy/rendering/model_surface/model_surface.h>
#include <cy/rendering/pipeline/frame_recorder.h>
#include <cy/rendering/pipeline/material_textures.h>
#include <cy/rendering/pipeline/shadow_blocks.h>
#include <cy/rendering/pipeline/spot_shadows.h>
#include <cy/rendering/pipeline/sun_shadows.h>
#include <cy/servers/render/gizmo.h>
#include <cy/servers/render/server.h>
#include <cy/world/coordinates.h>
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
#    include <cy/rendering/particles/particle_renderer.h>
#    include <cy/vfx/runtime.h>
#endif

#include "animated_node.h"
#include "authored_bloom.h"
#include "authored_effects.h"
#include "authored_exposure.h"
#include "authored_fog.h"
#include "authored_gi.h"
#include "authored_lamp_shadows.h"
#include "authored_wind.h"
#include "frame_history.h"
#include "frame_overlay.h"
#include "ground_materials.h"
#include "model_materials.h"
#include "scene.h"
#include "terrain_detail.h"
#include "terrain_ground.h"
#include "under_water.h"
#include "world_view.h"

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace cy::vfx {
class SimulationWorld;
}

namespace cy::rendering::gi_gpu {
class GpuGiFrame;
}

namespace cy::terrain {
struct RegionSnapshot;
}

namespace cy::foliage {
class PaintedFoliage;
}

namespace cy::sample::editor_window {

class OceanPreview;
class WaterBodies;
class UnderWater;
struct ReflectedSky;
class PaintedPlants;
struct FoliageDrawn;
struct FoliageView;
class SkinnedCharacters;
class WindFieldPreview;

/// An object drawn with the error material, and why.
struct MaterialProblem {
    u64 identity = 0;
    std::string object;
    std::string material;
    const char* reason = "";

    friend bool operator==(const MaterialProblem&, const MaterialProblem&) = default;
};

/// A casting spot or lamp that got no shadow map, because the picture held more of them than a
/// frame has maps: it shines through what stands in its way.
struct UnshadowedSpot {
    u64 identity = 0;
    std::string object;
    /// A point light, and not a spot.
    bool lamp = false;
};
/// Which lights a frame has maps for, for the words that say so.
[[nodiscard]] constexpr const char* unshadowed_reason(const UnshadowedSpot& light) noexcept {
    return light.lamp ? "a frame has shadow maps for 32 point lights"
                      : "a frame has shadow maps for 8 spot lights";
}
static_assert(rendering::pipeline::kMaxLampShadows == 32 &&
              rendering::pipeline::kMaxSpotShadows == 8);

struct LightMarker {
    u64 identity = 0;
    render::LightKind kind = render::LightKind::Point;
    Vec3 position;
    Vec3 forward;
};

struct CameraMarker {
    u64 identity = 0;
    Vec3 position;
    Vec3 forward;
};

/// A node's model drawn once more in one frame, wherever the node is and whether or not it is
/// shown.
struct FlownNode {
    /// The same thing's in every frame, for what it moved by since the last one.
    u64 key = 0;
    u64 node = 0;
    Mat4 placed;
};

/// A skinned character the engine evaluated, for the frame to draw: its mesh in the bind pose and
/// this frame's skinning matrices. The animation panel's preview (#29) is one: the matrices are
/// `editor::AnimationPreview::skinning_matrices()`, so the frame draws exactly the pose the engine
/// evaluated.
struct SkinnedPreview {
    /// Names the mesh. A new identity replaces the mesh; the same one keeps it uploaded.
    u64 mesh_identity = 0;
    Span<const Vec3> positions;
    Span<const Vec3> normals;
    /// Four joint indices and four weights per vertex.
    Span<const u16> joints;
    Span<const f32> weights;
    Span<const u32> indices;
    /// One matrix per joint: `model * inverse bind`.
    Span<const Mat4> matrices;
    /// Where the character stands in the world.
    Vec3 position;
};

/// What the last frame drew the terrain as.
struct TerrainDrawn {
    /// Tiles covering the terrain, at every level.
    u32 tiles = 0;
    /// Those the camera sees, their triangles, and the ones only the shadow map needs.
    u32 seen = 0;
    u64 triangles = 0;
    u32 shadow_only = 0;
};

class AuthoredFrame {
public:
    AuthoredFrame(Allocator& allocator, rhi::Device& device) noexcept;
    ~AuthoredFrame();

    AuthoredFrame(const AuthoredFrame&) = delete;
    AuthoredFrame& operator=(const AuthoredFrame&) = delete;

    /// Read the ground materials from `root`/content and the cooked plants from the file `plants`,
    /// and nowhere else. For a game, whose content is its installation's; the editor finds its own.
    /// Before `initialize`.
    void use_engine_content(const std::string& root, std::string plants);
    [[nodiscard]] Status initialize(u32 width, u32 height, const char* project,
                                    bool temporal = true, bool capture_motion = false) noexcept;
    /// Something drawn over every frame from the next, in the order added; borrowed.
    [[nodiscard]] Status add_overlay(FrameOverlay& overlay) noexcept;
    [[nodiscard]] Status prepare_world(const scene::serialization::World& world) noexcept;
    /// Read again what an import has replaced since it was read: a model's materials, textures and
    /// geometry. Asked every frame it looks at the files twice a second. A game does not ask.
    [[nodiscard]] Status take_up_imports() noexcept;
    /// The terrain the editor is authoring, as the engine's terrain module meshed it for
    /// `terrain.evaluate`, `metres` along an edge, drawn at every node carrying `TerrainAuthoring`.
    /// Null draws none; a generation already uploaded costs nothing.
    ///
    /// The first such node is drawn from its painted layers (`TerrainGround`): the texels the
    /// snapshot holds, and what the node's `TerrainMaterialLayer` children say each layer looks
    /// like. `terrain_layers()` says when it is not, and why.
    [[nodiscard]] Status set_terrain(const terrain::RegionSnapshot* snapshot, f32 metres,
                                     u64 generation) noexcept;
    /// How far a drawn terrain tile may be from the full-detail surface.
    void set_terrain_detail(const terrain::DetailPolicy& policy) noexcept {
        terrain_detail_.set_policy(policy);
    }
    [[nodiscard]] const TerrainDrawn& terrain_drawn() const noexcept { return terrain_drawn_; }
    /// What `editor::FoliagePreview` placed on the terrain, or null for nothing, with its species'
    /// keys. Read until the next call. A plant that cannot be drawn is reported and left out.
    [[nodiscard]] Status set_foliage(const foliage::PaintedFoliage* painted,
                                     Span<const std::string> keys) noexcept;
    [[nodiscard]] const FoliageDrawn& foliage_drawn() const noexcept;
    /// How the next frames shade the terrain's layers. A picture setting; `High` by default.
    void set_terrain_tier(rendering::layered::GroundTier tier) noexcept;
    /// What the last frame drew the terrain with.
    [[nodiscard]] rendering::layered::GroundChoice terrain_layers() const noexcept;
    /// How many terrain layers' textures have been sent to the device.
    [[nodiscard]] u32 terrain_texture_uploads() const noexcept;
    /// The device memory those textures take, all their levels.
    [[nodiscard]] u64 terrain_texture_bytes() const noexcept;
    /// Send terrain layers as a device without block compression takes them. Before the first is
    /// drawn: one already sent stays as it is.
    void set_terrain_uncompressed(bool uncompressed) noexcept;
    /// Compile graph materials away from the frame from now on: an object keeps its last look until
    /// its new one is ready. Off by default, so the first frame of a world is a whole one.
    void compile_materials_in_background(bool background) noexcept {
        surface_programs_.set_background(background);
    }
    /// Wait for the compiles begun. The next `render` draws them.
    void finish_materials() noexcept { surface_programs_.finish(); }
    [[nodiscard]] bool compiling_materials() const noexcept {
        return surface_programs_.compiling();
    }
    /// How many graphs have been compiled: one for each distinct text, not for each object.
    [[nodiscard]] u32 materials_compiled() const noexcept { return surface_programs_.compiles(); }
    /// The objects whose material could not be drawn, as the last `render` or `prepare_world` found
    /// them. They are magenta; everything else is as it should be.
    [[nodiscard]] Span<const MaterialProblem> material_problems() const noexcept {
        return {material_problems_.data(), material_problems_.size()};
    }
    /// How many textures the materials hold on the device.
    [[nodiscard]] usize resident_textures() const noexcept { return texture_contents_.size(); }
    /// Every spot light that has gone without a shadow map in a frame of this object's, each once,
    /// in the order it first did.
    [[nodiscard]] Span<const UnshadowedSpot> unshadowed_spots() const noexcept {
        return {unshadowed_spots_.data(), unshadowed_spots_.size()};
    }
    [[nodiscard]] Status preview(std::string_view reference,
                                 std::string_view canonical_graph) noexcept;
    /// Draw `preview` from the next frame on, posed by its matrices; null draws none. Refused on a
    /// device whose skinned pipelines have not run: only Vulkan has drawn them (issue #76).
    [[nodiscard]] Status set_skinned_preview(const SkinnedPreview* preview) noexcept;
    /// Whether this frame can draw a skinned preview at all.
    [[nodiscard]] bool skinned_preview_supported() const noexcept { return skinned_supported_; }
    /// The skinned draws the last frame recorded, over every pass that drew them.
    [[nodiscard]] u32 skinned_draws() const noexcept;
    /// Name the camera the next frames look through. A new name is a camera cut: the frame after it
    /// takes nothing from the frames before.
    void look_through(u64 identity) noexcept { view_identity_ = identity; }
    /// The `Camera` of the world that the next pictures are seen through, 0 for its first: they
    /// have its depth of field and motion blur. None for a view that is not the world's own, as the
    /// one it is edited in.
    void see_as(std::optional<u64> camera) noexcept { effects_.look_through(camera); }
    /// The world is being played, so its objects come, go and change colour as a matter of course.
    /// While it is authored each of those drops the history, so that an edit is seen at once; in a
    /// game that would shake the whole picture each time a soldier is trained.
    void set_playing(bool playing) noexcept { playing_ = playing; }
    /// Whether the last frame took nothing from the ones before it, for whatever reason. A still
    /// view must not, or it shows the anti-aliasing's camera jitter as a shake.
    [[nodiscard]] bool history_dropped() const noexcept { return history_dropped_; }
    /// Draw these nodes, and those below them that share their mesh, as they are posed, from the
    /// next frame on; the rest as they were cooked. None of them on a device without the skinned
    /// pipelines: they stand at rest.
    void set_animated_nodes(Span<const AnimatedNode> nodes);
    /// Leave these nodes out of the next frames, by identity in ascending order. Not what is below
    /// them, which is named itself. None, as it begins.
    void set_hidden_nodes(Span<const u64> identities);
    /// What the pictures leave out, for whatever else must not give it away: the light, first.
    [[nodiscard]] Span<const u64> hidden_nodes() const noexcept {
        return {hidden_.data(), hidden_.size()};
    }
    /// Draw these too from the next frame on.
    void set_flown(Span<const FlownNode> flown);
    /// The decals of a playing game, from the next frame on until it says otherwise.
    void place_decals(Span<const effects::PlacedDecal> placed) { effects_.place_decals(placed); }
    /// The characters the last frame posed.
    [[nodiscard]] u32 characters() const noexcept;
    [[nodiscard]] Status render(const scene::serialization::World& world,
                                const first_light::Camera& camera, bool editor_lighting = true,
                                const vfx::SimulationWorld* preview = nullptr,
                                std::optional<f32> time_seconds = std::nullopt,
                                const vfx::SimulationWorld* scene_vfx = nullptr) noexcept;
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    [[nodiscard]] const rendering::particles::ParticleReport& vfx_particle_report() const noexcept {
        return vfx_renderer_.report();
    }
    [[nodiscard]] Span<const rendering::particles::ParticleInstance> vfx_records() const noexcept {
        return vfx_records_.span();
    }
#endif
    /// The last frame in the host's memory; empty when `keep_pixels(false)`.
    [[nodiscard]] Span<const u32> pixels() const noexcept { return pixels_.span(); }
    /// Whether the next frames are copied back for `pixels()`, as they are by default. What only
    /// shows `output()` has no use for the copy.
    void keep_pixels(bool kept) noexcept { pixels_kept_ = kept; }
    /// What the last frame recorded: draws, draw calls and passes.
    [[nodiscard]] const rendering::pipeline::RecorderReport& recorded() const noexcept {
        return recorder_.report();
    }
    /// The last frame on the device, sRGB, left as a `TransferSource`: what a window presents.
    [[nodiscard]] rhi::TextureHandle output() const noexcept { return output_; }
    /// Packed RG16 motion values from the prepass when temporal rendering is enabled.
    [[nodiscard]] Span<const u32> motion_texels() const noexcept { return motion_texels_.span(); }
    [[nodiscard]] Status publish(const first_light::Camera& camera,
                                 Array<render::GpuInstance>& instances,
                                 Array<render::DrawItem>& draws) const noexcept;
    [[nodiscard]] bool pivot_for(u64 identity, Vec3& pivot) const noexcept;
    /// Where those of `identities` that this frame has stand in the world, in the order given.
    ///
    /// Without the ones that have no `Transform`, which no gizmo moves — unless none has one.
    void gizmo_objects(Span<const u64> identities, std::vector<render::GizmoObject>& out) const;
    /// Inspect the prior camera-relative placement bound for a graph material on this entity.
    [[nodiscard]] bool previous_material_transform(
        u64 identity, rendering::pipeline::InstanceTransform& out) const noexcept;
    [[nodiscard]] Span<const LightMarker> light_markers() const noexcept {
        return {light_markers_.data(), light_markers_.size()};
    }
    [[nodiscard]] Span<const CameraMarker> camera_markers() const noexcept {
        return {camera_markers_.data(), camera_markers_.size()};
    }
    [[nodiscard]] first_light::Camera framing(const first_light::Camera& fallback) const noexcept;
    /// Draw a GI debug view over the next frames: `texels` (`width * height`, `Rgba8Unorm`, alpha
    /// zero where the view draws nothing, the frame's own size) through the forward frame's GI
    /// overlay (`lightmaps::write_gi_debug_view`). `DebugViewMode::Off`, or any mode that is not a
    /// GI view, draws none and leaves the frame what it was. Call it outside a frame.
    [[nodiscard]] Status set_gi_overlay(render::DebugViewMode mode, Span<const u32> texels,
                                        u32 width, u32 height) noexcept;
    [[nodiscard]] render::DebugViewMode gi_overlay_mode() const noexcept { return gi_mode_; }
    /// Light the next frames with `gi`'s system on the device (`gi_gpu::GpuGiFrame`): the Lit view
    /// takes its indirect light where the system's mode admits it, and the device draws the GI
    /// views `set_device_gi_view` asks for. Null, the default, lights the frame as it always was,
    /// byte for byte. A new generation makes the device half again over the rebuilt system without
    /// touching the old one, which is gone. Call it outside a frame.
    [[nodiscard]] Status set_global_illumination(const AuthoredGi* gi) noexcept;
    [[nodiscard]] bool global_illumination() const noexcept { return gi_system_ != nullptr; }
    /// Whether this device can draw the GI at all: Vulkan — the backend it has run on — with
    /// compute and a shader format the GI ships.
    [[nodiscard]] bool global_illumination_supported() const noexcept;
    /// Draw GI view `mode` on the device over the next frames, or none for any mode that is not a
    /// GI view. Refused (`Unsupported`) for a view the device does not draw for this system — the
    /// caller draws it on the host through `set_gi_overlay` — and without
    /// `set_global_illumination`.
    [[nodiscard]] Status set_device_gi_view(render::DebugViewMode mode) noexcept;
    [[nodiscard]] render::DebugViewMode device_gi_view() const noexcept { return gi_device_mode_; }
    /// The last frame: its wall time from begin to readback, and the GI's device time in it — the
    /// resolve, the card shading and the probe gather.
    [[nodiscard]] f64 last_frame_ms() const noexcept { return last_frame_ms_; }
    [[nodiscard]] f64 gi_device_ms() const noexcept;
    /// The device's half of the GI, for what its stages take; null where nothing is lit by it.
    [[nodiscard]] const rendering::gi_gpu::GpuGiFrame* gi_frame() const noexcept {
        return gi_frame_.get();
    }
    /// The last frame's opaque pass on the device, or zero without timestamps.
    [[nodiscard]] f64 opaque_device_ms() const noexcept;
    /// Time every pass of the frames from here on, together. Off, no frame has a pass for it.
    void time_frames(bool timed) noexcept;
    /// What the device spent on the last frame, first pass to last, or zero where nothing timed it.
    [[nodiscard]] f64 frame_device_ms() const noexcept;
    /// And of its see-through pass, or zero in a world with nothing seen through.
    [[nodiscard]] f64 glass_device_ms() const noexcept;
    /// Device time of the newest frame's spot shadow maps, milliseconds; 0 for none.
    [[nodiscard]] f64 spot_shadow_device_ms() const noexcept { return spot_atlas_.device_ms(); }
    /// The shadow maps of the point lamps, and of the spots while there is one of those.
    [[nodiscard]] const AuthoredLampShadows& lamp_shadows() const noexcept { return lamp_shadows_; }
    /// The sun's shadow maps of the last frame: how they were fitted, their device time in the
    /// newest frame known to have ended and the memory they take.
    [[nodiscard]] const rendering::SunShadowFit& sun_shadows() const noexcept { return sun_fit_; }
    /// Draw every caster into every map of the sun, also where nobody sees its shadow: what the
    /// picture is compared with.
    void cast_everything(bool all) noexcept { cast_everything_ = all; }
    [[nodiscard]] f64 sun_shadow_device_ms() const noexcept {
        return sun_atlas_.device_ms() + sun_blocks_.device_ms();
    }
    [[nodiscard]] u64 sun_shadow_bytes() const noexcept {
        return sun_atlas_.bytes() + sun_blocks_.bytes();
    }
    /// The last frame's fog: whether it had any, what the world says of it, and what it cost.
    [[nodiscard]] const AuthoredFog& fog() const noexcept { return fog_; }
    /// The lakes the last frame's world had, or null.
    [[nodiscard]] const WaterBodies* waters() const noexcept { return waters_.get(); }
    /// The water that the last frame's camera was in, or nothing.
    [[nodiscard]] const std::optional<InWater>& in_water() const noexcept { return in_water_; }
    [[nodiscard]] const AuthoredExposure& exposure() const noexcept { return exposure_; }
    /// The last frame's bloom: whether it had any, what the world says of it, and what it cost.
    [[nodiscard]] const AuthoredBloom& bloom() const noexcept { return bloom_; }
    /// The scale and sharpness a player set, in place of the world's, from the next frame on.
    void prefer_upscaling(const effects::UpscaleChoice& choice) noexcept {
        effects_.prefer(choice);
    }
    /// The picture's own rows.
    [[nodiscard]] u32 height() const noexcept { return height_; }
    /// The size the last frame's scene was drawn at: the picture's, unless it was upscaled.
    [[nodiscard]] u32 scene_width() const noexcept { return assembly_.render_width(); }
    [[nodiscard]] u32 scene_height() const noexcept { return assembly_.render_height(); }
    /// The last frame's other effects (samples/effects): which of them it had.
    [[nodiscard]] const effects::AuthoredEffects& effects() const noexcept { return effects_; }
    /// The flat ambient radiance the frame shades with where nothing replaces it: the sky's, and
    /// the Editor view's studio fill. What the GI's sky is set to, so the GI that replaces the
    /// ambient holds the same light for an open surface and the bounce and occlusion besides.
    [[nodiscard]] Vec3 ambient_radiance(bool editor_lighting) const noexcept;
    /// The Editor view's flat light, which no game has. A world that sets its exposure and has
    /// lights is seen without it, as its game is.
    [[nodiscard]] f32 studio_fill() const noexcept;
    /// How many steps of the output the resolve dithers over. Fog is the smoothest thing a frame
    /// draws, and a dark sky of it shows every step.
    [[nodiscard]] f32 dither_steps() const noexcept { return fog_.active() ? 1.0F : 0.0F; }
    [[nodiscard]] static bool scene_camera(const scene::serialization::World& world, u64 identity,
                                           first_light::Camera& camera) noexcept;

private:
    struct Mesh;
    struct Instance;
    struct Skinned;
    struct Readback;
    struct MaterialVariant;
    struct ObjectParameters;
    struct GraphFile {
        std::string text;
        GraphSurface surface;
    };
    struct CloudPreview;

    [[nodiscard]] Status resolve_meshes(const scene::serialization::World& world) noexcept;
    [[nodiscard]] Status load_mesh(const std::string& reference) noexcept;
    [[nodiscard]] Expected<u32, Error> material_slot(const scene::serialization::World& world,
                                                     const scene::serialization::WorldNode& node,
                                                     const std::string& reference) noexcept;
    [[nodiscard]] Expected<u32, Error> graph_material_slot(
        const scene::serialization::World& world, const scene::serialization::WorldNode& node,
        const std::string& reference, const std::string& key, u32 slot, bool new_slot) noexcept;
    [[nodiscard]] Expected<u32, Error> cooked_material_slot(const std::string& reference) noexcept;
    [[nodiscard]] Expected<rhi::BindlessIndex, Error> texture_slot(AssetId identity) noexcept;
    // Imported materials: model_materials.cpp.
    [[nodiscard]] static u32 material_capacity() noexcept;
    [[nodiscard]] Status find_map_offsets() noexcept;
    [[nodiscard]] Status write_cooked_material(u32 slot,
                                               const import::StandardMaterial& material) noexcept;
    [[nodiscard]] Status write_cooked_map(u32 slot, usize map, const import::StandardMapLink& link,
                                          rendering::model::MapTraits& traits) noexcept;
    [[nodiscard]] Status place_models(u32 frame_slot) noexcept;
    // See-through imported models: authored_glass.cpp.
    /// Move what is seen through to the transparent layer, and add what of it casts a shadow.
    void see_through_surfaces(std::vector<rendering::DrawSurface>& surfaces) const;
    /// Whether all of an object is, by the materials of its sections.
    [[nodiscard]] bool seen_through(const std::vector<u32>& materials) const noexcept;
    void attach_glass(rendering::assembly::FrameSinks& sinks) noexcept;
    static void record_glass(const rendering::PassContext& context, void* user) noexcept;
    void surround_glass(bool editor_lighting) noexcept;
    void drop_texture(AssetId identity) noexcept;
    /// Every material keeps its slot, and finds its textures again.
    void rewrite_cooked_materials() noexcept;
    /// Whether `reference` names a mesh that was read again.
    [[nodiscard]] Expected<bool, Error> reload_mesh(const std::string& reference) noexcept;
    /// A mesh's coarser triangles behind its own, for shadows that are small in their map.
    [[nodiscard]] static Status append_coarse(Mesh& mesh, Array<u32>& indices) noexcept;
    /// How large a texel of the shadow map being drawn is where `caster` stands, metres; 0 for the
    /// passes that draw what is seen.
    [[nodiscard]] f32 drawn_shadow_texel(const Instance& caster) const noexcept;
    /// Those triangles instead of `count` from `first`, where the map does not show the difference.
    void coarsen(const Instance& caster, u32 surface, u32 material, u32& first,
                 u32& count) const noexcept;
    [[nodiscard]] Status upload_geometry() noexcept;
    /// Copy the tiles made since the generation on screen over a terrain mesh of the same size.
    [[nodiscard]] Status patch_terrain(Mesh& mesh, const terrain::RegionSnapshot& snapshot,
                                       f32 metres, u64 generation) noexcept;
    /// Choose each terrain's tiles for this camera and put them in the spatial index.
    [[nodiscard]] Status place_terrain(Vec3 eye, f32 pixels_per_radian) noexcept;
    void count_terrain() noexcept;
    [[nodiscard]] FoliageView foliage_view(const first_light::Camera& camera,
                                           f32 seconds) const noexcept;
    /// The plants' rows after the scene's, and whose each row is.
    [[nodiscard]] Status place_plants(const FoliageView& view, const Mat4& terrain) noexcept;
    /// The painted grass is lit as the terrain under it: by the record of a draw of it.
    void light_grass_as_terrain() noexcept;
    /// The tile of the terrain a spatial slot holds, or null.
    [[nodiscard]] const TerrainPatch* patch_at(u32 slot) const noexcept;
    void map_terrain_layers(const terrain::RegionSnapshot& snapshot, f32 metres) noexcept;
    [[nodiscard]] Status create_materials() noexcept;
    [[nodiscard]] Status create_material_variant_layout() noexcept;
    [[nodiscard]] Expected<const GraphFile*, Error> graph_file(
        const std::string& reference) noexcept;
    [[nodiscard]] Status prepare_graph_variant(u32 slot, std::string_view source,
                                               const ObjectParameters& object) noexcept;
    [[nodiscard]] Status create_variant_buffers(MaterialVariant& variant) noexcept;
    [[nodiscard]] Status write_material_block(const MaterialVariant& variant,
                                              const ObjectParameters& object) noexcept;
    [[nodiscard]] MaterialVariant* variant_of(u32 slot) noexcept;
    [[nodiscard]] const MaterialVariant* variant_of(u32 slot) const noexcept;
    [[nodiscard]] Status ensure_wind_field() noexcept;
    /// Whether the field that materials read their wind from is this place's and this wind's.
    [[nodiscard]] bool wind_field_fits() const noexcept;
    [[nodiscard]] Status bind_graph_variants(u32 frame_slot) noexcept;
    void release_graph_variant(MaterialVariant& variant) noexcept;
    [[nodiscard]] Status build_instances(const scene::serialization::World& world, Vec3 eye,
                                         bool editor_lighting = true) noexcept;
    /// Drop the history when the objects drawn are not the last frame's.
    [[nodiscard]] Status cut_on_changed_objects(Vec3 eye) noexcept;
    /// The light `node` is, and the markers of a light or a camera.
    [[nodiscard]] Status append_lights(const scene::serialization::World& world,
                                       const scene::serialization::WorldNode& node,
                                       const Mat4& matrix) noexcept;
    /// Reads the materials of a node that is not shown, so that the first copy a game makes of it
    /// is drawn without a wait.
    void prepare_hidden(const scene::serialization::World& world,
                        const scene::serialization::WorldNode& node) noexcept;
    /// `identity` is the drawn thing's: the node's own, but for one that is flown.
    [[nodiscard]] Status append_instance(const scene::serialization::World& world,
                                         const scene::serialization::WorldNode& node, u64 identity,
                                         const Mat4& matrix, Vec3 eye,
                                         const AnimatedNode* animated) noexcept;
    [[nodiscard]] Status append_flown(const scene::serialization::World& world, Vec3 eye) noexcept;
    /// The slots of a node's materials, a section each.
    [[nodiscard]] std::vector<u32> section_materials(const scene::serialization::World& world,
                                                     const scene::serialization::WorldNode& node,
                                                     const Mesh& mesh, bool posed) noexcept;
    /// `instance` posed by `animated`, when it draws the mesh that is posed.
    void pose_instance(const AnimatedNode* animated, const Mat4& matrix,
                       const scene::serialization::World& world,
                       const scene::serialization::WorldNode& node, Instance& instance) noexcept;
    [[nodiscard]] bool character_geometry(const render::DrawItem& item, const Instance& placed,
                                          u32 material,
                                          rendering::pipeline::DrawGeometry& out) const noexcept;
    /// The skinning passes, before every pass that draws what they write.
    [[nodiscard]] Status declare_skinning() noexcept;
    [[nodiscard]] const AnimatedNode* animated_node(u64 identity) const noexcept;
    /// What poses a node: its own animator, or the nearest one above it. Kept in `posed_by`.
    [[nodiscard]] const AnimatedNode* animated_by(
        const scene::serialization::WorldNode& node, usize row,
        std::vector<const AnimatedNode*>& posed_by) const noexcept;
    [[nodiscard]] Status update_previous_transform(u64 identity, const Mat4& matrix, Vec3 eye,
                                                   Span<const u32> materials) noexcept;
    [[nodiscard]] Status replace_skinned_mesh(const SkinnedPreview& preview) noexcept;
    [[nodiscard]] Status append_skinned_preview(Vec3 eye) noexcept;
    [[nodiscard]] const Mesh* skinned_mesh() const noexcept;
    [[nodiscard]] Status capture(u32 slot, const scene::serialization::World& world,
                                 const first_light::Camera& camera, bool editor_lighting,
                                 std::optional<f32> time_seconds) noexcept;
    [[nodiscard]] Status make_gi_frame(rendering::gi::IlluminationSystem& system) noexcept;
    /// Make the device GI again when the scene is drawn at another extent than it was made for.
    [[nodiscard]] Status fit_global_illumination() noexcept;
    void record_motion_capture(Readback& motion) noexcept;
    void record_pixel_capture(Readback& read) noexcept;
    [[nodiscard]] Status copy_pixels() noexcept;
    [[nodiscard]] Status copy_motion_readback(const Readback& motion) noexcept;
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    [[nodiscard]] Status prepare_vfx(const vfx::SimulationWorld* preview,
                                     const vfx::SimulationWorld* scene_vfx, Vec3 eye) noexcept;
    /// Once the waves are known, for the water that the camera is in dims them.
    [[nodiscard]] Status upload_vfx(u32 slot) noexcept;
#endif
    [[nodiscard]] Status update_ocean(const scene::serialization::World& world, Vec3 eye) noexcept;
    void read_waters(const scene::serialization::World& world, f64 seconds);
    /// Which water the camera is in, if any: `in_water_`.
    [[nodiscard]] Status enter_water(const scene::serialization::World& world,
                                     const first_light::Camera& camera, f32 fov_y_radians) noexcept;
    [[nodiscard]] Status attach_waters(const Frustum& frustum, Vec3 eye,
                                       rendering::assembly::FrameSinks& sinks) noexcept;
    /// The fog they are seen through and the sun's shadows on them.
    void surround_waters(rendering::ResourceId fog, rendering::ResourceId shadow_map) noexcept;
    [[nodiscard]] Status prepare_under_water(InWater& in,
                                             const rendering::pipeline::FrameUpload& data,
                                             const ReflectedSky& sky) noexcept;
    [[nodiscard]] Status waters_recorded() const noexcept;
    [[nodiscard]] Status prepare_waters(const rendering::pipeline::FrameUpload& data, Vec3 forward,
                                        bool editor_lighting) noexcept;
    [[nodiscard]] Status bind_scene_textures() noexcept;
    /// Put what soft shadows read beside their maps in slots that nothing else has this frame. How
    /// many are bound with them.
    [[nodiscard]] usize bind_shadow_blocks(Span<rendering::pipeline::MaterialTextureSlot> resident,
                                           usize bound) noexcept;
    void apply_lighting(rendering::pipeline::FrameUpload& data, bool editor_lighting,
                        bool gi_attached) noexcept;
    /// Fit the sun's shadow maps to what `camera` sees of the frame's instances. Before their
    /// texture is bound.
    static void sun_drawn(rendering::RenderGraph& graph, rendering::ResourceId maps,
                          void* user) noexcept;
    void fit_sun(const first_light::Camera& camera) noexcept;
    /// Who reads the maps of that fit.
    [[nodiscard]] rendering::pipeline::SunShadowReader sun_reader(Vec3 eye, f32 fov) const noexcept;
    /// Those maps, as the fog's march reads them.
    [[nodiscard]] rendering::fog::FogShadow fog_shadow() const noexcept;
    /// What the frame's effects need to know of it.
    void note_effects_without_file(const scene::serialization::World& world);
    [[nodiscard]] effects::EffectView effect_view(const Mat4& projection,
                                                  const Mat4& relative_view) const noexcept;
    /// The light the fog is in: the surfaces' own sun, and the light of the sky behind it.
    [[nodiscard]] rendering::fog::FogLight fog_light(u32 shadow_light,
                                                     bool editor_lighting) const noexcept;
    /// Whether this world has a spot that casts, and the device an atlas for it. Makes the atlas.
    [[nodiscard]] bool reads_spot_atlas() noexcept;
    /// This frame's spot shadow maps, and what is drawn into them. Before the passes that read
    /// them.
    [[nodiscard]] rendering::ResourceId attach_spot_shadows(
        const scene::serialization::World& world, rendering::assembly::AssemblyView& view,
        Span<rendering::ShadowCullView> casters) noexcept;
    void note_unshadowed_spots(const scene::serialization::World& world,
                               const Frustum& view) noexcept;
    /// Whether the frame's surfaces take the GI, and not only a view of it.
    [[nodiscard]] bool gi_lights_surfaces() const noexcept;
    /// The fog's grid of the GI's light, one frame on, or none where the surfaces take none.
    [[nodiscard]] Status bounce_into_fog() noexcept;
    /// Light the fog with the assembled frame's sky, sun and lamps. After the frame's upload.
    [[nodiscard]] Status light_fog(u32 shadow_light, bool editor_lighting) noexcept;
    [[nodiscard]] rendering::fog::FogLamps fog_lamps() const noexcept;
    /// The same for the lamps' and the spots' maps in one atlas, and only those that something has
    /// changed in.
    [[nodiscard]] rendering::ResourceId attach_lamp_shadows(
        const scene::serialization::World& world, rendering::assembly::AssemblyView& view,
        f32 seconds) noexcept;
    /// What throws a shadow from entry `slot` of `index_`, and all that its shadow depends on.
    [[nodiscard]] rendering::pipeline::Caster caster_of(const rendering::SpatialEntry& entry,
                                                        u32 slot) const noexcept;
    /// Tell the lamps' maps of everything in `index_` that casts.
    [[nodiscard]] Status watch_casters() noexcept;
    void name_unshadowed(const scene::serialization::World& world, Span<const u32> lights,
                         bool lamps) noexcept;
    /// This frame's fog stage, seen through `relative_view` from `eye`.
    [[nodiscard]] Status attach_fog(const Mat4& relative_view, f32 fov, Vec3 eye, u32 shadow_light,
                                    rendering::ResourceId lamp_shadows, bool editor_lighting,
                                    rendering::assembly::AssemblyView& view,
                                    rendering::assembly::FrameSinks& sinks) noexcept;
    [[nodiscard]] Status execute_capture(rendering::assembly::AssemblyReport& report) noexcept;
    /// Settle how this frame draws the terrain, from the document's layers.
    void update_terrain_ground(const scene::serialization::World& world) noexcept;
    [[nodiscard]] std::vector<GroundLook> terrain_looks(const scene::serialization::World& world,
                                                        usize root) noexcept;
    [[nodiscard]] GroundLook terrain_look(const std::string& material, Vec3 unassigned) noexcept;
    /// Null when a cooked or graph material cannot be read as a colour.
    [[nodiscard]] std::optional<GroundLook> cooked_look(const std::string& reference) noexcept;
    [[nodiscard]] std::optional<GroundLook> graph_look(const std::string& reference) noexcept;
    static void record_frame_begin(const rendering::PassContext& context, void* user) noexcept;
    static void record_frame_end(const rendering::PassContext& context, void* user) noexcept;
    static void record_opaque(const rendering::PassContext& context, void* user) noexcept;
    void reflect_sections(usize row, Vec3 eye) noexcept;
    void release_geometry() noexcept;
    void sign_shading(const void* data, usize size) noexcept { history_.sign(data, size); }
    template <class T>
    void sign_shading(const T& value) noexcept {
        history_.sign(&value, sizeof(value));
    }
    /// Something about one object, which a world that is played changes all the time.
    void sign_object(const void* data, usize size) noexcept {
        if (!playing_) {
            sign_shading(data, size);
        }
    }
    template <class T>
    void sign_object(const T& value) noexcept {
        sign_object(&value, sizeof(value));
    }

    static Span<const rendering::DrawSurface> surfaces(const rendering::VisibleInstance& instance,
                                                       void* user) noexcept;
    static bool geometry(const render::DrawItem& item, const rendering::GpuDrawInstance& instance,
                         void* user, rendering::pipeline::DrawGeometry& out) noexcept;
    static bool select_material_pipeline(rendering::pipeline::FramePipelineKind kind,
                                         const render::DrawItem& item,
                                         const rendering::GpuDrawInstance& instance, void* user,
                                         rendering::pipeline::DrawPipelineSelection& out) noexcept;
    static void readback(const rendering::PassContext& context, void* user) noexcept;

    Allocator* allocator_;
    rhi::Device* device_;
    std::string project_;
    /// Set by `use_engine_content`; otherwise the installed ones.
    std::optional<GroundMaterials> ground_materials_;
    std::string plants_file_;
    u32 width_ = 0;
    u32 height_ = 0;
    bool initialized_ = false;
    std::chrono::steady_clock::time_point time_origin_;
    f32 previous_frame_time_ = 0.0F;
    bool has_frame_time_ = false;
    FrameHistory history_;
    bool playing_ = false;
    u64 view_identity_ = 0;
    bool history_dropped_ = false;
    Vec3 previous_eye_;

    std::unique_ptr<CloudPreview> cloud_preview_;
    rendering::assembly::FrameAssembly assembly_;
    rendering::SpatialIndex index_;
    rendering::RenderGraph graph_;
    rendering::MaterialProgram material_program_;
    rendering::pipeline::FramePipelines pipelines_;
    /// After the pipelines it makes its own from, so it goes before them.
    SurfacePrograms surface_programs_;
    rendering::pipeline::FrameBindings bindings_;
    rendering::pipeline::FrameRecorder recorder_;
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    rendering::particles::ParticleRenderer vfx_renderer_;
    Array<rendering::particles::ParticleInstance> vfx_records_;
    vfx::PublishReport vfx_published_;
    bool vfx_drawn_ = false;
#endif
    render::RenderServer texture_server_;
    rendering::pipeline::MaterialTextureTable texture_table_;
    Array<rendering::pipeline::InstanceTransform> transforms_;
    /// Whose row each of `transforms_` is, for what moved since the last frame.
    Array<u64> row_identities_;
    Array<render::LightDescription> lights_;
    Array<u32> pixels_;
    bool pixels_kept_ = true;
    Array<u32> motion_texels_;

    std::vector<std::unique_ptr<Mesh>> meshes_;
    std::unique_ptr<Skinned> skinned_;
    bool skinned_supported_ = false;
    std::unique_ptr<SkinnedCharacters> characters_;
    std::vector<AnimatedNode> animated_;
    /// What the passes that draw the skinned preview and the characters read.
    std::vector<rendering::ResourceId> skinned_reads_;
    std::vector<FrameOverlay*> overlays_;
    std::vector<u64> hidden_;
    std::vector<FlownNode> flown_;
    u64 terrain_generation_ = 0;
    /// How many meshes were ever loaded, and how many times imported files were taken up.
    u64 meshes_loaded_ = 0;
    u64 imports_taken_ = 0;
    /// The terrain the layers shade: its row in the world and in `instances_`, and its corner.
    struct TerrainPlace {
        usize node = 0;
        usize instance = 0;
        Mat4 matrix = Mat4::identity();
        bool own_material = false;
    };
    std::unique_ptr<TerrainGround> terrain_ground_;
    TerrainDetail terrain_detail_;
    std::unique_ptr<PaintedPlants> plants_;
    /// This frame's terrain tiles, over every terrain in the scene, and which of them each spatial
    /// slot holds, plus one.
    std::vector<TerrainPatch> terrain_patches_;
    std::vector<u32> patch_of_slot_;
    TerrainDrawn terrain_drawn_;
    std::optional<TerrainPlace> terrain_place_;
    bool terrain_layered_ = false;
    std::vector<std::pair<std::string, std::optional<GroundLook>>> cooked_looks_;
    rendering::FrameTimestamps opaque_timer_;
    rendering::FrameTimestamps frame_timer_;
    rendering::FramePassCallback opaque_pass_;
    rendering::FrameTimestamps glass_timer_;
    rendering::FramePassCallback glass_pass_;
    std::vector<Instance> instances_;
    std::vector<std::pair<u64, Mat4>> current_models_;
    std::vector<std::pair<u64, Mat4>> previous_models_;
    /// Where a node of the last frame stood.
    struct StandingNode {
        u64 identity = 0;
        render::GizmoObject stands;
        /// Whether it has a `Transform` of its own.
        bool placed = false;
    };
    std::vector<StandingNode> standing_;
    std::vector<LightMarker> light_markers_;
    std::vector<CameraMarker> camera_markers_;
    std::vector<std::pair<std::string, u32>> material_slots_;
    /// The slots an import left with nothing to draw, and why. Their objects are drawn as the error
    /// material until an import mends them.
    std::vector<std::pair<u32, Error>> unusable_materials_;
    std::vector<MaterialVariant> material_variants_;
    std::vector<MaterialProblem> material_problems_;
    std::unordered_map<std::string, GraphFile> graph_files_;
    /// The graphs read from disk since this build of the scene began.
    std::vector<std::string> graphs_read_;
    std::unique_ptr<WindFieldPreview> wind_;
    WorldWind world_wind_;
    std::unique_ptr<OceanPreview> ocean_;
    bool ocean_enabled_ = false;
    /// Null until the world has a lake.
    std::unique_ptr<WaterBodies> waters_;
    /// The water the camera is in. Null for as long as it was in none.
    std::optional<InWater> in_water_;
    std::unique_ptr<UnderWater> under_water_;
    std::optional<std::pair<std::string, GraphFile>> preview_graph_;
    world::WorldVec3d field_camera_;
    rhi::BufferHandle wind_buffer_;
    rhi::DescriptorSetLayoutHandle material_set_layout_;
    rhi::PipelineLayoutHandle material_pipeline_layout_;
    std::vector<std::pair<AssetId, render::TextureHandle>> texture_handles_;
    using TextureContent = std::pair<assets::ContentHash, render::TextureHandle>;
    /// Each resident texture once, by its cooked bytes.
    std::vector<TextureContent> texture_contents_;
    rhi::BufferHandle positions_;
    rhi::BufferHandle normals_;
    rhi::BufferHandle uvs_;
    /// Where a painted plant's vertices are on it. Null until one is painted.
    rhi::BufferHandle places_;
    rhi::BufferHandle indices_;
    rhi::BufferHandle readback_;
    rhi::BufferHandle motion_readback_;
    u32 motion_row_length_ = 0;
    rhi::TextureHandle output_;
    rendering::pipeline::SunShadowAtlas sun_atlas_;
    /// Beside it, for a sun that has a size.
    rendering::pipeline::ShadowBlocks sun_blocks_;
    rhi::Rect2D sun_tiles_[rendering::kMaxSunCascades + 1U];
    rendering::SunShadowFit sun_fit_;
    Mat4 sun_clips_[rendering::kMaxSunCascades];
    /// The light whose shadows those are, past the end of `lights_` for none, and whether there is
    /// anything to throw one.
    u32 sun_light_ = 0;
    bool sun_shadows_ = false;
    /// `sun_softness` of it.
    f32 sun_softness_ = 0.0F;
    /// The lowest place of the scene the maps are fitted to, metres.
    f32 sun_floor_ = 0.0F;
    bool cast_everything_ = false;
    /// The views of the lamps' maps, while a frame is recorded.
    Span<const rendering::ShadowCullView> lamp_views_;
    rhi::BindlessIndex shadow_slot_ = rhi::kInvalidBindlessIndex;
    rendering::pipeline::SpotShadowAtlas spot_atlas_;
    rendering::pipeline::SpotShadow spot_shadows_[rendering::pipeline::kMaxSpotShadows];
    Mat4 spot_clips_[rendering::pipeline::kMaxSpotShadows];
    u32 spot_shadow_count_ = 0;
    AuthoredLampShadows lamp_shadows_;
    ExposureClock lamp_clock_;
    std::vector<UnshadowedSpot> unshadowed_spots_;
    /// The GI debug view drawn over the frame, and where its texture is bound: the slot below the
    /// shadow's.
    std::unique_ptr<rendering::lightmaps::GiDebugOverlayTexture> gi_overlay_;
    render::DebugViewMode gi_mode_ = render::DebugViewMode::Off;
    rhi::BindlessIndex gi_overlay_slot_ = rhi::kInvalidBindlessIndex;
    /// The device GI: its frame feature, the system it reads, and where its two targets are bound
    /// (the two slots below the overlay's). A device view is drawn at the overlay's slot.
    std::unique_ptr<rendering::gi_gpu::GpuGiFrame> gi_frame_;
    rendering::gi::IlluminationSystem* gi_system_ = nullptr;
    u64 gi_generation_ = 0;
    /// The box of what the GI holds.
    Aabb gi_bounds_{};
    u64 gi_frame_index_ = 0;
    f32 gi_slice_height_ = 0.0F;
    bool gi_composite_ = false;
    render::DebugViewMode gi_device_mode_ = render::DebugViewMode::Off;
    rhi::BindlessIndex gi_diffuse_slot_ = rhi::kInvalidBindlessIndex;
    rhi::BindlessIndex gi_specular_slot_ = rhi::kInvalidBindlessIndex;
    /// The world's fog, and where its volume is bound: the slot below the GI's.
    AuthoredFog fog_;
    AuthoredExposure exposure_;
    AuthoredBloom bloom_;
    effects::AuthoredEffects effects_;
    /// Whether the world has a light of its own, lit or not.
    bool world_lit_ = false;
    rhi::BindlessIndex fog_slot_ = rhi::kInvalidBindlessIndex;
    /// Where the spot shadow maps are bound: the slot below the fog's, and the first the frame
    /// keeps for itself.
    rhi::BindlessIndex spot_shadow_slot_ = rhi::kInvalidBindlessIndex;
    /// The blocks of the sun's maps and of the lamps', in whichever slots the frame leaves free:
    /// `bind_shadow_blocks`. None while no light has a size.
    rhi::BindlessIndex sun_blocks_slot_ = rendering::pipeline::kNoMaterialTexture;
    rhi::BindlessIndex lamp_blocks_slot_ = rendering::pipeline::kNoMaterialTexture;
    bool blocks_left_out_ = false;
    /// The mean radiance of the sky this frame draws. Zero for one that draws none.
    Vec3 drawn_sky_;
    /// And overhead and at the horizon.
    Vec3 drawn_zenith_;
    Vec3 drawn_horizon_;
    f64 last_frame_ms_ = 0.0;
    u32 material_offsets_[4]{};
    /// The standard material's four textures: their parameters, where in a material's block each
    /// is, and which any imported material has. A frame reads no other.
    rendering::ParameterId map_ids_[import::kStandardMapCount]{};
    u32 map_offsets_[import::kStandardMapCount]{};
    bool maps_used_[import::kStandardMapCount]{};
    /// Every slot for a material's texture is taken, so another is refused without reading it.
    bool textures_full_ = false;
    /// Cut-outs, two sides and textures that do not repeat.
    rendering::model::ModelSurface model_surface_;
    CookedFiles cooked_files_;
    std::chrono::steady_clock::time_point ask_imports_at_;
};

}  // namespace cy::sample::editor_window
