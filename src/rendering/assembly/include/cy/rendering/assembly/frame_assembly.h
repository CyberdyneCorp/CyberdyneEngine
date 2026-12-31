#pragma once
// THE FRAME, ASSEMBLED OUT OF THE RENDERER'S OWN PARTS. M8.b task 11.2.
//
// ================================================================================================
// THE DEFECT THIS MODULE EXISTS TO CLOSE, IN M7'S CLOSING GATE'S OWN WORDS
// ================================================================================================
//
// > Of the modules under `src/rendering/`, `cy_rendering_forward`, `cy_rendering_material`,
// > `cy_rendering_post`, `cy_rendering_shadows`, `cy_rendering_sky`, `cy_rendering_temporal`,
// > `cy_rendering_gpu_culling` and `cy_rendering_virtual_texturing` are linked by **nothing but
// > their own test binaries**. Nothing in the tree assembles a frame out of the renderer's own
// > parts.
//
// Eight suites, eight green ticks, and no frame. The material compiler filled a GPU material table
// nothing drew with; the post chain's fifteen stages were ordered in a test and run in no frame;
// the temporal framework advanced a jitter sequence nobody sampled with. `design.md` §3 says why
// M8.b is the first milestone that cannot avoid it: a vertical slice with a heads-up interface and
// 2D content renders INTO a frame, and there was no frame to render into.
//
// This module is that frame. It links all eight — and `culling/`, `lighting/`, `graph/` and
// `scene/` besides — and turns one view of one world into a compiled, executed render graph.
//
// ================================================================================================
// WHAT IT IS NOT
// ================================================================================================
//
// **It is not a renderer's policy.** It chooses no quality level, owns no configuration asset and
// reads no project settings — `cy::rendering-arbiter` is where a budget decision lives, and this
// module takes the answers as arguments. What it owns is the ORDER and the plumbing: which module's
// output is which module's input, once, in one place, so that the next consumer to arrive plugs
// into a frame instead of inventing a second one.
//
// **It does not own the shaders or the pipelines.** A pass's record callback is the CALLER's, as
// `ForwardFrame` already requires — "`ForwardFrame` knows the frame STRUCTURE and the caller knows
// how to draw". What the assembly adds is that the caller is now handed a SORTED DRAW LIST, a
// cluster assignment, a light buffer and a material table when its callback runs, instead of being
// handed nothing and expected to build all four itself. `FrameSinks` is that hand-off.
//
// **It is not a second scene.** The input is a `SpatialIndex` — the culling module's, published
// from the extract stage's snapshot — and a `render::GpuScene` slot per instance. Nothing here
// walks a node tree; design.md §4 forbids it and there would be no way to do it anyway.
//
// ================================================================================================
// THE ORDER, WHICH IS THE WHOLE OF THE DESIGN
// ================================================================================================
//
//    1. POST decides the frame's features.   `build_post_chain` is asked FIRST, because whether the
//       chain has a temporal stage is what decides whether the prepass writes motion vectors, and
//       `ForwardFrame::select_prepass_mode` derives that from the feature set rather than being
//       told. Asking post last would mean a chain that needed velocity in a frame that had already
//       decided not to produce it — which is the exact failure `PostChainRefusal` names.
//    2. TEMPORAL advances.                   One jitter for the frame, applied in one place. The
//       cull and the cluster assignment use the UNJITTERED matrices, because jitter is a sub-pixel
//       sample offset and a frustum that moved with it would cull differently every frame.
//    3. CULLING runs.                        On the CPU through `cull_view` + `select_lods`, or on
//       the device through `GpuCullPass` + `apply_gpu_cull` when a device that supports it is
//       attached. The two produce the same `CullResults`, which is why they are interchangeable
//       here and why the choice is one branch rather than two frames.
//    4. The DRAW LIST is built and sorted.   `build_draw_list` over the survivors, then
//       `sort_draw_list`, so a pass's callback receives draws in the order the sort key defines
//       rather than in cull order.
//    5. LIGHTS become records and CLUSTERS.  `build_gpu_light` per light, then `assign_clusters`
//       over the same set. One conversion, one assignment, one buffer.
//    6. SHADOWS request pages.               Every shadow-casting light asks its cache for the
//       pages this frame needs, so the budget is spent before the frame is declared rather than
//       discovered inside it.
//    7. The SKY table updates.               Rebuilt only when the sun has moved; the frame reads
//       `sky_irradiance` for its ambient term.
//    8. The FORWARD FRAME is declared.       Thirteen stages into the graph, with the callbacks the
//       caller supplied, plus the two device passes — GPU culling and virtual-texture feedback —
//       when a device is attached.
//    9. The GRAPH is compiled and executed.  `GraphExecutor`, one submit set, one fence.
//
// ================================================================================================
// WHAT IS DELIBERATELY ABSENT, AND WHY THAT IS NOT A HOLE
// ================================================================================================
//
// `gi/`, `denoise/`, `raytracing/` and `virtual_geometry/` are not here. They were never the gate's
// complaint: each is reached from a frame through a pass the caller records, and none of them is
// "linked by nothing but its own tests" — they link each other. Adding them to this module before a
// consumer needs them would be the same mistake in the other direction.
//
// `src/rendering/material/` IS linked and IS used — the assembly owns a `MaterialTable`, CHECKS
// every draw's slot against it (`AssemblyReport::draws_without_material`) and reports the one byte
// interval the frame has to upload — and is NOT modified. It is M7's closed work; one extension
// would invalidate its cook keys. The check is the join the gate's sentence was about: "the
// material compiler fills a GPU material table nothing draws with" is false only once something
// compares the two, and a report of the table's capacity alone would not have.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/culling/cull.h>
#include <cy/rendering/culling/gpu_bridge.h>
#include <cy/rendering/culling/spatial.h>
#include <cy/rendering/forward/cluster.h>
#include <cy/rendering/forward/draw_list.h>
#include <cy/rendering/forward/frame.h>
#include <cy/rendering/gpu_culling/cull_pass.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/graph/graph.h>
#include <cy/rendering/lighting/decals.h>
#include <cy/rendering/lighting/lights.h>
#include <cy/rendering/material/material.h>
#include <cy/rendering/post/chain.h>
#include <cy/rendering/post/effects.h>
#include <cy/rendering/shadows/cache.h>
#include <cy/rendering/shadows/fallback.h>
#include <cy/rendering/shadows/invalidation.h>
#include <cy/rendering/shadows/mode.h>
#include <cy/rendering/sky/atmosphere.h>
#include <cy/rendering/sky/sky_light.h>
#include <cy/rendering/temporal/framework.h>
#include <cy/rendering/virtual_texturing/frame.h>

