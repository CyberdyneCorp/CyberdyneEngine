#pragma once
// The frame: the pass order, declared into the render graph. Tasks 4.3.2 and 4.3.3.
//
// `rendering-forward-clustered` — "Pass order" lists thirteen stages, in order, and requires that
// "WHEN ambient occlusion, SSR, and TAA are all disabled THEN their passes SHALL be absent from the
// graph and their targets unallocated". This file is that list, and the absence is not a branch in
// a renderer — it is a pass that was never declared, so the graph never allocates its target, never
// derives a barrier for it, and never records it.
//
// ================================================================================================
// THIS FILE DECLARES; IT DOES NOT RECORD
// ================================================================================================
//
// Every pass is declared with its reads and its writes and a record callback the CALLER supplies.
// That division is the M3 invariant seen from the pass author's side: `ForwardFrame` knows the
// frame STRUCTURE — what depends on what — and the caller knows how to draw. Neither one can write
// a barrier, because there is nowhere in either interface for one.
//
// The consequence worth stating: a pass with no callback still declares its resources, and the
// graph still derives every barrier around it. So a frame can be built, compiled and asserted on
// with no device, no shaders and no draws — which is what `unit.render_forward` does, and it is the
// reason the pass order is a test rather than a diagram.
//
// ================================================================================================
// WHY THE PREPASS MODE IS DERIVED AND NOT SET
// ================================================================================================
//
// "The pipeline SHALL render a depth prepass before shading, with a mode selected from what later
// passes require" — and its scenario: "WHEN SSAO is enabled and TAA is not THEN the prepass SHALL
// run in `DepthNormal` mode, and no motion vector target SHALL be allocated."
//
// So the mode is a FUNCTION of the feature set, computed by `select_prepass_mode()`, and the frame
// allocates exactly the targets that mode names. A settable mode would be a second source of truth
// that a feature toggle could contradict, and the symptom would be a velocity buffer nothing writes
// or a normal buffer SSAO reads and nobody filled.
//
// ================================================================================================
// THE DEPTH TEST AFTER THE PREPASS, WHICH IS A CONVENTION AND NOT AN OPTIMISATION
// ================================================================================================
//
// "WHEN the opaque pass runs THEN it SHALL test depth with `Equal` against the prepass result and
// SHALL NOT write depth." That is why the opaque pass declares `DepthStencilAttachmentRead` rather
// than `...Write`: the declaration is what the graph derives the barrier from, and a pass that
// declared a write would get a write barrier for a buffer it does not write and would serialise
// against the prepass for nothing.

#include <cy/backends/rhi/access.h>
#include <cy/backends/rhi/types.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/forward/bloom_chain.h>
#include <cy/rendering/forward/cluster.h>
#include <cy/rendering/graph/graph.h>

