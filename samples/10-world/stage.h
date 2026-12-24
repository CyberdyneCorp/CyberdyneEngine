#pragma once
// The stage: a graphics device, the ENGINE'S OWN ASSEMBLED FRAME, four draws and the PNG that comes
// back. M10, samples/10-world; the frame is M11.c task 3.1.
//
// ================================================================================================
// WHAT IS DRAWN, AND BY WHAT
// ================================================================================================
//
// Five runs per frame through ONE graphics pipeline of this file's own, recorded into the OPAQUE
// stage of `cy::rendering::assembly::FrameAssembly`'s frame, in this order:
//
//   the sky      a dome of triangles around the eye. A compute pass shades its vertices on the
//                device from the current sun and cloud state before this draw reads them.
//   the terrain  `terrain::mesh_tile()`'s output for every level-0 tile. Positions and normals are
//                uploaded once; a compute pass samples four packed field images through
//                `cy/field.slang` and writes its device-resident colour stream.
//   the water    `water::OceanSurface::build()`'s camera-relative patch, regenerated every frame
//                from the spectral model weather's wind drives. A ping-pong compute pass evolves
//                visual foam and writes the water colours.
//   the foliage  one procedural proxy per plant: a three-sided trunk and an eight-sided crown, with
//                the crown displaced by `foliage::evaluate_response()`'s answer for a vertex at the
//                top of the canopy.
//
// ================================================================================================
// WHAT THE FRAME IS, AFTER M11.c — AND THE SENTENCE THIS REPLACES
// ================================================================================================
//
// Until M11.c this file said "this is NOT `rendering::pipeline`'s forward frame", and it was true:
// the picture was two passes this file declared into a render graph, with no post chain, no
// exposure and no tone mapping anywhere in it. M11.c's ledger names that as the defect — "the world
// picture never passes through tone mapping or anti-aliasing at all" — and `Stage::create_frame` is
// what closes it.
//
// WHAT IS THE ENGINE'S NOW. `FrameAssembly` decides the frame's feature set from the post chain,
// advances the temporal framework's jitter (PINNED, so the still is reproducible), asks the shadow
// cache for the sun's pages, updates the sky table, and declares the frame's stages into the graph
// in the specification's order. `cy::rendering-pipeline`'s tonemapping resolve — `cy/fullscreen.
// slang`'s own — turns the linear HDR scene colour into the 8-bit image that is written out, at the
// exposure `samples/10-world/frame.cypost` commits. The stage list the frame ran is published
// beside the still by `write_manifest`.
//
// ================================================================================================
// WHAT IT STILL DOES NOT CLAIM, AND THE LIST IS LONG ON PURPOSE
// ================================================================================================
//
// **The geometry is this file's and not the renderer's.** The world is not in a mesh table, its
// vertices are not the render server's three streams, and its shading is still per-vertex colour.
// The terrain, sky, and water colours are now produced by device passes. It is drawn INSIDE the
// engine's frame through `FrameSinks::passes`,
// which is the seam `ForwardFrame` documents — "ForwardFrame knows the frame STRUCTURE and the
// caller knows how to draw" — and not through the pipeline layer's own draw path.
//
// **There is no anti-aliasing in this program.** The engine's temporal resolve is recorded by
// `cy::rendering-pipeline`'s `FrameRecorder`, but this program draws its own geometry through its
// own sinks, with no jitter, no velocity output and no depth prepass, so nothing here could feed
// it. Turning `temporal_antialiasing` on here would put a stage in the manifest that no pass of
// this frame ran, which is precisely the dishonesty `cy/rendering/assembly/capture_manifest.h`
// exists to detect. The chain this frame runs is the three unconditional stages and the manifest
// says three.
//
// **No visibility buffer, no virtual geometry, no material system.** No terrain material page is
// bound, no water surface is published into the GPU scene, and no grass blade is expanded on the
// device. The sample directly binds packed field images rather than the GPU scene's bindless table.
//
// The foliage proxies in particular are THIS FILE'S geometry and not an asset: `foliage` stores 16
// bytes an instance and names a species, and what a species' mesh looks like is the project's. A
// cone and a prism are the least this artefact can draw that still shows a forest reacting to wind.
//
// ================================================================================================
// THE DEVICE IS OPTIONAL
// ================================================================================================
//
// `open()` reports an ABSENT DEVICE as success with `available()` false rather than as an error, so
// a machine with no graphics device says what it is missing and the program still runs the whole
// world headless and prints its report. That is the same arrangement samples/07-fidelity,
// samples/08-vertical-slice and samples/09b-animated-character use.