namespace cy::rendering::assembly {

/// The renderer's configuration for one view, as the assembly needs it.
///
/// Everything here is a decision somebody else made — a project setting, a quality level, an
/// arbiter's allocation. The assembly reads them and never chooses one.
struct AssemblyDescription {
    u32 width = 0;
    u32 height = 0;
    /// Finite. `make_cluster_grid` requires it, for the reason cluster.h gives: the slice mapping
    /// is logarithmic in `far / near` and an infinite far plane has no last slice.
    f32 near_plane = 0.1F;
    f32 far_plane = 1000.0F;
    ClusterGridConfig clusters;
    PostChainConfig post;
    /// What bloom does when `post.bloom` puts it in the chain. `mip_count` sizes the declared
    /// chain; the rest is read by whoever records it — `pipeline::FrameRecorder` hands it to its
    /// `BloomRenderer`.
    BloomSettings bloom;
    ShadowCacheConfig shadows;
    sky::SkyTableQuality sky = sky::SkyTableQuality::Medium;
    TemporalConfig temporal;
    /// How many material slots the table holds. The GPU material table is the renderer's, and a
    /// frame that could not resolve a draw's material would be a frame drawing with slot zero.
    u32 material_capacity = 64;
    /// How many draws one view may produce. Sizes nothing — the arrays grow — but it is what the
    /// device cull pass is created with, and a dispatch cannot grow mid-frame.
    u32 max_draws = 4096;
    u32 max_instances = 4096;
    /// The LOD tables the device dispatch is sized for. `AssemblyView::lod_chains` may be shorter
    /// and may not be longer.
    u32 max_lod_chains = 64;
    u32 max_mesh_lods = 256;
    rhi::Format color_format = rhi::Format::Rgba16Sfloat;
    rhi::Format depth_format = rhi::Format::D32Sfloat;
    /// The queue cluster assignment is declared on. The graph folds async compute onto graphics
    /// where the device has no second queue, from the same declaration.
    rhi::QueueKind cluster_queue = rhi::QueueKind::Graphics;
    /// Prefer the device cull dispatch when the attached device supports it. Off gives the CPU
    /// path, which is the reference the device path is compared against and the only path a
    /// headless build has.
    bool gpu_culling = true;
    /// PINNED MODE, WHICH IS A CAPTURE REQUIREMENT AND NOT A DEBUG AID. `temporal-rendering`'s
    /// "Determinism and capture": "the framework SHALL support a pinned mode in which jitter
    /// follows a fixed sequence from a fixed starting index and history is deterministic, so
    /// golden-image tests and capture produce reproducible output". `JitterSequence::pin` has been
    /// in the tree since M7; this is the frame asking for it, so that a capture is reproducible by
    /// construction rather than by a caller remembering to reach into the framework.
    bool pin_jitter = false;
    u32 pinned_jitter_index = 0;
    /// Whether the frame runs a depth prepass.
    ///
    /// ON, because a forward-clustered frame wants one and every caller that draws through the
    /// pipeline layer has one. OFF is for a caller whose geometry is not in the draw list the
    /// prepass walks — `samples/10-world` draws a sky dome, a terrain mesh, an ocean patch and
    /// forty thousand plant proxies out of its own buffers — where a declared prepass that records
    /// nothing leaves the depth target CLEARED BY THE OPAQUE PASS against a barrier derived for a
    /// reader, which is a write-after-write hazard the synchronisation validator reports and the
    /// picture does not show. `ForwardFrame` already derives the right access from this
    /// (`frame.cpp:246`); what was missing was a way for the assembly's caller to say so.
    ///
    /// The frame REFUSES to turn it off under any screen-space or temporal feature, because those
    /// read the targets the prepass fills.
    bool depth_prepass = true;
    /// Screen-space contact shadows for the directional shadow — `FramePassKind::ContactShadows`,
    /// declared by `contact_shadows::ContactShadowPass` through `FrameSinks::contact_shadows`. Off
    /// by default, and absent when off. Requires the depth prepass, whose depth it traces.
    bool contact_shadows = false;
    /// Selection outlines and unit highlights over the tonemapped colour —
    /// `FramePassKind::SelectionOutlines`, declared by `selection::OutlinePass` through
    /// `FrameSinks::selection_outlines`. Off by default, and absent when off. Requires the depth
    /// prepass, against which a marked surface is found hidden.
    bool selection_outlines = false;
    /// Dynamic global illumination: the frame's `ScreenSpaceGi` stage, declared by
    /// `gi_gpu::GpuScreenResolve` through `FrameSinks::screen_space_gi` from the depth and normal
    /// prepass, and composited by the forward pass where the irradiance volume's ambient sits. Off
    /// by default, and absent when off — no pass, no target, and the frame it always was. Requires
    /// the depth prepass. Appended, so a brace-initialised description keeps its meaning.
    bool global_illumination = false;
    /// The prepass writes normals whatever the post chain asks for
    /// (`FrameFeatures::normal_prepass`): what a frame that turns `global_illumination` on and off
    /// between frames sets, so its depth pipelines are one set. Appended.
    bool normal_prepass = false;
    /// THE RENDER EXTENT, when the scene is rendered below `width` and `height` and reconstructed
    /// to them by a temporal upscaler. `width` and `height` stay the OUTPUT — what the post chain,
    /// the interface and the temporal framework's view are at — and these are what every scene pass
    /// is recorded at: the prepass, the screen-space stages, shading, translucency and the cluster
    /// grid. Zero, the default, is the output extent. Changed between frames by
    /// `FrameAssembly::set_render_extent`, which is how dynamic resolution reaches the frame.
    /// Requires `produced_temporal_stage`. Appended.
    u32 render_width = 0;
    u32 render_height = 0;
    /// The temporal stage is declared by `FrameSinks::temporal` — an upscaler — which owns its
    /// history. The assembly then creates, declares and imports no temporal history of its own.
    /// Requires `post.temporal_antialiasing` or `post.temporal_upscaling`. Appended.
    bool produced_temporal_stage = false;
    /// Copy the colour before translucency for the temporal producer's reactive mask
    /// (`FrameFeatures::reactive_mask`); the copy is recorded by
    /// `FrameSinks::passes[OpaqueColorCopy]`. Appended.
    bool reactive_mask = false;
    /// Fog of war: one team's visibility applied to every surface after the temporal stage —
    /// `FramePassKind::FogOfWar`, declared by `fog_of_war::FogOfWarPass` through
    /// `FrameSinks::fog_of_war`. Off by default, and absent when off: no pass, no target, and the
    /// frame it always was. Can change between frames; the graph is rebuilt each frame. Appended.
    bool fog_of_war = false;
    /// THE LIGHT LISTS ARE ASSIGNED ON THE DEVICE: `FrameSinks::cluster_assignment` declares the
    /// `ClusterAssignment` stage (`lights_gpu::GpuLightAssignment`) over the two buffers
    /// `AssemblyView::cluster_headers` and `cluster_indices` import, and the host's assignment runs
    /// over the decals alone. The lights' view-space elements are `light_elements()`. Off, the
    /// default, is the host's assignment of everything, as it always was. Appended.
    bool device_light_assignment = false;
    /// THE STOCHASTIC MANY-LIGHT PATH IS THE FRAME'S: `FramePassKind::ManyLights`, declared by
    /// `FrameSinks::many_lights` with `AssemblyView::many_lights` and `many_lights_reservoir` as
    /// its targets. Set per frame by the lighting path selection (`set_many_lights`). Appended.
    bool many_lights = false;
};

/// The first-person WEAPON VIEW, as the assembly needs it: which layers are the viewmodel's, the
/// frustum they are culled against, and the shadow policy their draws carry.
///
/// `camera-system`'s "WHEN a first-person camera renders the world and a separate weapon view THEN
/// both SHALL be render views derived from one evaluated camera". The two views share ONE frame —
/// one depth buffer, one prepass, one light loop — and differ in what each draws and how it is
/// projected, so the assembly culls each against its own frustum and marks the weapon view's draws
/// `render::kInstanceViewmodel`, which is what makes the recorder project them through the
/// viewmodel's rows. `viewmodel::assembly_view` fills this from a `viewmodel::ViewmodelSettings`.
///
/// `layers == 0`, THE DEFAULT, IS NO WEAPON VIEW: one cull, no mark, and the frame it always was —
/// an instance on a layer a weapon view would select is then an ordinary world instance, which is
/// exactly the "without the separate view" picture.
struct AssemblyViewmodel {
    /// The layers the weapon view draws, and the primary view therefore does not.
    render::LayerMask layers = render::kNoLayers;
    /// World space, UNJITTERED, from the viewmodel's own projection — its field of view and near
    /// plane — and the camera's view matrix, uncompressed: a frustum built from the compressed
    /// depth would have no far plane where one is meant.
    Frustum frustum{};
    f32 fov_y_radians = 0.95993109F;
    /// The weapon view's shadow policy, carried on each of its draws as the instance flags the
    /// shadow pass and the forward pass already read: `kInstanceCastsShadow` cleared unless it
    /// casts into the world's shadow map, `kInstanceReceivesShadow` cleared unless it receives.
    bool cast_shadows = false;
    bool receive_shadows = true;
};

/// One view of one world, this frame.
struct AssemblyView {
    /// The cull's own view: frustum, camera pose, layers, LOD settings. UNJITTERED.
    CullView cull;
    /// The unjittered matrices, for the temporal framework and for the cluster assignment's
    /// view-space transform.
    Mat4 view = Mat4::identity();
    Mat4 projection = Mat4::identity();
    /// Vertical field of view, radians. The cluster assignment needs its tangent and the cull needs
    /// the angle; both come from here so they cannot disagree.
    f32 fov_y_radians = 1.0471975512F;
    /// The lights this view sees, as the render server describes them.
    Span<const render::LightDescription> lights;
    /// The mesh table's LOD chains and levels, in the form the cull dispatch reads.
    ///
    /// The CPU path takes them through `LodChainFn` and the device path through these two spans,
    /// and both are the caller's for the same reason: the chains live in the render server's mesh
    /// records and neither the culling module nor this one may hold a second copy. A device cull
    /// with EMPTY chains emits no draws at all — an instance whose `lod_chain` names nothing has no
    /// level to draw — which is a legitimate frame (a cull with nothing to draw) and is exactly
    /// what a caller that forgot them gets. `AssemblyReport::draws` is where that shows.
    Span<const render::culling::GpuLodChain> lod_chains;
    Span<const render::culling::GpuMeshLod> mesh_lods;
    /// The shadow mode each light DECLARED, parallel to `lights`.
    ///
    /// Empty — which is what every caller before M11.c passed — means every shadow-casting light
    /// declared `ShadowMode::Virtual`, the mode this module implements. `virtual-shadows` requires
    /// that "each light SHALL declare a shadow mode"; this span is where a light declares one, and
    /// `shadow_profile` is the other half of the same sentence.
    Span<const ShadowMode> shadow_modes;
    /// Which modes the renderer profile makes available THIS FRAME. `traced` is the field that
    /// moves: it is the caller's answer to "is a trace available", which
    /// `ray-tracing-infrastructure` answers on the processor while
    /// `cy::rhi::Capability::RayTracing` is unset.
    ShadowModeProfile shadow_profile;
    /// Normalised, pointing FROM the surface TO the sun. What the sky table is rebuilt against.
    Vec3 sun_direction{0.0F, 1.0F, 0.0F};
    sky::Atmosphere atmosphere;
    /// The swapchain image the frame ends in, imported by the caller, or `kInvalidResource` to make
    /// the frame create its own target — which is what a headless run and an offscreen capture do.
    ResourceId output = kInvalidResource;
    ResourceId shadow_color = kInvalidResource;
    ResourceId shadow_depth = kInvalidResource;
    /// The ambient occlusion term's storage, imported by its producer
    /// (`occlusion::AmbientOcclusionPass::import_target`). Read only when the post chain enables
    /// ambient occlusion; absent, the frame declares its own transient.
    ResourceId ambient_occlusion = kInvalidResource;
    /// The contact shadow term's storage, imported by its producer
    /// (`contact_shadows::ContactShadowPass::import_target`). Read only with
    /// `AssemblyDescription::contact_shadows`.
    ResourceId contact_shadows = kInvalidResource;
    /// The volumetric fog volume's storage, imported by its producer
    /// (`fog::FogPass::import_target`). Read only when the post chain enables volumetric fog.
    ResourceId volumetric_fog = kInvalidResource;
    /// The motion-blurred colour's storage, imported by its producer
    /// (`motion_blur::MotionBlurPass::import_target`). Read only when the post chain enables
    /// motion blur, and then required.
    ResourceId motion_blur = kInvalidResource;
    /// The glow's history (`pipeline::BloomRenderer::import_history`). Read only when the post
    /// chain has bloom in it, and not required then.
    ResourceId bloom_previous = kInvalidResource;
    ResourceId bloom_current = kInvalidResource;
    /// Signalled to the temporal framework rather than inferred. A cinematic cut and a teleport
    /// both invalidate history and neither is a camera that moved fast.
    bool cut = false;
    /// Only what is kept of the picture's surfaces is to go (`TemporalInvalidation::Surfaces`).
    bool cut_surfaces = false;
    /// The virtual texture's page table as the residency system left it this frame, or null when
    /// the assembly has no virtual texture attached. Uploaded once per frame, because the sampling
    /// shader reads the buffer and not this.
    const vt::PageTable* page_table = nullptr;
    /// The decals this view sees — `DecalBudget::decals()`, or any span of them. Empty, which is
    /// what every caller before decals reached the frame passed, assigns none.
    ///
    /// ASSIGNED TO CLUSTERS AS THEIR OWN ELEMENT TYPE, beside the lights and by the same pass:
    /// `rendering-lighting-and-shadows` — "Decals SHALL participate in cluster assignment as a
    /// distinct element type". Each is bounded by its oriented box, and the index a cluster list
    /// records is the decal's RANK IN APPLICATION ORDER (`decal_order()`), so a list is walked in
    /// sort order by construction: `assign_clusters` writes every list ascending.
    Span<const DecalInstance> decals;
    /// The two targets of the per-pixel GI resolve, imported by their producer
    /// (`gi_gpu::GpuScreenResolve::import_diffuse` and `import_specular`). Read only with
    /// `AssemblyDescription::global_illumination` with a `FrameSinks::screen_space_gi` producer,
    /// and then the diffuse one is required. Appended.
    ResourceId screen_space_gi = kInvalidResource;
    ResourceId screen_space_gi_specular = kInvalidResource;
    /// The device's light lists, imported by `lights_gpu::GpuLightAssignment::import_lists`. Only
    /// with `AssemblyDescription::device_light_assignment`. Appended.
    ResourceId cluster_headers = kInvalidResource;
    ResourceId cluster_indices = kInvalidResource;
    /// The light records in device memory the frame's prepare stage fills and its set 1 binds
    /// (`GpuLightAssignment::import_lists`). Only with `device_light_assignment`. Appended.
    ResourceId lights_buffer = kInvalidResource;
    /// The stochastic path's two targets, imported by its producer. Only with
    /// `AssemblyDescription::many_lights`. Appended.
    ResourceId many_lights = kInvalidResource;
    ResourceId many_lights_reservoir = kInvalidResource;
    /// The first-person weapon view drawn into this frame, or none — see `AssemblyViewmodel`. The
    /// processor cull only: a frame culled on the device refuses one. Appended.
    AssemblyViewmodel viewmodel;
    /// The view the frame's shadow target is drawn from, or null. WITHOUT IT THE SHADOW PASS DRAWS
    /// WHAT THE CAMERA SEES, so a caster outside the picture throws no shadow into it. With it the
    /// casters of `cull_shadow_casters` the camera did not see are drawn there too, and nowhere
    /// else. `layer_mask` loses the weapon view's layers. With `read_beyond`, `least_size` or
    /// `least_angle` set, what the camera sees is left out of that map too, by
    /// `FrameAssembly::sun_world_casts`; the cascades' own views still take it. The processor cull
    /// only. Appended.
    const ShadowCullView* shadow_casters = nullptr;
    /// The views of the shadow maps of the frame's spots and lamps (`pipeline/spot_shadows.h`,
    /// `pipeline/lamp_shadows.h`): which draws each one takes is `FrameAssembly::spot_casts`, and
    /// the casters no other pass draws are `spot_casters()`. The processor cull only. Appended.
    Span<const ShadowCullView> spot_shadow_casters;
    /// The views of the sun's cascades (`pipeline/sun_shadows.h`), at most four, each a part of
    /// `shadow_casters`: every caster it takes is already among the draws of the frame, and which
    /// those are is `FrameAssembly::cascade_casts`. Appended.
    Span<const ShadowCullView> sun_cascade_casters;
};

/// What the caller supplies for the parts the assembly does not own: how a mesh becomes draws, and
/// how a pass records.
struct FrameSinks {
    /// Where a visible instance's surfaces come from — the mesh table's, which is the render
    /// server's and of which this module holds no copy. Null gives ONE opaque surface per instance
    /// whose material is the instance's GPU slot, which is enough to assemble and sort a frame and
    /// is not enough to shade one.
    SurfaceQueryFn surfaces = nullptr;
    void* surfaces_user = nullptr;
    /// A record callback per stage, exactly `ForwardFrame`'s. A stage with none is declared and
    /// records nothing, which is a legitimate frame and what a structural test wants.
    FramePassCallback passes[kFramePassKindCount] = {};
    /// The producer that declares the ambient occlusion stage as its own passes — the horizon
    /// search and the filter cascade that follows it. Null keeps the stage one pass recorded by
    /// `passes[AmbientOcclusion]`.
    FrameStageDeclaration ambient_occlusion;
    /// The producer that declares the contact shadow stage. Required when the description asks
    /// for contact shadows; the frame refuses to build without it.
    FrameStageDeclaration contact_shadows;
    /// `FrameDescription::shadow_drawn`.
    ShadowDrawnDeclaration shadow_drawn;
    /// The producer that declares the selection outline stage. Required when the description asks
    /// for selection outlines; the frame refuses to build without it.
    FrameStageDeclaration selection_outlines;
    /// The producer that declares the depth of field stage — `depth_of_field::DepthOfFieldPass`.
    /// Required when `post.depth_of_field` puts the stage in the chain; the frame refuses to build
    /// without it.
    FrameStageDeclaration depth_of_field;
    /// The producer that declares the volumetric fog stage. Required when the post chain enables
    /// volumetric fog; the frame refuses to build without it.
    FrameStageDeclaration volumetric_fog;
    /// The producer that declares the motion blur stage — `motion_blur::MotionBlurPass::stage()`.
    /// Required when the post chain has motion blur in it; the frame refuses to build without it.
    FrameStageDeclaration motion_blur;
    /// The producer that declares the interface stage — `ui::render::UiRenderer::stage()`. Null
    /// keeps the stage the single pass recorded by `passes[UiAndDebug]`.
    FrameStageDeclaration ui;
    /// The producer that declares the screen-space GI stage — `gi_gpu::GpuScreenResolve::stage()`.
    /// Null keeps the stage the single pass recorded by `passes[ScreenSpaceGi]`, over a transient
    /// target, that it has always been. Appended.
    FrameStageDeclaration screen_space_gi;
    /// The producer that declares the temporal stage — `upscale::stage_of(upscaler)`. Required when
    /// the description says `produced_temporal_stage`, and refused otherwise. Its `executed` hook
    /// is called by `FrameAssembly::execute` after a frame that ran. Appended.
    FrameStageDeclaration temporal;
    /// The producer that declares the opaque colour copy — `upscale::TemporalUpscalePass::
    /// opaque_copy_stage()` for its reactive mask. Null keeps the transfer pass recorded by
    /// `passes[OpaqueColorCopy]`. Appended.
    FrameStageDeclaration opaque_copy;
    /// The producer that declares the fog of war stage — `fog_of_war::FogOfWarPass::stage()`.
    /// Required when the description asks for fog of war; the frame refuses to build without it.
    /// Appended.
    FrameStageDeclaration fog_of_war;
    /// The device's light assignment and the stochastic many-light path. Appended.
    FrameStageDeclaration cluster_assignment;
    FrameStageDeclaration many_lights;
    /// The producer that declares the interface's HDR composite — a second
    /// `ui::render::UiRenderer`, created for the frame's colour format, through its `stage()`. It
    /// draws an HDR document before bloom and the tone curve. Null: no such stage. Appended.
    FrameStageDeclaration ui_hdr;
    /// Optional composite after sky and opaque shading, before transparency.
    FrameStageDeclaration water;
};

/// What one assembled frame did. Every number is read off a module's own report rather than
/// recomputed here, so a figure that moves names the module that moved it.
struct AssemblyReport {
    // --- The CPU half ---------------------------------------------------------------------
    CullStatistics cull;
    /// True when the survivors came from the device dispatch rather than from `cull_view`.
    bool culled_on_device = false;
    u32 draws = 0;
    u32 batches = 0;
    u32 opaque = 0;
    u32 transparent = 0;
    ClusterStatistics clusters;
    u32 lights = 0;
    /// Shadow pages this frame asked the cache for, and how many were already resident.
    u32 shadow_pages_requested = 0;
    u32 shadow_pages_resident = 0;
    /// Which mode each light ended up in, and how many did not get what they declared.
    ShadowModeLedger shadow_modes;
    /// What a receiver sampling each requested page would get THIS FRAME, walked through
    /// `resolve_shadow_lookup`. The per-pixel walk is a shader's; this is the frame-level answer
    /// for the pages the frame asked for, and it is what makes "the fallback chain is exercised" a
    /// number rather than a claim about a function nothing calls.
    SubstitutionLedger shadow_substitutions;
    /// Pages dirtied because a shadow-casting light MOVED since the last frame — the sun over a
    /// day/night cycle is the case this exists for. Attributed to the light, as
    /// `invalidate_light()` requires.
    u32 shadow_pages_invalidated = 0;
    /// Shadow-casting lights whose orientation or position changed this frame.
    u32 shadow_lights_moved = 0;
    bool sky_rebuilt = false;
    /// The sky's irradiance — the frame's ambient term — was the last frame's: the atmosphere and
    /// the sun are exactly what they were, and the eye within `sky::same_sky_place`. Appended.
    bool sky_irradiance_reused = false;
    /// The GPU material table: how many slots it holds, and how many are allocated.
    u32 material_slots = 0;
    u32 material_slots_live = 0;
    /// Draws whose material index is past the end of the table. Those shade with slot zero on the
    /// device, so this is the number that makes "the material compiler fills a table nothing draws
    /// with" a measurement rather than a claim. Counted, not refused — see `check_materials`.
    u32 draws_without_material = 0;
    /// The one byte interval of the material table that changed and has to be uploaded before this
    /// frame shades. Zero size means nothing changed.
    u32 material_upload_offset = 0;
    u32 material_upload_size = 0;
    u64 temporal_frame = 0;
    bool temporal_invalidated = false;
    /// The sub-pixel offset the frame's projection was jittered by, and whether the sequence is
    /// pinned. Zero and false is an unjittered frame, which is what a chain with no temporal stage
    /// gets — "WHEN no active effect requires jitter THEN the projection SHALL be unjittered".
    Vec2 jitter{0.0F, 0.0F};
    bool jitter_pinned = false;
    u32 jitter_index = 0;
    /// The cause of the most recent history invalidation, so a smear has a name rather than a
    /// guess. `temporal-rendering`'s "invalidation events and their causes" diagnostic.
    TemporalInvalidation temporal_cause = TemporalInvalidation::None;
    /// The post chain, in order, and why it is that long.
    u32 post_stages = 0;
    PostStage post_stage[kMaxPostStages] = {};
    PostChainRefusal post_refusal = PostChainRefusal::None;