namespace cy::rendering {

/// `rendering-forward-clustered`'s three prepass modes.
enum class PrepassMode : u8 {
    /// Depth only. Nothing later needs prepass data.
    DepthOnly = 0,
    /// Depth plus octahedron-encoded normal and roughness. Screen-space effects need it.
    DepthNormal,
    /// The above plus motion vectors. Anything temporal needs it.
    DepthNormalVelocity,
    Count,
};

[[nodiscard]] const char* prepass_mode_name(PrepassMode mode) noexcept;

/// What a frame has switched on. Every one of these removes or adds passes rather than branching
/// inside them.
struct FrameFeatures {
    bool depth_prepass = true;
    bool ambient_occlusion = false;
    /// Screen-space contact shadows: a short trace toward the directional light through the
    /// prepass depth, which the opaque pass reads as an addition to the shadow map's visibility.
    /// `virtual-shadows` — "Contact and traced refinement". Off by default, and absent when off.
    bool contact_shadows = false;
    bool screen_space_gi = false;
    bool screen_space_reflections = false;
    /// Temporal antialiasing or temporal upscaling. Either one needs motion vectors.
    bool temporal = false;
    bool motion_blur = false;
    bool sky = true;
    bool transparency = true;
    /// A transparent material sampling scene colour needs a copy of the opaque result made before
    /// the transparent pass — "and the graph SHALL synchronise it", which it does because the copy
    /// is a declared pass and the read is a declared read.
    bool transparent_refraction = false;
    bool post_process = true;
    /// Depth of field: a gather driven by the physical circle of confusion, between the temporal
    /// stage and bloom — `FramePassKind::DepthOfField`, declared by its producer
    /// (`src/rendering/depth_of_field/`). Off by default, and absent rather than skipped when off.
    bool depth_of_field = false;
    /// Bloom's downsample and upsample chain, between the temporal stage and the post-process that
    /// applies exposure — `bloom_chain.h`. Off by default, and absent rather than skipped when off.
    bool bloom = false;
    /// Levels requested of the chain; `bloom_level_count` clamps it to what the extent can hold.
    u32 bloom_levels = 6;
    /// Selection outlines and unit highlights over the tonemapped colour — `SelectionOutlines`.
    /// Off by default, and absent when off. Needs the depth prepass: occluded parts are found by
    /// comparing each marked surface with the depth the prepass left.
    bool selection_outlines = false;
    bool ui = true;
    /// Virtual geometry's hardware rasteriser: a stage after the depth prepass that writes the
    /// visibility target and the frame's own depth. Off by default, and a caller turns it on by
    /// handing the frame to `vg::ForwardVisibility`, which supplies the stage's record callback —
    /// see the header comment on `FramePassKind::VirtualGeometry`.
    bool virtual_geometry = false;
    /// 1, 2, 4 or 8. Above 1 the colour and depth are resolved before the screen-space passes.
    u32 msaa_samples = 1;
    /// Volumetric fog: a froxel volume marched through the medium, lit through the directional
    /// shadow map, which the opaque pass reads to attenuate and add to every surface —
    /// `FramePassKind::VolumetricFog`. Off by default, and absent when off. Needs no prepass: the
    /// volume is a function of the view and the shadow map, not of the depth.
    bool volumetric_fog = false;
    /// Write the prepass normals whatever else is on: a frame that switches a normal-reading stage
    /// on and off from one frame to the next — the device GI an editor's viewport toggles — keeps
    /// one prepass, and so one set of depth pipelines. Changes no colour. Appended.
    bool normal_prepass = false;
    /// Copy the shaded colour before the transparent pass — the `OpaqueColorCopy` stage refraction
    /// declares — so a temporal producer can tell what translucency added to a pixel: its REACTIVE
    /// mask, the pixels whose history the motion vectors cannot carry (`ScreenSpaceStageInputs::
    /// opaque_color`). Only with `transparency`. Appended.
    bool reactive_mask = false;
    /// Fog of war: one team's visibility applied to every surface on linear HDR, after the temporal
    /// stage and before depth of field — `FramePassKind::FogOfWar`, declared by its producer
    /// (`src/rendering/fog_of_war/`). Off by default, and absent rather than skipped when off.
    /// Appended.
    bool fog_of_war = false;
    /// The stochastic many-light path — `FramePassKind::ManyLights`, declared by its producer,
    /// whose two targets the opaque pass samples. It reads the prepass normals, so it derives the
    /// `DepthNormal` prepass. Off by default — clustered lighting is the default shipping path —
    /// and absent rather than skipped when off. Appended.
    bool many_lights = false;
};

/// The mode the features require. See the header comment for why this is derived.
[[nodiscard]] PrepassMode select_prepass_mode(const FrameFeatures& features) noexcept;

/// The stages, in the specification's order. `FramePassKind` is what a caller attaches a record
/// callback to and what a statistics report attributes a timing to.
enum class FramePassKind : u8 {
    Prepare = 0,
    Shadow,
    DepthPrepass,
    DepthResolve,
    /// Virtual geometry's visibility pass: the visible clusters the traversal selected, drawn by a
    /// vertex and fragment shader into a one-word visibility target and into the frame's depth.
    ///
    /// NOT ONE OF THE SPECIFICATION'S THIRTEEN, and placed where it is for a reason the pass order
    /// can check. It writes the SAME depth the prepass wrote, so it comes after the prepass (and
    /// its MSAA resolve, which a frame with virtual geometry refuses) and before every stage that
    /// reads depth — the screen-space passes and the opaque pass's `Equal` test. A mesh and a
    /// cluster hierarchy then occlude one another through one depth buffer rather than being
    /// composited.
    VirtualGeometry,
    ClusterAssignment,
    AmbientOcclusion,
    /// Screen-space contact shadows — one of stage 4's screen-space passes, and declared by its
    /// producer (`src/rendering/contact_shadows/`) through `FrameStageDeclaration` as ambient
    /// occlusion is. NOT ONE OF THE SPECIFICATION'S THIRTEEN: `virtual-shadows` asks for the
    /// refinement without placing it, and it reads what the other screen-space passes read.
    ContactShadows,
    ScreenSpaceGi,
    /// Volumetric fog: the froxel volume filled, lit and integrated, declared by its producer
    /// (`src/rendering/fog/`) through `FrameStageDeclaration` as the contact shadows are. It is
    /// `rendering-post-processing`'s step 3, "volumetric fog composite", and it sits HERE rather
    /// than after shading because a forward renderer composites fog per surface: the opaque pass
    /// multiplies each surface by the volume's transmittance and adds its in-scattering. After the
    /// shadow pass, whose map it reads, and before the opaque pass, which reads it.
    VolumetricFog,
    Opaque,
    Sky,
    ScreenSpaceReflections,
    OpaqueColorCopy,
    Transparent,
    Resolve,
    Temporal,
    /// Step 7 of `rendering-post-processing`: depth of field, on linear HDR after the temporal
    /// resolve and before bloom and exposure. Declared by its producer
    /// (`src/rendering/depth_of_field/`) through `FrameStageDeclaration`, which reads the colour
    /// the chain has reached (`ScreenSpaceStageInputs::source`) and the depth, and whose last pass
    /// writes `FrameResources::depth_of_field`, the colour every later stage reads.
    DepthOfField,
    /// Step 8 of `rendering-post-processing`: motion blur, on the linear HDR colour the chain has
    /// reached (depth of field's, or the temporal resolve's) and before bloom, so a streak blooms
    /// as the light it is. Declared by its producer
    /// (`src/rendering/motion_blur/`) through `FrameStageDeclaration` — a tile reduction, a
    /// neighbourhood maximum and a gather are three dispatches, and only the graph can put a
    /// barrier between them.
    MotionBlur,
    /// Step 9 of `rendering-post-processing`: bloom, on linear HDR before exposure. Several graph
    /// passes, one callback — `ForwardFrame::bloom()` says which step a pass is.
    Bloom,
    PostProcess,
    /// Selection outlines and unit highlights, drawn over the tonemapped colour: a mask of the
    /// objects a game marked and an edge pass that composites their outlines. Declared by its
    /// producer (`src/rendering/selection/`) through `FrameStageDeclaration`, as the contact
    /// shadows are. NOT ONE OF THE SPECIFICATION'S THIRTEEN: it is display-referred like the
    /// interface, so it sits after the tone curve — an outline that bloomed, or that exposure
    /// scaled, would not be the colour the game asked for — and before the interface, which is
    /// drawn over the world and its outlines alike.
    SelectionOutlines,
    UiAndDebug,
    /// The blit that puts the last colour the frame produced into `output`. Declared ONLY when the
    /// composite did not already write the output directly — with post-processing on, tonemapping
    /// writes the swapchain image and this pass does not exist. It is a sub-stage of the
    /// specification's thirteenth rather than a fourteenth stage, and it is separate from `Present`
    /// because the two do different things: one moves pixels, the other moves a layout.
    Composite,
    /// The presentation transition. A RECORDLESS, side-effecting pass that declares
    /// `Access::Present` against the output and nothing else — so the graph derives the transition
    /// to the presentable layout the same way it derives every other one, and no renderer code
    /// names a layout. The same shape the M3 spike used for the host boundary.
    Present,
    /// Fog of war: the team's visibility texture uploaded and applied to the colour the chain has
    /// reached, on linear HDR after the temporal stage and BEFORE depth of field, motion blur and
    /// bloom — the fog is a property of the surfaces, so a lens blurs it and bloom sees a darkened
    /// light as the dimmer light it is. Declared by its producer (`src/rendering/fog_of_war/`)
    /// through `FrameStageDeclaration`, handed the colour as `source` and
    /// `FrameResources::fog_of_war` as `target`, which its last pass writes. NOT ONE OF THE
    /// SPECIFICATION'S THIRTEEN, and APPENDED: a kind's value is not its place in the order, which
    /// is the order `ForwardFrame` declares the stages in.
    FogOfWar,
    /// The stochastic many-light path: every local light importance-sampled per pixel with
    /// reservoir reuse, its visibility traced, its diffuse half denoised — `rendering-lighting-and-
    /// shadows`' "Stochastic many-light direct lighting". Declared by its producer
    /// (`src/rendering/lights_gpu/`) through `FrameStageDeclaration` after the screen-space passes
    /// and before the opaque pass, which reads its two imported targets in place of the cluster
    /// loop. NOT ONE OF THE SPECIFICATION'S THIRTEEN, and APPENDED, as `FogOfWar` is.
    ManyLights,
    /// The interface's HDR composite: a document that opted into HDR drawn onto the linear colour
    /// after motion blur and BEFORE bloom and the tone curve, so an emissive element blooms and is
    /// exposed like any other light (`ui-system`'s "HDR UI"). Declared only by a producer
    /// (`ui::render::UiRenderer::stage()` on a renderer created for the HDR format, in
    /// `FrameSinks::ui_hdr`); with none the stage does not exist and the frame is the frame it
    /// was. APPENDED, as `FogOfWar` is.
    UiHdr,
    Water,
    Count,
};

inline constexpr u32 kFramePassKindCount = static_cast<u32>(FramePassKind::Count);

[[nodiscard]] const char* frame_pass_kind_name(FramePassKind kind) noexcept;

/// A read a stage's record callback performs on a resource some other pass produced, declared so
/// the graph derives the dependency. `vertex_reads` below is the common case of this; a callback
/// that draws indirectly or pulls vertices out of storage buffers needs the general one.
struct FrameResourceRead {
    ResourceId resource = kInvalidResource;
    /// A READING intent. The graph refuses a writing one rather than deriving a wrong barrier.
    rhi::Access access = rhi::Access::VertexStorageRead;
};

/// A caller's record callback for one stage.
struct FramePassCallback {
    FramePassCallback() = default;
    FramePassCallback(RecordFn function, void* context,
                      Span<const ResourceId> resources = {}) noexcept
        : record(function), user(context), vertex_reads(resources) {}