#include <cy/backends/rhi/device.h>
#include <cy/backends/rhi/handles.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/shapes.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/assembly/capture_manifest.h>
#include <cy/rendering/graph/graph.h>
#include <cy/rendering/upscale/upscale.h>
#include <cy/terrain/detail.h>

#include "shore_surf.h"
#include "water_surface.h"
#include "world.h"

namespace cy::sample::world {

/// One vertex of the geometry stream: position and normal, in world-RELATIVE metres.
///
/// Relative to `World::centre()`, because the world is a kilometre and a half across and an f32
/// position is exact to well under a millimetre over that — while an absolute one a hundred
/// kilometres out would not be. It is the same argument `world::WorldPosition` makes for entities
/// and `terrain::TerrainMesh` makes for its own tile-local positions.
using Vertex = WaterVertex;

/// Part of a mesh, drawn on its own.
struct IndexRange {
    u32 first_index = 0;
    u32 index_count = 0;
    i32 vertex_offset = 0;
};

/// What one frame cost and produced, measured rather than claimed.
struct StageReport {
    u32 shore_spray_droplets = 0;
    /// RHI validation errors seen since the device was created. Any non-zero number is a defect
    /// and the artefact prints it rather than burying it in a log.
    u32 validation_errors = 0;
    u32 terrain_dispatches = 0;
    u32 cloud_dispatches = 0;
    u32 cloud_density_workgroups = 0;
    u32 foam_dispatches = 0;
    u32 sky_triangles = 0;
    /// What the frame's own view drew of the terrain, the water's pictures not counted.
    u32 terrain_triangles = 0;
    /// The tiles that cover the terrain this frame, over every level, and how many of them the
    /// frame's own view and the water's two pictures drew.
    u32 terrain_tiles = 0;
    u32 terrain_tiles_drawn = 0;
    u32 terrain_tiles_in_pictures = 0;
    u32 water_triangles = 0;
    u32 foliage_triangles = 0;
    u32 plants_drawn = 0;
    u32 stars_drawn = 0;
    /// Whether the water was shaded through `shaders/water.slang` this frame, which is what adds
    /// the refraction and reflection passes to the graph.
    bool water_shaded = false;
    f32 dive_depth = 0.0F;
    f32 dive_fraction = 0.0F;
    /// Milliseconds spent turning the world's state into vertex buffers, on the processor. Part of
    /// the frame-budget curve, and separated from the world's own producers because it is this
    /// artefact's cost and not the engine's.
    f64 build_ms = 0.0;
    /// Milliseconds spent inside `execute()` and the wait for the device.
    f64 submit_ms = 0.0;
    /// The part of `build_ms` spent integrating the atmosphere for this camera: the clear sky the
    /// dome is drawn with and the aerial perspective volume. Zero with aerial perspective off.
    f64 aerial_ms = 0.0;
    f64 cloud_prepare_ms = 0.0;  ///< Subset of build_ms, not an extra cost.
    f64 cloud_density_gpu_ms = 0.0;
    bool cloud_density_timed = false;
    /// THE DEVICE'S OWN TIME, from timestamps the frame's passes write: `gpu_ms` from the first
    /// pass to the read-back, `water_gpu_ms` across the water's refraction and reflection pictures.
    /// `gpu_measured` is false on a device without timestamp queries, where both stay zero — which
    /// is "not measured" and not a fast frame.
    bool gpu_measured = false;
    f64 gpu_ms = 0.0;
    /// The extent the world was drawn at: the output's, or an upscaler's render extent.
    u32 render_width = 0;
    u32 render_height = 0;
    f64 water_gpu_ms = 0.0;