    // --- The frame ------------------------------------------------------------------------
    PrepassMode prepass = PrepassMode::DepthOnly;
    u32 passes_declared = 0;
    /// The virtual-texture feedback the frame's resolve compacted. Zero when none is attached.
    bool virtual_texture_declared = false;
    u32 virtual_texture_requests = 0;
    u32 virtual_texture_dropped = 0;
    /// How many bytes of feedback the CPU actually mapped. The number that makes "a per-pixel
    /// request stream SHALL NOT reach the CPU" a measurement rather than a claim.
    u64 virtual_texture_bytes_read = 0;

    /// Filled by `execute`. Zero after `assemble` alone.
    ExecutionResult execution;
    bool executed = false;

    /// The decals the view handed over, and how many (cluster, decal) pairs the assignment wrote —
    /// the number that says decals are "a distinct element type" in the lists rather than a claim.
    /// A decal whose channels the view does not render is counted in the first and never in the
    /// second.
    u32 decals = 0;
    u32 decal_assignments = 0;
    /// The shadow view's own cull, and the draws it added for casters the camera did not see. Zero
    /// without `AssemblyView::shadow_casters`.
    ShadowCullStatistics casters;
    u32 unseen_caster_draws = 0;
    /// Lights marked `render::LightMobility::Static`: in the light list as placeholders and in no
    /// cluster list, so they cost the frame nothing. Area lights among the rest.
    u32 static_lights = 0;
    u32 area_lights = 0;
    /// The weapon view's survivors of its own cull, and the draws they became — marked
    /// `render::kInstanceViewmodel`. Zero for a frame with no weapon view. Appended.
    u32 viewmodel_visible = 0;
    u32 viewmodel_draws = 0;
};

/// Where one shadow-casting light was, so that "it moved" is a comparison rather than a guess.
struct LightPose {
    u64 stable_id = 0;
    Vec3 position{0.0F, 0.0F, 0.0F};
    Vec3 direction{0.0F, -1.0F, 0.0F};
};

/// One view's frame, assembled.
///
/// Held across frames, because everything expensive in it is a workspace: the cull partitions, the
/// sort scratch, the shadow cache's slot table, the sky table, the temporal histories. `assemble()`
/// clears what is per-frame and keeps what is not.
///
/// NOT THREAD-SAFE. One of these per view, stepped once per frame on the frame thread — the same
/// contract `TemporalFramework` and `ShadowPageCache` each state for themselves.
class FrameAssembly {
public:
    explicit FrameAssembly(Allocator& allocator) noexcept;
    ~FrameAssembly();