    RecordFn record = nullptr;
    void* user = nullptr;
    /// Device buffers read by commands recorded through this callback. Declaring them here lets
    /// the graph derive compute-to-vertex barriers for caller-owned geometry producers.
    Span<const ResourceId> vertex_reads;
    /// Any other resources the callback reads, with the intent it reads them with.
    Span<const FrameResourceRead> reads;
};

/// What a stage that declares ITS OWN PASSES is handed: the prepass outputs it reads and the target
/// the rest of the frame reads it through.
struct ScreenSpaceStageInputs {
    ResourceId depth = kInvalidResource;
    ResourceId normal_roughness = kInvalidResource;
    /// The stage's product. The frame's later passes declare their reads against this resource, so
    /// the declarer's last pass must write it.
    ResourceId target = kInvalidResource;
    u32 width = 0;
    u32 height = 0;
    /// The frame's `GpuDrawInstance` records, for a stage that draws the frame's own geometry
    /// again — the selection mask — and must declare the read. Invalid when the frame has none.
    /// Appended, so a brace-initialised caller written before it keeps its meaning.
    ResourceId draw_instances = kInvalidResource;
    /// The colour a post-chain stage reads — the scene-referred colour the chain has reached, for
    /// a stage that writes a new one into `target`. Invalid for every stage that is not one.
    /// Appended, like `draw_instances`.
    ResourceId source = kInvalidResource;
    /// The prepass motion vectors, for a stage after the shading — motion blur. Invalid when the
    /// prepass writes none. Appended, as `draw_instances` is.
    ResourceId velocity = kInvalidResource;
    /// The colour the post chain has reached at this stage — depth of field's or the temporal
    /// resolve's output, for motion blur — which a stage that filters the picture reads. Appended,
    /// as above.
    ResourceId color = kInvalidResource;
    /// The extent the SCENE was rendered at. Every stage up to and including the temporal one is
    /// handed the scene's own targets at this extent, and `width`/`height` equal it for every stage
    /// before the temporal one. The temporal stage and every stage after it are handed the OUTPUT
    /// extent as `width`/`height`, which is larger when a temporal producer upscales. Appended.
    u32 render_width = 0;
    u32 render_height = 0;
    /// For the temporal stage: the colour before translucency, when the frame copies it
    /// (`FrameFeatures::reactive_mask`), from which a reactive mask is derived. Invalid otherwise.
    /// Appended.
    ResourceId opaque_color = kInvalidResource;
    /// For the temporal stage of a frame that renders below its output extent: the depth and motion
    /// targets at the OUTPUT extent the producer must write, because a stage after it — depth of
    /// field, motion blur, the selection outlines — reads them there. Invalid when nothing after
    /// the temporal stage reads depth. Every later stage is then handed these as its `depth` and
    /// `velocity`. Appended.
    ResourceId output_depth = kInvalidResource;
    ResourceId output_velocity = kInvalidResource;
    /// The frame's light records in device memory, which the prepare stage fills: for a stage that
    /// shades the frame's lights — the stochastic many-light path — and must declare the read.
    /// Invalid when the frame has no light. Appended.
    ResourceId lights = kInvalidResource;
};

/// Declares a stage as several passes. Returns the FIRST pass it declared, or `kInvalidPass` to
/// refuse — which fails the frame's build rather than leaving the stage out.
using DeclareStageFn = PassId (*)(RenderGraph& graph, const ScreenSpaceStageInputs& inputs,
                                  void* user) noexcept;

/// Told that the frame which declared a stage was executed and its fence passed. Whoever executes
/// the frame calls it — `assembly::FrameAssembly::execute` for the temporal stage — so a producer
/// that keeps history across frames swaps it only for a frame that ran.
using StageExecutedFn = void (*)(void* user) noexcept;

/// A stage whose producer needs more than one pass: ambient occlusion is a horizon search followed
/// by a filter cascade, and a barrier between two dispatches can only come from the graph, so the
/// producer declares the passes itself at the stage's position in the order. A null `declare` keeps
/// the stage the single pass `ForwardFrame` declares, with the caller's record callback.
struct FrameStageDeclaration {
    DeclareStageFn declare = nullptr;
    void* user = nullptr;
    /// Optional. See `StageExecutedFn`. Appended, so `{declare, user}` keeps its meaning.
    StageExecutedFn executed = nullptr;
};

/// Told, once, that the directional shadow pass is declared: for a pass of the caller's own that
/// reads what it draws, `FrameDescription::shadow_color`, before the passes that shade with it.
struct ShadowDrawnDeclaration {
    void (*declare)(RenderGraph& graph, ResourceId shadow_color, void* user) noexcept = nullptr;
    void* user = nullptr;
};

/// The resources one frame declares. `kInvalidResource` for anything the feature set left out —
/// which is how "their targets unallocated" is observable rather than asserted.
struct FrameResources {
    ResourceId depth = kInvalidResource;
    /// Multisample depth, when MSAA is on. `depth` is then the resolved single-sample copy.
    ResourceId depth_multisampled = kInvalidResource;
    ResourceId normal_roughness = kInvalidResource;
    ResourceId velocity = kInvalidResource;
    ResourceId color = kInvalidResource;
    ResourceId color_multisampled = kInvalidResource;
    ResourceId opaque_color_copy = kInvalidResource;
    ResourceId ambient_occlusion = kInvalidResource;
    /// The contact shadow term, imported by its producer. Only with
    /// `FrameFeatures::contact_shadows`.
    ResourceId contact_shadows = kInvalidResource;
    ResourceId screen_space_gi = kInvalidResource;
    ResourceId reflections = kInvalidResource;
    ResourceId temporal_previous = kInvalidResource;
    ResourceId temporal_history = kInvalidResource;
    /// The colour depth of field wrote: full resolution, the scene colour's format. Only with
    /// `FrameFeatures::depth_of_field`.
    ResourceId depth_of_field = kInvalidResource;
    /// The motion-blurred colour, imported by its producer. Only with `FrameFeatures::motion_blur`.
    ResourceId motion_blur = kInvalidResource;
    ResourceId post_color = kInvalidResource;
    /// The scene-referred colour the post-process reads: `color`, the temporal history, or the
    /// bloomed colour, whichever stage ran last before exposure.
    ResourceId post_source = kInvalidResource;
    /// Where the frame ends up: the caller's imported swapchain image, or a frame-owned texture
    /// when the caller imported none.
    ResourceId output = kInvalidResource;
    /// The cluster grid's two buffers, and the light list the assignment reads.
    ResourceId cluster_headers = kInvalidResource;
    ResourceId cluster_indices = kInvalidResource;
    ResourceId lights = kInvalidResource;
    /// `GpuDrawInstance` records, indexed by a draw's `first_instance`.
    ResourceId draw_instances = kInvalidResource;
    /// Virtual geometry's visibility target: one `(identity << 8) | triangle` payload a pixel,
    /// stored complemented so that a cleared texel reads as "no surface". Only with
    /// `FrameFeatures::virtual_geometry`.
    ResourceId visibility = kInvalidResource;
    /// The volumetric fog volume, imported by its producer. Only with
    /// `FrameFeatures::volumetric_fog`.
    ResourceId volumetric_fog = kInvalidResource;
    /// The screen-space GI stage's SECOND target — the indirect specular a producer that resolves
    /// both signals writes beside `screen_space_gi` — imported by that producer and read by the
    /// opaque pass. Only with `FrameFeatures::screen_space_gi` and a
    /// `FrameDescription::screen_space_gi_specular_target`. Appended.
    ResourceId screen_space_gi_specular = kInvalidResource;
    /// The temporal producer's colour at the output extent, which the post chain continues from.
    /// Only with `FrameDescription::temporal_stage`. Appended.
    ResourceId upscaled = kInvalidResource;
    /// The depth and motion at the output extent the temporal producer wrote for the stages after
    /// it — `ScreenSpaceStageInputs::output_depth` and `output_velocity`. Appended.
    ResourceId output_depth = kInvalidResource;
    ResourceId output_velocity = kInvalidResource;
    /// The fogged colour: the output extent, the scene colour's format, written by the fog of war
    /// producer. Only with `FrameFeatures::fog_of_war`. Appended.
    ResourceId fog_of_war = kInvalidResource;
    /// The stochastic path's two targets, imported by its producer and sampled by the opaque pass:
    /// the denoised direct irradiance and the resolved reservoir. Only with
    /// `FrameFeatures::many_lights`. Appended.
    ResourceId many_lights = kInvalidResource;
    ResourceId many_lights_reservoir = kInvalidResource;
};

/// One declared pass, so a caller can find a pass it wants to inspect or time.
struct FramePass {
    FramePassKind kind = FramePassKind::Count;
    const char* name = "";
    PassId pass = kInvalidPass;
};

struct FrameDescription {
    u32 width = 0;
    u32 height = 0;
    rhi::Format color_format = rhi::Format::Rgba16Sfloat;
    rhi::Format depth_format = rhi::Format::D32Sfloat;
    /// Octahedral normal in two channels and roughness in the rest — `rendering-forward-clustered`
    /// asks for 16-bit channels, which is what this format gives.
    rhi::Format normal_format = rhi::Format::Rgba16Sfloat;
    rhi::Format velocity_format = rhi::Format::Rg16Sfloat;
    /// Thirty-two bits is the visibility payload exactly: 24 of surface identity and 8 of triangle,
    /// the word `vg_visbuffer.slang`'s compute rasteriser packs beside its depth key.
    rhi::Format visibility_format = rhi::Format::R32Uint;
    FrameFeatures features;
    /// The grid the assignment pass dispatches over. `cluster_count() == 0` skips the pass, which
    /// is what a view with no lights costs.
    ClusterGrid cluster_grid;
    u32 light_count = 0;
    /// How many `GpuDrawInstance` records the frame's draws index. Sizes the buffer; zero skips it.
    u32 draw_instance_count = 0;
    /// The swapchain image, imported by the caller. `kInvalidResource` makes the frame create its
    /// own target, which is what a headless test and an offscreen capture want.
    ResourceId output = kInvalidResource;
    /// Optional directional shadow targets supplied by the view owner.
    ResourceId shadow_color = kInvalidResource;
    ResourceId shadow_depth = kInvalidResource;
    /// Device-backed temporal histories imported by the assembly. When absent, structural tests
    /// receive graph-owned stand-ins so the pass remains inspectable without a device.
    ResourceId temporal_previous = kInvalidResource;
    ResourceId temporal_current = kInvalidResource;
    /// The glow's own history, imported by whoever keeps it (`BloomRenderer::import_history`): the
    /// first level of the last frame's bloom, and the image for this frame's. Read only with
    /// `features.bloom` in a frame with motion vectors; without them the glow is this frame's.
    ResourceId bloom_previous = kInvalidResource;
    ResourceId bloom_current = kInvalidResource;
    /// The ambient occlusion target, imported by its producer. Absent, the frame creates the
    /// single-channel transient the stage has always declared. Read only with
    /// `features.ambient_occlusion`.
    ResourceId ambient_occlusion_target = kInvalidResource;
    /// The producer that declares the ambient occlusion stage's passes. See
    /// `FrameStageDeclaration`.
    FrameStageDeclaration ambient_occlusion_stage;
    /// The contact shadow target and the producer that declares its pass. Unlike ambient
    /// occlusion there is no single-pass fallback: with `features.contact_shadows` and no
    /// producer, `build()` refuses rather than declaring a pass nothing records.
    ResourceId contact_shadows_target = kInvalidResource;
    FrameStageDeclaration contact_shadows_stage;
    ShadowDrawnDeclaration shadow_drawn;
    /// The producer that declares the selection outline stage: its `target` is the colour the
    /// post chain ended in — the output, when post-processing tonemapped into it — which its last
    /// pass reads and writes. Like the contact shadows, there is no single-pass fallback.
    FrameStageDeclaration selection_outlines_stage;
    /// The producer that declares the depth of field stage: handed the colour the chain has
    /// reached as `source` and `FrameResources::depth_of_field` as `target`, which its last pass
    /// must write. No single-pass fallback, as for the outlines.
    FrameStageDeclaration depth_of_field_stage;
    /// The volumetric fog volume and the producer that declares its pass. Like the contact shadows
    /// there is no single-pass fallback: with `features.volumetric_fog` and no producer, `build()`
    /// refuses rather than declaring a pass nothing records.
    ResourceId volumetric_fog_target = kInvalidResource;
    FrameStageDeclaration volumetric_fog_stage;
    /// The motion blur target, imported by its producer, and the producer that declares the stage's
    /// passes. With `features.motion_blur` both are required — there is no single-pass stand-in —
    /// and the post chain continues from the target.
    ResourceId motion_blur_target = kInvalidResource;
    FrameStageDeclaration motion_blur_stage;
    /// The queue the cluster assignment runs on. Async compute where the device has one; the graph
    /// folds it onto graphics where it does not, from the same declarations.
    rhi::QueueKind cluster_queue = rhi::QueueKind::Graphics;
    /// Record callbacks, indexed by `FramePassKind`. A missing one declares the pass and records
    /// nothing, which is a legitimate frame — see the header comment.
    FramePassCallback callbacks[kFramePassKindCount] = {};
    /// The producer that declares the interface stage: handed the colour the chain ended in — the
    /// output, when post-processing tonemapped into it — as `target`, which its passes draw over.
    /// Null keeps the stage the single pass recorded by `callbacks[UiAndDebug]`. Only with
    /// `features.ui`. Appended, so a brace-initialised description keeps its meaning.
    FrameStageDeclaration ui_stage;
    /// The screen-space GI stage's producer and its two targets — `gi_gpu::GpuScreenResolve`, the
    /// per-pixel resolve and its denoiser. With a producer the stage is ITS passes, handed the
    /// prepass depth and normals and `screen_space_gi_target` as the target, and the opaque pass
    /// reads both targets; the specular one may be absent. A null `declare` keeps the stage the
    /// single pass, with a transient target and the caller's record callback, that it has always
    /// been. Only with `features.screen_space_gi`. Appended, as `ui_stage` is.
    ResourceId screen_space_gi_target = kInvalidResource;
    ResourceId screen_space_gi_specular_target = kInvalidResource;
    FrameStageDeclaration screen_space_gi_stage;
    /// THE OUTPUT EXTENT, when it is not the scene's. `width` and `height` above are the extent the
    /// scene is RENDERED at — every target from the prepass to the temporal stage — and these are
    /// the extent the frame ENDS at: the temporal producer's colour, depth of field, motion blur,
    /// bloom, the post-process, the outlines, the interface and a frame-owned output. Zero, the
    /// default, is the render extent: the frame every caller before temporal upscaling declared.
    /// Larger only with a `temporal_stage` producer, which is what reconstructs one from the other.
    /// Appended.
    u32 output_width = 0;
    u32 output_height = 0;
    /// The producer that declares the temporal stage — a temporal upscaler
    /// (`upscale::TemporalUpscalePass`, or a vendor module behind `upscale::Upscaler`). Handed the
    /// scene's colour, depth, motion and (with `features.reactive_mask`) pre-translucency colour at
    /// the render extent, and `FrameResources::upscaled` at the output extent as its target. It
    /// owns its history; the frame declares no `temporal_previous` or `temporal_history` beside it.
    /// Null keeps the stage the single resolve pass recorded by `callbacks[Temporal]`. Only with
    /// `features.temporal`. Appended.
    FrameStageDeclaration temporal_stage;
    /// The producer that declares the opaque colour copy — handed the shading target as `source`
    /// and `FrameResources::opaque_color_copy` as `target`, which its last pass must write. A
    /// temporal upscaler supplies one for its reactive mask, as a dispatch; null keeps the stage
    /// the single transfer pass recorded by `callbacks[OpaqueColorCopy]`. Appended.
    FrameStageDeclaration opaque_copy_stage;
    /// The producer that declares the fog of war stage — `fog_of_war::FogOfWarPass` — handed the
    /// colour the chain has reached as `source` and `FrameResources::fog_of_war` as `target`, which
    /// its last pass must write. No single-pass fallback: with `features.fog_of_war` and no
    /// producer, `build()` refuses. Appended.
    FrameStageDeclaration fog_of_war_stage;
    /// THE CLUSTER LISTS ON THE DEVICE: a producer that declares `FramePassKind::ClusterAssignment`
    /// as its own passes (`lights_gpu::GpuLightAssignment`), handed `cluster_headers_target` as the
    /// stage's `target`, and the two list buffers it writes — imported, because the frame's set 1
    /// binds them. Null keeps the stage the single pass, over buffers the frame creates, that it
    /// has always been. Both buffers or neither. Appended.
    FrameStageDeclaration cluster_assignment_stage;
    ResourceId cluster_headers_target = kInvalidResource;
    ResourceId cluster_indices_target = kInvalidResource;
    /// The light records in DEVICE memory: a buffer the caller imports, which the prepare stage
    /// copies the frame's lights into and the frame's set 1 binds, so the shading loop reads its
    /// lights from the device rather than across the bus from the host's upload ring. Absent, the
    /// frame creates its transient as it always did. Appended.
    ResourceId lights_target = kInvalidResource;
    /// The stochastic many-light path's producer and its two targets. With
    /// `features.many_lights` all three are required: there is no single-pass stand-in, and the
    /// opaque pass samples both targets. Appended.
    FrameStageDeclaration many_lights_stage;
    ResourceId many_lights_target = kInvalidResource;
    ResourceId many_lights_reservoir_target = kInvalidResource;
    /// The producer that declares the interface's HDR composite — a `ui::render::UiRenderer`
    /// created for `color_format` — handed the colour the chain has reached after motion blur as
    /// `target`, which it draws over before bloom. Null: no stage, and no pass. Appended.
    FrameStageDeclaration ui_hdr_stage;
    /// Optional single-sample water composite. Target and depth are the live attachments.
    FrameStageDeclaration water_stage;
};

/// Declares one view's frame into a graph.
///
/// Stateless between frames: `build()` clears and re-declares. A caller keeps one per view for its
/// arrays, not for its state.
class ForwardFrame {
public:
    explicit ForwardFrame(Allocator& allocator) noexcept;