    // --- WHAT THE ASSEMBLED FRAME DID. M11.c task 3.1. -----------------------------------------
    //
    // Read off `AssemblyReport` rather than off this file's own intentions, which is the whole
    // point of the change: before M11.c this program linked no part of `src/rendering/` but the
    // graph and the sky, so there was no frame to report on and every number about the picture was
    // this file's own claim.

    /// Passes the assembled frame declared, and post stages it ran.
    u32 frame_passes = 0;
    u32 post_stages = 0;
    /// The manifest the frame emitted, as it would be published beside the still. Empty until a
    /// frame has executed.
    cy::rendering::assembly::CaptureManifest manifest;
    bool manifest_valid = false;
    /// The (cluster, decal) pairs the frame's assignment wrote for the ground marker: zero with the
    /// marker off, and the number that says it was found through the clusters when on.
    u32 decal_assignments = 0;
};

/// The device, the pipeline, the buffers and the picture.
class Stage {
public:
    explicit Stage(Allocator& allocator) noexcept;
    ~Stage();

    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;

    [[nodiscard]] Status open(u32 width, u32 height) noexcept;
    [[nodiscard]] bool available() const noexcept { return available_; }
    /// Why no device answered, for the message a machine without one prints.
    [[nodiscard]] const char* absence() const noexcept;
    [[nodiscard]] const char* backend_name() const noexcept;
    [[nodiscard]] const char* device_name() const noexcept;

    /// Upload everything that never changes: the terrain's positions and normals, and the sky
    /// dome's index list. Once, not per frame.
    [[nodiscard]] Status stage_world(const World& world) noexcept;

    /// Draw one frame of `world` from `eye` looking at `target`, writing the image to `png_path`
    /// when that is not null.
    [[nodiscard]] Status shoot(const World& world, const WorldVec3d& eye, const WorldVec3d& target,
                               const char* png_path, StageReport& out) noexcept;
    /// Compare the staged terrain compute result with `World`'s CPU reference after a warmup
    /// dispatch. Refuses missing vertices and any channel outside the declared tolerance.
    [[nodiscard]] Status verify_terrain_agreement(const World& world, f32& worst_error,
                                                  u32& compared) const noexcept;
    [[nodiscard]] Status verify_density_agreement(const World& world, const WorldVec3d& eye,
                                                  f32& worst, u32& nonzero) const noexcept;
    [[nodiscard]] Status verify_cloud_agreement(const World& world, f32& worst_error,
                                                u32& compared) const noexcept;
    [[nodiscard]] Status verify_foam_output(u32& active_cells) const noexcept;

    /// Write the frame's own stage list beside a still. `rendering-post-processing`: "a published
    /// capture SHALL be accompanied by that stage list, and where a caption states that a stage
    /// ran, the statement SHALL be checkable against it". Refuses a report with no manifest in it,
    /// which is a frame that never executed.
    [[nodiscard]] static Status write_manifest(const StageReport& report,
                                               const char* path) noexcept;

    /// The exposure this shot is graded at, in stops, as `samples/10-world/frame.cypost` committed
    /// it. M11.c task 3.3: the grade is content, not a constant in a sample's `main`.
    [[nodiscard]] f32 exposure_stops() const noexcept { return exposure_stops_; }
    /// Read the committed grade. Called before `open`; a missing file is an error rather than a
    /// silent default, because a shot tuned against a file nobody read is an untuned shot.
    [[nodiscard]] Status read_grade(const char* path) noexcept;

    /// The workers the per-frame plant proxies are written on — the world's own job system. Null,
    /// the default, writes them on the calling thread; the streams hold the same bits either way.
    ///
    /// LENT TO THE FRAME ASSEMBLY TOO, once the stage is open. Its sky view table and ambient
    /// irradiance are rebuilt every frame this camera and this sun move, which in a day compressed
    /// into sixty-four frames is every frame, and on one thread that was over half of
    /// `stage_submit_ms`: measured on the RTX 5060 host, 4.7 ms of a 7.5 ms band at a daytime
    /// sun, 3.0 ms of it the irradiance alone. Same bits either way, for the same reason.
    void set_jobs(jobs::JobSystem* jobs) noexcept;