    FrameAssembly(const FrameAssembly&) = delete;
    FrameAssembly& operator=(const FrameAssembly&) = delete;
    FrameAssembly(FrameAssembly&&) = delete;
    FrameAssembly& operator=(FrameAssembly&&) = delete;

    /// Build the workspaces. Idempotent is NOT claimed: call it once.
    ///
    /// Refuses a zero viewport, a non-finite far plane and a zero material capacity, because each
    /// of them produces a frame that compiles and renders nothing — the failure this whole module
    /// exists to stop being invisible.
    [[nodiscard]] Status initialize(const AssemblyDescription& description) noexcept;

    /// Attach a device, so the frame can use the passes that need one: the GPU cull dispatch, and
    /// the virtual-texture feedback resolve.
    ///
    /// Optional and separable. Without it the assembly still culls, sorts, assigns clusters,
    /// requests shadow pages, updates the sky and DECLARES the whole frame — which is what makes
    /// the structural half of this module testable on a machine with no GPU.
    ///
    /// Reports what it could and could not create rather than failing: a device with no compute
    /// queue gets the CPU cull path, and that is the same answer rather than a lesser one.
    ///
    /// THE DEVICE MUST OUTLIVE THE ASSEMBLY. What this creates — the cull pass, the virtual-texture
    /// frame, the two temporal history images — is released through the device in the destructor,
    /// so destroying the device first is a use after free. `integration.render_assembly` did
    /// exactly that from the day the history images arrived, and crashed on it.
    [[nodiscard]] Status attach_device(rhi::Device& device) noexcept;