    ForwardFrame(const ForwardFrame&) = delete;
    ForwardFrame& operator=(const ForwardFrame&) = delete;

    /// Declare every pass the feature set calls for, in the specification's order.
    ///
    /// Fails, rather than declaring a partial frame, when the description is inconsistent — a zero
    /// viewport, an MSAA count that is not 1, 2, 4 or 8. The graph's own `status()` is checked by
    /// the caller before it compiles; this one is checked here because a frame with half its passes
    /// would compile happily and render nothing.
    [[nodiscard]] Status build(RenderGraph& graph, const FrameDescription& description) noexcept;

    [[nodiscard]] const FrameResources& resources() const noexcept { return resources_; }
    [[nodiscard]] Span<const FramePass> passes() const noexcept { return passes_.span(); }
    [[nodiscard]] PrepassMode prepass_mode() const noexcept { return prepass_mode_; }
    /// The bloom chain this frame declared; `levels == 0` when bloom is off.
    [[nodiscard]] const BloomChain& bloom() const noexcept { return bloom_; }

    /// The pass declared for a stage, or `kInvalidPass` when the feature set left it out.
    [[nodiscard]] PassId pass_of(FramePassKind kind) const noexcept;

    /// The state the three declaration groups thread through each other. Public because the free
    /// functions that declare individual stages are file-local in frame.cpp and cannot see a
    /// private nested type; there is nothing in it a caller could usefully touch.
    struct BuildState;

private:
    Status declare_resources(RenderGraph& graph, const FrameDescription& description) noexcept;
    Status declare_passes(RenderGraph& graph, const FrameDescription& description) noexcept;
    /// The three groups the pass order divides into, split so that each is about its own stages
    /// rather than about the bookkeeping between them.
    void declare_prepare_and_depth(RenderGraph& graph, BuildState& state) noexcept;
    void declare_shading(RenderGraph& graph, BuildState& state) noexcept;
    void declare_post_chain(RenderGraph& graph, BuildState& state) noexcept;
    /// The temporal stage handed to `FrameDescription::temporal_stage`, with its output-extent
    /// targets.
    void declare_temporal_producer(RenderGraph& graph, BuildState& state) noexcept;
    /// The refusals the render and output extents and the temporal producer imply.
    [[nodiscard]] static Status check_output_extent(const FrameDescription& description) noexcept;

    /// Record a declared pass. A no-op for `kInvalidPass` — a stage the feature set left out — and
    /// a no-op once a failure has been recorded, so a declaration sequence reads as a sequence
    /// rather than as fifteen error checks. `status_` is what `build()` returns.
    void stage(FramePassKind kind, const char* name, PassId pass) noexcept;
    /// Hand a stage to the producer that declares its passes, and record the first of them.
    void declare_produced_stage(RenderGraph& graph, const BuildState& state,
                                const FrameStageDeclaration& producer, FramePassKind kind,
                                const char* name, ResourceId target,
                                ResourceId source = kInvalidResource) noexcept;

    Array<FramePass> passes_;
    FrameResources resources_{};
    BloomChain bloom_{};
    PrepassMode prepass_mode_ = PrepassMode::DepthOnly;
    Status status_;
};

}  // namespace cy::rendering