    /// Before open(), reserve the static fixture's contact history.
    void set_wet_sand(bool enabled) noexcept { wet_sand_ = enabled; }

    /// Whether the water is drawn through `shaders/water.slang` — reflection, refraction with
    /// absorption over the column, shoreline foam and caustics — or through the world's own lit
    /// path, as it was before. On by default; off is the frame this program drew before water
    /// shading existed, byte for byte.
    void set_water_shading(bool on) noexcept { water_shading_ = on; }
    void set_underwater(bool on) noexcept { underwater_ = on; }
    /// How far a drawn terrain tile may be from the full-detail surface. No error at all draws
    /// every tile in view at full detail.
    void set_terrain_detail(const terrain::DetailPolicy& policy) noexcept {
        terrain_policy_ = policy;
    }
    void set_water_detail(f32 amount) noexcept { water_detail_ = amount; }
    /// The water's quality tier as the detail spectrum's stride: 1, 2 or 4.
    void set_water_detail_stride(u32 stride) noexcept { water_detail_stride_ = stride; }
    void set_shallow_water(bool on) noexcept { shallow_water_ = on; }
    void set_water_sky_probe(bool on) noexcept { water_sky_probe_ = on; }

    /// A GROUND MARKER — an RTS move order's ring — projected onto the terrain at the world's
    /// middle, where the camera looks: a decal, ranked and clustered by the frame's assembly beside
    /// its sun and applied to the ground's colour before the sun lights it. Off by default; off is
    /// the frame this program drew before decals, byte for byte.
    void set_ground_marker(bool on) noexcept { ground_marker_ = on; }
    /// VOLUMETRIC FOG, before `stage_world`: a haze of the grade file's `fog-visibility` at sea
    /// level, thinning by e every `fog-scale-height` above it, marched through `fog::FogPass` with
    /// the atmosphere's own table composited in, and bound where the aerial perspective table was.
    /// Off by default, and off is the frame this program drew before, byte for byte: no pass, and
    /// binding 2 is the atmosphere's table as it was.
    void set_fog(bool on) noexcept { fog_ = on; }
    /// Smooth the clear-sky dome near the planet limb before GPU cloud composition.
    void set_filter_horizon(bool on) noexcept { filter_horizon_ = on; }
    /// TEMPORAL UPSCALING, before `open`: the world drawn at `mode`'s render extent with the
    /// temporal framework's jitter, and reconstructed at the output extent by the frame's
    /// `Temporal` stage, `upscale::TemporalUpscalePass`. This program writes no motion vectors, so
    /// the reconstruction reprojects by the camera alone. Off by default, and off is the frame
    /// this program drew before, byte for byte.
    void set_upscale(bool on, rendering::upscale::UpscaleMode mode) noexcept {
        upscale_ = on;
        upscale_mode_ = mode;
    }

    void close() noexcept;

private:
    struct Device;