    /// Whether the device cull dispatch is available and will be used.
    [[nodiscard]] bool device_culling() const noexcept { return cull_pass_ready_; }

    /// Lend the assembly a job system for the frame's processor-side integrals. Null takes it back.
    ///
    /// THE SKY IS THE ONE THAT NEEDS IT. `update_sky()` rebuilds the sky view table and the
    /// ambient irradiance whenever the sun or the eye moves, and a camera that flies through a
    /// day moves both every frame: that is a few thousand atmosphere ray marches on the thread
    /// that assembles the frame, measured at over half of `samples/10-world`'s submit band. With
    /// workers the same integrals are spread over them, and the answers are bit-identical to the
    /// serial ones — every direction is written to its own slot and summed in index order — so
    /// lending a job system changes when the frame is ready and never what it contains.
    void set_jobs(jobs::JobSystem* jobs) noexcept { jobs_ = jobs; }

    /// Attach one virtual texture, so the frame declares its feedback recording, resolve and
    /// read-back. Requires `attach_device` first.
    ///
    /// One texture rather than a set, deliberately: the assembly's job is to put the feedback pass
    /// IN a frame, and a renderer with several virtual textures composes them through
    /// `cy::servers-render-virtual-texturing`'s arbitration before this point. A second one here
    /// would be this module deciding a residency policy, which is not its business.
    [[nodiscard]] Status attach_virtual_texture(const vt::VirtualTextureDesc& desc,
                                                const vt::FeedbackSettings& settings) noexcept;