    [[nodiscard]] Status create_pipeline() noexcept;
    [[nodiscard]] Status create_world_pipeline(bool dive) noexcept;
    /// Set 0 of the lit pipeline: the cloud shadow field's image and its placement, and the aerial
    /// perspective table.
    [[nodiscard]] Status create_cloud_shadow_binding() noexcept;
    /// Upload this frame's cloud shadow field and where it sits, or say "off" when the world
    /// produces none.
    [[nodiscard]] Status upload_cloud_shadow(const World& world, const WorldVec3d& eye) noexcept;
    [[nodiscard]] Status upload_cloud_volume(const World& world, const WorldVec3d& eye) noexcept;
    /// Pack this frame's decal table — the marker and the assembly's lists — into binding 3, or
    /// leave the empty table there when the marker is off.
    [[nodiscard]] Status upload_decals(Span<const u32> words) noexcept;
    /// Integrate the world's atmosphere for this camera — the clear sky the dome is drawn with and
    /// the aerial perspective volume — and upload the volume. With aerial perspective off, nothing
    /// is integrated and the bound table stays switched off.
    [[nodiscard]] Status update_aerial_perspective(const World& world, const WorldVec3d& eye,
                                                   const WorldVec3d& target,
                                                   StageReport& out) noexcept;
    [[nodiscard]] Status create_visual_pipelines() noexcept;
    /// Declare this frame's refraction and reflection passes and point the water run at
    /// `shaders/water.slang`. Only when water shading is on.
    struct WaterFrame;
    [[nodiscard]] Status declare_water(const World& world, const WorldVec3d& eye,
                                       rendering::RenderGraph& graph, const Mat4& world_to_clip,
                                       Span<const rendering::ResourceId> vertex_inputs,
                                       rendering::ResourceId cloud_volume,
                                       WaterFrame& out) noexcept;
    /// Build the assembled frame: the assembly, the pipeline layer and the image the resolve
    /// writes. M11.c task 3.1.
    [[nodiscard]] Status create_frame() noexcept;
    /// The temporal upscaler, bound to the assembly's temporal framework. Only with `set_upscale`.
    [[nodiscard]] Status create_upscale() noexcept;
    /// The fog march and its table, bound at set 0 binding 2. Only with `set_fog(true)`.
    [[nodiscard]] Status create_fog(const World& world) noexcept;
    [[nodiscard]] Status write_png(const char* path) noexcept;
    void update_wet_sand(const World& world, u32 water_base, Span<const u32> indices) noexcept;
    /// Refill geometry and CPU-authored foliage streams. Device passes replace the terrain, sky,
    /// and water colour ranges before the opaque draw consumes them.
    [[nodiscard]] Status build_dynamic(const World& world, const WorldVec3d& eye,
                                       StageReport& out) noexcept;
    /// The sea's vertices, colours and indices; records the water draw's ranges.
    /// Prepare this frame's surf and lay it on every ocean vertex, across the workers.
    [[nodiscard]] Status lay_terrain(const World& world, const WorldVec3d& middle,
                                     Array<Vertex>& vertices, Array<u32>& indices) noexcept;
    [[nodiscard]] Status choose_terrain(Vec3 eye, const cy::Frustum& frustum,
                                        StageReport& out) noexcept;
    [[nodiscard]] Status cull_terrain(const cy::Frustum& frustum, const f32* mirror,
                                      Array<IndexRange>& out) const noexcept;
    [[nodiscard]] Status lay_surf(const World& world, const WorldVec3d& middle) noexcept;
    [[nodiscard]] Status push_ocean(const World& world, const WorldVec3d& middle,
                                    StageReport& out) noexcept;
    [[nodiscard]] Vec3 ocean_vertex_colour(const World& world, Vec3 deep, f32 breaking,
                                           f32 coastal_foam, const WorldVec3d& at) const noexcept;
    /// Bounded crest droplets from the coastal swash, drawn with the dynamic opaque run.
    [[nodiscard]] Status push_coast_spray(const World& world, Vec3 relative_eye,
                                          StageReport& out) noexcept;
    /// The scripted craft, wader and splash boxes of `--ocean-contact-actors`.
    [[nodiscard]] Status push_contact_actors(const World& world, const WorldVec3d& middle) noexcept;
    /// The dive pipeline, made on the first underwater frame.
    [[nodiscard]] Status ensure_dive_pipeline() noexcept;
    /// Water vertices the legacy periodic foam pass updates: none on the detailed shaded path.
    [[nodiscard]] u32 legacy_foam_vertices() const noexcept;
    /// Whether the terrain draw darkens the beach from the wet-sand history this frame.
    [[nodiscard]] bool wet_sand_drawn() const noexcept;
    /// The wet-sand coverage table behind the cloud-shadow placement, when wet sand is on.
    [[nodiscard]] Status write_sand_coverage(rhi::Device& device) noexcept;
    /// The eye's depth and submerged fraction for the dive demonstration's report.
    void report_dive(const World& world, const WorldVec3d& eye, StageReport& out) const noexcept;
    [[nodiscard]] Status push_box(Vec3 centre, Vec3 half, Vec3 colour) noexcept;
    [[nodiscard]] Status push_triangle(const Vec3 (&corners)[3], Vec3 normal, Vec3 colour) noexcept;
    [[nodiscard]] Status upload_dynamic(const World& world, f32& field_origin_x,
                                        f32& field_origin_z) noexcept;