    [[nodiscard]] bool virtual_texturing() const noexcept { return vt_ready_; }

    /// Assemble one frame into `graph`. Steps 1 to 8 of the header's order.
    ///
    /// `graph` is cleared by the caller between frames, exactly as `ForwardFrame::build` expects.
    [[nodiscard]] Status assemble(const SpatialIndex& index, const AssemblyView& view,
                                  const FrameSinks& sinks, RenderGraph& graph,
                                  AssemblyReport& out) noexcept;

    /// Compile and run the graph, and read back what the device passes produced. Step 9.
    ///
    /// CALL IT INSIDE THE HOST'S DEVICE FRAME — between `Device::begin_frame()` and `end_frame()`.
    /// The executor acquires its command buffer from the device's current frame, and the frame
    /// boundary is the host's loop's rather than a renderer's: `src/runtime/` owns the `while
    /// (running)` and this module must not open a second one.
    ///
    /// A host with frames in flight passes `ExecuteOptions::wait_previous_submissions`: the
    /// histories, the output and the transients are one copy each, so the device's frames keep
    /// their order while the host's run ahead of them.
    [[nodiscard]] Status execute(GraphExecutor& executor, RenderGraph& graph, AssemblyReport& out,
                                 const ExecuteOptions& options = {}) noexcept;

    // --- What the caller's record callbacks read ------------------------------------------
    //
    // Everything a pass needs and cannot build for itself, published as a view onto the
    // assembly's own workspace. Valid until the next `assemble`.

    [[nodiscard]] const DrawList& draws() const noexcept { return draws_; }
    /// The draws of one sort layer — `render::SortLayer::Opaque` and `Transparent` are the two a
    /// forward frame has passes for. A half-open range into `draws().items`.
    [[nodiscard]] Span<const render::DrawItem> layer(render::SortLayer layer) const noexcept;
    /// The casters the camera did not see (`AssemblyView::shadow_casters`): the shadow pass draws
    /// them after its opaque layer, and no other pass draws them. A range at the end of
    /// `draws().items`.
    [[nodiscard]] Span<const render::DrawItem> unseen_casters() const noexcept;
    /// The casters only a spot shadow view needs, after `unseen_casters()` in `draws().items`.
    [[nodiscard]] Span<const render::DrawItem> spot_casters() const noexcept;
    /// Whether the draws of a GPU scene slot are in spot shadow view `view`'s map.
    [[nodiscard]] bool spot_casts(u32 gpu_slot, u32 view) const noexcept {
        return casts_in(gpu_slot, kFirstSpotView + view);
    }
    /// Whether they are in cascade `cascade` of the sun's maps.
    [[nodiscard]] bool cascade_casts(u32 gpu_slot, u32 cascade) const noexcept {
        return casts_in(gpu_slot, cascade);
    }
    /// Whether they are in the sun's map of the whole world. All are, in a frame that does not say
    /// who reads that map.
    [[nodiscard]] bool sun_world_casts(u32 gpu_slot) const noexcept {
        return !sun_world_chosen_ || casts_in(gpu_slot, kSunWorldView);
    }
    /// Say which shadow tile a light of the assembled frame was given, before it is uploaded.
    void set_light_shadow_slot(u32 light, u32 slot) noexcept {
        if (light < lights_.size()) {
            lights_[light].shadow_slot = slot;
        }
    }
    [[nodiscard]] const ClusterAssignment& clusters() const noexcept { return clusters_; }
    [[nodiscard]] const ClusterGrid& cluster_grid() const noexcept { return grid_; }
    /// The view's decals in APPLICATION ORDER, as indices into `AssemblyView::decals`: entry `r` is
    /// the decal a cluster list names by rank `r`. `decal_application_order`'s — ascending sort
    /// order, ties on id — so the order is total and independent of the array the caller passed.
    [[nodiscard]] Span<const u32> decal_order() const noexcept { return decal_order_.span(); }
    [[nodiscard]] Span<const GpuLight> lights() const noexcept { return lights_.span(); }
    [[nodiscard]] const MaterialTable& materials() const noexcept { return materials_; }
    [[nodiscard]] MaterialTable& materials() noexcept { return materials_; }
    [[nodiscard]] const ForwardFrame& frame() const noexcept { return frame_; }
    [[nodiscard]] const FrameResources& resources() const noexcept { return frame_.resources(); }
    [[nodiscard]] TemporalFramework& temporal() noexcept { return temporal_; }
    [[nodiscard]] const TemporalFramework& temporal() const noexcept { return temporal_; }
    [[nodiscard]] ShadowPageCache& shadows() noexcept { return shadows_; }
    [[nodiscard]] const sky::SkyViewTable& sky() const noexcept { return sky_; }
    /// The ambient irradiance the sky contributes, for the frame's own ambient term.
    [[nodiscard]] Vec3 sky_irradiance() const noexcept { return sky_irradiance_; }
    [[nodiscard]] const AssemblyDescription& description() const noexcept { return description_; }

    /// The extent the scene is rendered at: `AssemblyDescription::render_width` and
    /// `render_height`, or the output extent when those are zero. What every scene pass records at.
    [[nodiscard]] u32 render_width() const noexcept { return render_width_; }
    [[nodiscard]] u32 render_height() const noexcept { return render_height_; }

    /// Render the scene at another extent from the next `assemble`: dynamic resolution. Refuses an
    /// empty extent, one larger than the output, and any extent other than the output for a frame
    /// whose temporal stage is not a producer's — nothing else reconstructs one from the other.
    ///
    /// The temporal framework is NOT told: its view stays at the output extent, so the history a
    /// temporal upscaler reconstructs into survives the change, which is what makes the internal
    /// resolution a lever an arbiter can move every period rather than a cut.
    [[nodiscard]] Status set_render_extent(u32 width, u32 height) noexcept;

    /// Hand the frame's `Temporal` stage to a producer from the next `assemble`, or take it back:
    /// what `AssemblyDescription::produced_temporal_stage` set at `initialize`, for a frame that
    /// was made with temporal anti-aliasing. `jitter` is the sequence of the stage in force. Taken
    /// back, the scene is rendered at the output's extent again and the frame is the one it was.
    /// Either way no history of the other stage is read. While a producer has it, the sinks must
    /// carry one.
    [[nodiscard]] Status set_temporal_producer(bool produced, const JitterConfig& jitter) noexcept;

    /// Turn the frame's `ScreenSpaceGi` stage on or off from the next `assemble`: what
    /// `AssemblyDescription::global_illumination` set at `initialize`, frame by frame. Off is the
    /// frame it always was — no pass, no target. Nothing `initialize` or `attach_device` created
    /// depends on it, so the switch costs nothing; a frame that turns it on needs the prepass
    /// normals, which `normal_prepass` (or a temporal post chain) keeps on throughout.
    void set_global_illumination(bool enabled) noexcept {
        description_.global_illumination = enabled;
    }

    /// Turn the frame's `VolumetricFog` stage on or off from the next `assemble`: what
    /// `PostChainConfig::volumetric_fog` set at `initialize`, frame by frame. Off is the frame it
    /// always was, with no pass declared. Nothing `initialize` created depends on it.
    void set_volumetric_fog(bool enabled) noexcept { description_.post.volumetric_fog = enabled; }

    /// Turn the frame's bloom on or off from the next `assemble`, with these settings: what
    /// `PostChainConfig::bloom` and `AssemblyDescription::bloom` set at `initialize`, frame by
    /// frame. Off is the frame it always was. Call it before `FrameRecorder::bind`, which hands the
    /// settings to its `BloomRenderer`. Nothing `initialize` created depends on it.
    void set_bloom(bool enabled, const BloomSettings& settings) noexcept {
        description_.post.bloom = enabled;
        description_.bloom = settings;
    }

    /// Turn the frame's `FogOfWar` stage on or off from the next `assemble`: a game that shows an
    /// observer the whole map, or a replay switched to one team's view. Off is the frame it always
    /// was. Nothing `initialize` created depends on it.
    void set_fog_of_war(bool enabled) noexcept { description_.fog_of_war = enabled; }

    /// Whether the next frame has an ambient occlusion stage, and a contact shadow one, for a
    /// caller that attaches them from one frame to the next. Set the description's `normal_prepass`
    /// too, so that the depth pipelines stand whatever this frame has.
    void set_ambient_occlusion(bool enabled) noexcept {
        description_.post.ambient_occlusion = enabled;
    }
    void set_contact_shadows(bool enabled) noexcept { description_.contact_shadows = enabled; }

    /// Whether the next frame has a depth of field stage, and a motion blur one, for a caller whose
    /// camera has them from one frame to the next. Motion blur needs `post.temporal_antialiasing`
    /// or `post.motion_blur` in the description, which make the pipelines that write motion.
    void set_depth_of_field(bool enabled) noexcept { description_.post.depth_of_field = enabled; }
    void set_motion_blur(bool enabled) noexcept { description_.post.motion_blur = enabled; }

    /// Turn the frame's `SelectionOutlines` stage on or off from the next `assemble`: a frame with
    /// nothing marked is the frame it always was. Nothing `initialize` created depends on it.
    void set_selection_outlines(bool enabled) noexcept {
        description_.selection_outlines = enabled;
    }

    /// Make the stochastic many-light path the frame's, or the clustered path again: what the
    /// lighting path selection decides each frame (`LightingPathSelector`).
    void set_many_lights(bool enabled) noexcept { description_.many_lights = enabled; }