    Allocator* allocator_;
    Device* device_ = nullptr;
    f32 exposure_stops_ = 0.0F;
    f32 grade_contrast_ = 1.0F;
    f32 grade_saturation_ = 1.0F;
    u32 width_ = 0;
    u32 height_ = 0;
    /// The extent the world is drawn at: `width_` and `height_`, or the upscaler's render extent.
    u32 render_width_ = 0;
    u32 render_height_ = 0;
    bool filter_horizon_ = false;
    bool upscale_ = false;
    rendering::upscale::UpscaleMode upscale_mode_ = rendering::upscale::UpscaleMode::Quality;
    bool available_ = false;
    bool water_shading_ = true;
    bool underwater_ = false;
    f32 water_detail_ = 0.0F;
    u32 water_detail_stride_ = 1;
    bool shallow_water_ = true;
    bool water_sky_probe_ = true;
    bool ground_marker_ = false;
    u64 decal_bytes_ = 0;
    /// `set_fog` and the medium the grade file commits. See `samples/10-world/frame.cypost`.
    bool fog_ = false;
    f32 fog_visibility_metres_ = 1500.0F;
    f32 fog_scale_height_ = 60.0F;
    f32 fog_albedo_ = 0.95F;
    f32 fog_anisotropy_ = 0.7F;
    /// This frame's fog table in the graph, or `kInvalidResource`.
    rendering::ResourceId fog_table_ = rendering::kInvalidResource;

    /// The static half: terrain geometry, uploaded once.
    u32 terrain_vertices_ = 0;
    /// The tiles of every level over it, this frame's choice, and the three views' own ranges.
    terrain::DetailMesh terrain_detail_;
    terrain::DetailSelection terrain_selection_;
    terrain::DetailPolicy terrain_policy_;
    Array<terrain::DetailPick> terrain_picks_;
    Array<IndexRange> terrain_seen_;
    Array<IndexRange> terrain_mirrored_;
    u32 dynamic_capacity_ = 0;
    u32 dynamic_index_capacity_ = 0;
    u32 sky_vertices_ = 0;
    u32 water_first_vertex_ = 0;
    u32 water_vertices_ = 0;
    u32 visual_frame_index_ = 0;
    u64 field_image_bytes_[4] = {};
    bool wet_sand_ = false;
    /// The shore's waves, prepared once per frame from the sea and laid over the water mesh.
    ShoreSurf surf_;
    /// This frame's surf at every ocean vertex, laid on the workers before the vertices are pushed.
    Array<ShoreSurf::Point> shore_points_;
    u64 cloud_shadow_bytes_ = 0;

    /// The dynamic half's sky, stars and sea, rebuilt every frame and copied to the front of the
    /// dynamic buffers. Held as members so the arrays keep their capacity between frames. The
    /// plant proxies after them are written straight into the mapped buffers; see `build_dynamic`.
    Array<Vertex> dynamic_vertices_;
    Array<Vec3> dynamic_colours_;
    Array<u32> dynamic_indices_;
    /// This frame's chosen plants, as indices into `World::plants()`, in the order they are drawn.
    Array<u32> drawn_plants_;
    jobs::JobSystem* jobs_ = nullptr;
    Array<Vec3> terrain_colours_;
    /// Where each draw's run begins in the dynamic buffers.
    u32 sky_first_index_ = 0;
    u32 sky_index_count_ = 0;
    u32 water_first_index_ = 0;
    u32 water_index_count_ = 0;
    u32 foliage_first_index_ = 0;
    u32 foliage_index_count_ = 0;
    u32 star_first_index_ = 0;
    u32 star_index_count_ = 0;

    Array<u32> pixels_;
};

}  // namespace cy::sample::world