    /// The frame's light elements in view space, in light order, when the lists are assigned on the
    /// device (`AssemblyDescription::device_light_assignment`); empty otherwise.
    [[nodiscard]] Span<const ClusterElement> light_elements() const noexcept {
        return light_elements_.span();
    }

private:
    [[nodiscard]] Status decide_features(const AssemblyView& view, FrameFeatures& features,
                                         AssemblyReport& out) const noexcept;
    [[nodiscard]] Status run_cull(const SpatialIndex& index, const AssemblyView& view,
                                  AssemblyReport& out) noexcept;
    [[nodiscard]] Status run_device_cull(const SpatialIndex& index, const AssemblyView& view,
                                         AssemblyReport& out) noexcept;
    [[nodiscard]] Status run_viewmodel_cull(const SpatialIndex& index, const AssemblyView& view,
                                            AssemblyReport& out) noexcept;
    [[nodiscard]] Status build_draws(const SpatialIndex& index, const FrameSinks& sinks,
                                     const AssemblyView& view, AssemblyReport& out) noexcept;
    /// Build `visible`'s draws and add them, records and all, to the end of the frame's list,
    /// with `set` ORed into and `clear` taken out of each record's flags.
    [[nodiscard]] Status append_draws(Span<const VisibleInstance> visible, const FrameSinks& sinks,
                                      u32 set, u32 clear, u32& count) noexcept;
    /// The opaque draws of the casters the camera's cull rejected, after everything it kept.
    [[nodiscard]] Status append_unseen_casters(const SpatialIndex& index, const AssemblyView& view,
                                               const FrameSinks& sinks,
                                               AssemblyReport& out) noexcept;
    /// The draws the spot shadow views need and the frame does not have yet, and `shadow_views_`.
    [[nodiscard]] Status append_spot_casters(const SpatialIndex& index, const AssemblyView& view,
                                             const FrameSinks& sinks) noexcept;
    /// `shadow_views_` for the sun's cascades.
    [[nodiscard]] Status mark_cascade_casters(const SpatialIndex& index, const AssemblyView& view,
                                              const FrameSinks& sinks,
                                              AssemblyReport& out) noexcept;
    /// Mark `casters_` as drawn in shadow view `view_bit`.
    [[nodiscard]] Status mark_casters(u32 view_bit) noexcept;
    /// Whether a GPU scene slot was marked so.
    [[nodiscard]] bool casts_in(u32 gpu_slot, u32 view_bit) const noexcept {
        const usize word = (usize{gpu_slot} * shadow_view_words_) + (view_bit / 32U);
        return view_bit / 32U < shadow_view_words_ && word < shadow_views_.size() &&
               ((shadow_views_[word] >> (view_bit % 32U)) & 1U) != 0U;
    }
    /// `casters_` without what `seen_` marks, as draws at the end of the list. How many.
    [[nodiscard]] Expected<u32, Error> append_caster_draws(const FrameSinks& sinks) noexcept;
    [[nodiscard]] Status check_materials(AssemblyReport& out) noexcept;
    [[nodiscard]] Status build_lights(const AssemblyView& view, AssemblyReport& out) noexcept;
    [[nodiscard]] Status add_decal_elements(const AssemblyView& view, AssemblyReport& out) noexcept;
    [[nodiscard]] Status request_shadow_pages(const AssemblyView& view,
                                              AssemblyReport& out) noexcept;
    /// Dirty what a light's own motion invalidated, before the pages are requested. Returns the
    /// number of lights that moved.
    [[nodiscard]] Status invalidate_moved_lights(const AssemblyView& view,
                                                 AssemblyReport& out) noexcept;
    [[nodiscard]] Status update_sky(const AssemblyView& view, AssemblyReport& out) noexcept;
    void remember_sky_irradiance(const AssemblyView& view, Vec3 eye) noexcept;
    [[nodiscard]] Status declare_frame(const AssemblyView& view, const FrameFeatures& features,
                                       const FrameSinks& sinks, RenderGraph& graph,
                                       AssemblyReport& out) noexcept;

    Allocator* allocator_ = nullptr;
    AssemblyDescription description_;
    ClusterGrid grid_;
    bool initialized_ = false;

    // Culling.
    CullWorkspace workspace_;
    CullResults results_;
    /// The weapon view's own survivors. Empty in a frame with no weapon view.
    CullResults viewmodel_results_;
    /// The shadow view's casters, and which spatial slots the camera saw.
    Array<VisibleInstance> casters_;
    Array<u8> seen_;
    /// The shadow views: the sun's cascades, its map of the whole world, and from here on the
    /// spots' and the lamps'.
    static constexpr u32 kSunWorldView = 4;
    static constexpr u32 kFirstSpotView = 5;
    /// For each GPU scene slot, the shadow views it casts in, a bit each, in as many words as this
    /// frame's views need. And where the draws only the spots need begin.
    Array<u32> shadow_views_;
    u32 shadow_view_words_ = 1;
    /// Whether `shadow_casters` leaves casters out for who reads the map.
    bool sun_world_chosen_ = false;
    u32 spot_begin_ = 0;
    Array<u32> previous_lod_levels_;

    // The draw list and its sort scratch.
    DrawList draws_;
    DrawSortScratch sort_;
    /// Where each sort layer begins in `draws_.items`, plus a terminator. Filled by the sort, so
    /// `layer()` is a subspan rather than a search.
    u32 layer_begin_[static_cast<usize>(render::SortLayer::Count) + 1] = {};

    // Lights and clusters.
    Array<GpuLight> lights_;
    Array<ClusterElement> elements_;
    Array<ClusterElement> light_elements_;
    ClusterAssignment clusters_;
    /// See `decal_order()`.
    Array<u32> decal_order_;

    // The other five of the eight.
    MaterialTable materials_;
    ShadowPageCache shadows_;
    /// Where each shadow-casting light was last frame, by its stable id. Kept across frames
    /// because "the light moved" is a comparison against the previous frame and there is nowhere
    /// else in the renderer that holds one.
    Array<LightPose> light_poses_;
    sky::SkyViewTable sky_;
    Vec3 sky_irradiance_{0.0F, 0.0F, 0.0F};
    /// What `sky_irradiance_` was integrated from, for `update_sky` to reuse it while they hold.
    bool sky_irradiance_cached_ = false;
    Vec3 sky_irradiance_eye_{0.0F, 0.0F, 0.0F};
    Vec3 sky_irradiance_sun_{0.0F, 0.0F, 0.0F};
    sky::Atmosphere sky_irradiance_atmosphere_{};
    /// Where the parallel irradiance writes one term per direction. Sized on first use and kept,
    /// so a steady-state frame does not allocate for it.
    Array<Vec3> irradiance_terms_;
    /// Borrowed, never owned; see `set_jobs()`.
    jobs::JobSystem* jobs_ = nullptr;
    TemporalFramework temporal_;
    ConsumerId temporal_consumer_;
    HistoryId history_;
    ForwardFrame frame_;

    // The device half.
    rhi::Device* device_ = nullptr;
    gpu_culling::GpuCullPass cull_pass_;
    GpuCullPublication published_;
    bool cull_pass_ready_ = false;
    /// True when this frame declared the device cull passes, so `execute` knows to read back.
    bool cull_pass_declared_ = false;
    vt::VirtualTextureFrame vt_frame_;
    bool vt_ready_ = false;
    bool vt_declared_ = false;

    /// Two device images retained across frames. `temporal_read_` names the last successfully
    /// completed history; the other image is this frame's write target.
    rhi::TextureHandle temporal_images_[2];
    /// What each history image was LEFT IN by the last executed frame, which is what it has to be
    /// imported as. `Undefined` means "the contents are discarded" (`rhi/types.h`), so importing
    /// the previous history as `Undefined` every frame told the device to throw away the one image
    /// the temporal resolve exists to read.
    rhi::ImageUse temporal_uses_[2] = {rhi::ImageUse::Undefined, rhi::ImageUse::Undefined};
    u32 temporal_read_ = 0;
    bool temporal_images_ready_ = false;
    bool temporal_declared_ = false;

    u64 frame_index_ = 0;

    /// See `render_width()`.
    u32 render_width_ = 0;
    u32 render_height_ = 0;
    /// The temporal producer this frame declared, told by `execute` that the frame ran.
    FrameStageDeclaration temporal_producer_{};
    bool temporal_produced_ = false;
    /// The many-light producer the last declared frame carried, told when the frame ran.
    FrameStageDeclaration many_lights_producer_{};
};

}  // namespace cy::rendering::assembly
