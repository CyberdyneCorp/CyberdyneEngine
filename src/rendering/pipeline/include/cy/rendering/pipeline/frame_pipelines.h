#pragma once
// THE LAYER ABOVE THE FRAME: pipeline state objects and the binding model they share. M8.c 1b.1.
//
// ================================================================================================
// THE WALL THIS MODULE EXISTS TO REMOVE, IN M8.b's CLOSING GATE'S OWN WORDS
// ================================================================================================
//
// > `FrameAssembly` hands each pass's record callback to its caller and the vertical slice supplies
// > none, which is why the slice's picture is DRAWN rather than CAPTURED. A person could build all
// > of M8.b and still not *see* it without writing their own renderer.
//
// M8.b's frame is real: eight modules called in an order, thirteen stages declared into the render
// graph, every barrier derived, the whole thing compiled and executed on a device with validation
// on. And it records nothing, because `FrameSinks::passes` is empty and `ForwardFrame` is explicit
// that "a pass with no callback still declares its resources" — a legitimate frame, and a blank
// one.
//
// The two seams M8.b left are `FrameSinks::passes` and `SceneIndex`. This module is what plugs into
// the first of them: the pipeline state objects, the descriptor sets, the uploads and the record
// callbacks. `frame_recorder.h` is where they meet.
//
// ================================================================================================
// WHAT IT OWNS, AND WHAT IT REFUSES TO OWN
// ================================================================================================
//
// **It owns the pipelines and the bindings.** Depth, opaque, transparent, temporal and tonemapping
// graphics pipelines, one pipeline layout, three descriptor set layouts on the engine's own set
// convention, and one sampler.
//
// **It owns no geometry.** A mesh's vertex and index buffers are the render server's, and this
// module holds no copy: `frame_recorder.h`'s `GeometrySource` is the seam a caller fills, exactly
// as `FrameSinks::surfaces` is the seam `FrameAssembly` leaves for the same reason.
//
// **It owns no policy.** It creates the pipelines the `PipelineSetup` it is handed names, and the
// setup is derived from an `AssemblyDescription` — the formats, the sample count and the feature
// set are already somebody else's decisions by the time they reach here.
//
// **It does not compile shaders.** The SPIR-V and MSL are committed (`shaders/frame_spirv.h` and
// `shaders/frame_msl.h`), because
// `CY_SHADER_SLANG` is off by default and off in Profile and Shipping, and because `shader-system`
// states outright that "a shipping build SHALL contain compiled backend-native shader artefacts and
// no Slang compiler". `src/rendering/shaders/cy/frame.slang` is the source and its header comment
// carries the invocations.
//
// ================================================================================================
// THE VERTEX STREAMS, AND THE ONE PLACE THE RHI CANNOT SPELL THE ENGINE'S FORMAT
// ================================================================================================
//
// `render::VertexStream` splits a mesh into streams so "a shadow pass over an interleaved vertex
// reads normals, UVs and colours it will not use" stops being true. The depth pipeline below binds
// streams 0 and 1 — it writes a normal and a velocity target and reads no texture coordinate — plus
// the previous positions its per-object motion is derived from, and the forward pipelines bind 0,
// 1, 2 and the lightmap's 3, which is `render::kDepthPassStreams` made structural rather than
// documented. `kDepthPassStreamCount` and `kForwardPassStreamCount` below are those two numbers,
// declared once because the pipeline and the recorder must agree about them.
//
// **`render::PackedNormalTangent` is two pairs of 16-bit SIGNED NORMALISED components and
// `rhi::Format` has no `Rgba16Snorm`.** So the normal stream this module binds is `Rgba16Sfloat`,
// carrying the same octahedral pair as half floats. That is a real difference from the engine's
// cooked mesh encoding and it is recorded here rather than hidden: closing it means adding a format
// to `src/backends/rhi/`, which is below this layer and not this module's to change.

#include <cy/backends/rhi/device.h>
#include <cy/backends/rhi/pipeline.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/rendering/lighting/cascades.h>

#include <cstddef>

namespace cy::rendering::pipeline {

// --- The descriptor set convention ------------------------------------------------------------
//
// `cy/backends/shader/reflection.h`'s, restated as the three indices this module's pipeline layout
// actually uses. Set 3 (per draw) is deliberately absent: the per-draw datum is one word and it is
// a push constant, which costs no descriptor traffic at all.

inline constexpr u32 kGlobalSet = 0;
inline constexpr u32 kViewSet = 1;
inline constexpr u32 kPassSet = 2;
inline constexpr u32 kSetCount = 3;

// --- Set 0 carries globals, material textures, and environment fields -------------------------
//
// THE REASON THE FORWARD PATH SAMPLED NOTHING, and it was not a missing feature anywhere. The RHI
// has had a global bindless table since M11.c's first half — declared at (set 0, binding 1) and
// (set 0, binding 2) by `cy/material.slang`, filled by `Device::bind_texture_globally`, made
// resident by `MaterialTextureTable` — and this module's set 0 carried `cy/globals.slang`'s block
// at binding 0 and nothing else. A PIPELINE BINDS ONE SET PER INDEX, so a program that wants both
// needs a set 0 that HAS both, and there was none.
//
// THE SLOT INDEX IS STILL THE DEVICE'S. What is written here at `array_index = slot` is the view
// the device's own table holds at that slot, and the slot is what `Device::bind_texture_globally`
// handed out; this module allocates no indices of its own. So a material's slot word means the
// same thing to this set, to the device's table, and to every other consumer of either — the two
// sets can differ in WHICH DESCRIPTORS ARE WRITTEN, never in what a number means. The frame's own
// set is what a pipeline layout on the engine's set convention can name; see
// `FrameBindings::set_material_textures`.
inline constexpr u32 kGlobalBindingGlobals = 0;
inline constexpr u32 kGlobalBindingMaterialTextures = 1;
inline constexpr u32 kGlobalBindingMaterialSampler = 2;
inline constexpr u32 kGlobalBindingEnvironmentFields = 3;
inline constexpr u32 kGlobalBindingCount = 4;

/// How many slots of the global table the frame's own set 0 can name.
///
/// A FIXED COUNT AND NOT THE DEVICE'S 16384: every allocation of this per-frame set costs that many
/// descriptors out of the frame's pool, and the pool holds 512 of them. A frame that is handed a
/// slot at or past this index is REFUSED naming both numbers rather than drawing a surface that
/// samples an unwritten descriptor — which is undefined, and looks like a texture on most drivers.
inline constexpr u32 kMaterialTextureSlots = 128;

/// How many spot shadow maps one frame draws (`spot_shadows.h`). `cy/frame.slang`'s
/// `kCyMaxSpotShadows`.
inline constexpr u32 kMaxSpotShadows = 8;
/// The most point lamps with shadow maps (`lamp_shadows.h`). `kCyMaxLampShadows`.
inline constexpr u32 kMaxLampShadows = 32;
inline constexpr u32 kLampShadowFaces = 6;
/// The most views of its own one frame draws into the maps of its spots and lamps.
inline constexpr u32 kMaxLocalShadowViews = kMaxSpotShadows + (kMaxLampShadows * kLampShadowFaces);
/// `sun_cascade_control[0]`'s flag, `cy/frame.slang`'s `kCySunShadowTiled`.
inline constexpr u32 kSunShadowTiled = 0x80000000U;

/// Field images sampled through `cy.field` at set 0, binding 3. This bounded table is written
/// alongside the frame globals so a material can sample a field without a per-draw descriptor.
inline constexpr u32 kEnvironmentFieldSlots = 16;

// The numbers are the SHADER's, reached from the RHI's own copy of them rather than written twice.
// `rhi/pipeline.h` says why they live there: "the shader declared these first".
static_assert(kGlobalSet == rhi::kGlobalTableSet);
static_assert(kGlobalBindingMaterialTextures == rhi::kGlobalTableTextureBinding);
static_assert(kGlobalBindingMaterialSampler == rhi::kGlobalTableSamplerBinding);

/// One resident texture as the frame's set 0 needs it: the slot the device gave it, and the view to
/// write there. `MaterialTextureTable::slots()` produces these.
struct MaterialTextureSlot {
    rhi::BindlessIndex slot = rhi::kInvalidBindlessIndex;
    rhi::TextureViewHandle view;
};

/// A packed `environment::FieldGpuImage` uploaded as a storage buffer. Its slot is the index
/// passed to `cyFieldSampleScene`, not a material texture slot.
struct EnvironmentFieldSlot {
    u32 slot = 0;
    rhi::BufferHandle image;
};

/// The sentinel `cy/frame.slang` spells `kCyNoMaterialTexture`: "no texture here". It is
/// `rhi::kInvalidBindlessIndex`, because the value it stands in for IS a bindless index — and zero
/// cannot do the job, since zero is a perfectly good slot of the table.
inline constexpr u32 kNoMaterialTexture = rhi::kInvalidBindlessIndex;

/// `cy/frame.slang`'s `kCySizedLights`: what every program that lights a surface is made a second
/// time with, for `CommandBuffer::bind_graphics_pipeline_alternative` in a frame whose lights have
/// no size (`FrameBindings::sized_lights`).
inline constexpr rhi::SpecializationConstant kUnsizedLights{40, 0};

/// Bindings within the view set. The same numbers `cy/frame.slang` declares, and the reason they
/// are named here is that the two files are the only places they appear.
inline constexpr u32 kViewBindingFrame = 0;
inline constexpr u32 kViewBindingLights = 1;
inline constexpr u32 kViewBindingClusterHeaders = 2;
inline constexpr u32 kViewBindingClusterIndices = 3;
inline constexpr u32 kViewBindingDrawInstances = 4;
inline constexpr u32 kViewBindingInstances = 5;
inline constexpr u32 kViewBindingMaterials = 6;
inline constexpr u32 kViewBindingCount = 7;

inline constexpr u32 kPassBindingSceneColor = 0;
inline constexpr u32 kPassBindingSampler = 1;
inline constexpr u32 kPassBindingHistory = 2;
inline constexpr u32 kPassBindingVelocity = 3;
inline constexpr u32 kPassBindingDepth = 4;
inline constexpr u32 kPassBindingCount = 5;

/// The vertex stream bindings, in `render::VertexStream`'s own order, and then the lightmap's.
inline constexpr u32 kPositionStream = 0;
inline constexpr u32 kNormalStream = 1;
inline constexpr u32 kUvStream = 2;
/// The DEPTH pipeline's third binding: last frame's model-space positions, the stream
/// `cyDepthVertex` derives per-object motion from. It shares binding 2 with the UVs only in number
/// — the forward pipelines bind UVs there and the depth pipeline binds this — and it is the
/// position stream bound a second time for a rigid mesh, or the other half of a skinned mesh's
/// double-buffered output (`DrawGeometry::previous_vertex_offset`).
inline constexpr u32 kPreviousPositionStream = 2;
/// The cooked `TexCoords2` stream. `render::VertexStream` has no entry for it — the render server
/// streams UV0 and nothing else — so it is the forward pipelines' own fourth binding, filled from
/// `GeometrySource::lightmap_uvs` or, where a source has none, from its UV0 buffer.
inline constexpr u32 kLightmapUvStream = 3;

inline constexpr u32 kPositionStreamStride = 12;   // Rgb32Sfloat
inline constexpr u32 kNormalStreamStride = 8;      // Rgba16Sfloat: octahedral normal, then tangent
inline constexpr u32 kUvStreamStride = 8;          // Rg32Sfloat
inline constexpr u32 kLightmapUvStreamStride = 8;  // Rg32Sfloat

/// How many streams each pass binds, declared ONCE because two files have to agree about it.
///
/// The depth pass takes the position and the packed normal and leaves the UVs alone — it writes a
/// normal and a velocity target and reads neither texture coordinate. `frame_pipelines.cpp`
/// declares this many vertex bindings on the pipeline and `frame_recorder.cpp` binds this many
/// buffers before the draw; when those were two literals they disagreed for three commits, and
/// every depth draw in that window fetched an attribute from a binding nothing was bound to.
///
/// THREE FOR THE DEPTH PASS since per-object motion: position, the packed normal, and the previous
/// positions at `kPreviousPositionStream`. Still no UVs.
///
/// The forward passes take the lightmap coordinates as a fourth stream. A draw without a lightmap
/// never reads them, and the recorder binds UV0 there for a source that has none, so every caller
/// that predates the stream binds what it always bound and draws what it always drew.
inline constexpr u32 kDepthPassStreamCount = 3;
inline constexpr u32 kForwardPassStreamCount = 4;

/// Encode a normal and a tangent into one 8-byte normal-stream vertex.
///
/// THE BRIDGE BETWEEN THE COOKED ENCODING AND THE RIGID VERTEX INPUT: the same two octahedral pairs
/// `render::PackedNormalTangent` stores as 16-bit signed normalised components, remapped to [0, 1]
/// and stored as half floats, which the rigid pipelines bind as `Rgba16Sfloat`. It was written when
/// `rhi::Format` had no `Rgba16Snorm`. Since issue #76 stage 3 it has one, and the SKINNED
/// pipelines (`PipelineSetup::skinned`) bind the skinning pass's `PackedNormalTangent` output in it
/// directly; the rigid streams keep this encoding, so every frame drawn before is the frame it was.
void pack_normal_stream(Vec3 normal, Vec3 tangent, u16 out[4]) noexcept;

/// The same vertex with two numbers of the surface's own where the tangent goes, for a vertex stage
/// that derives its tangent frame another way.
void pack_normal_scalars(Vec3 normal, f32 first, f32 second, u16 out[4]) noexcept;

// --- The blocks the shader reads ---------------------------------------------------------------

/// `cy/globals.slang`'s `CyGlobalsData`, at set 0 binding 0.
struct alignas(16) GlobalsData {
    f32 time_seconds = 0.0F;
    f32 delta_seconds = 0.0F;
    /// Exposure in stops. `cy/fullscreen.slang`'s resolve reads it and nothing else does.
    f32 exposure_stops = 0.0F;
    f32 wind_strength = 0.0F;
    f32 wind_direction_and_speed[4] = {0.0F, 0.0F, 0.0F, 0.0F};
};

static_assert(sizeof(GlobalsData) == 32);

/// `cy/frame.slang`'s `CyFrameData`, at set 1 binding 0. Every offset below is asserted against the
/// offsets Slang produced for the std140 block — see the static assertions at the foot of the file.
struct alignas(16) FrameViewData {
    /// Camera-relative to clip, as four explicit rows. See `frame.slang`'s header for why this is
    /// not a matrix type: a matrix in a constant block has a layout that is a property of the
    /// compiler's flags rather than of either side.
    f32 relative_to_clip[16] = {};
    /// Previous frame's unjittered camera-relative transform, used by the velocity prepass.
    f32 previous_relative_to_clip[16] = {};
    /// Camera-relative to view. Only the third row is read — the cluster slice needs a view-space
    /// depth — and all four are carried so a later pass needs no second upload.
    f32 relative_to_view[16] = {};
    /// rgb: the sky's irradiance, which is the frame's ambient term. w: occlusion strength.
    f32 ambient_and_occlusion[4] = {0.0F, 0.0F, 0.0F, 1.0F};
    /// xy: the render extent in pixels. zw: its reciprocal.
    f32 extent_and_inverse[4] = {};
    /// The cluster grid, bit for bit: `ClusterGrid` is asserted to be 32 bytes and to match
    /// `cy/cluster.slang`'s in `forward/cluster.h`, so this is a copy rather than a translation.
    u32 cluster_dimensions[3] = {0, 0, 0};
    u32 max_elements_per_cluster = 0;
    f32 near_plane = 0.1F;
    f32 far_plane = 1000.0F;
    f32 slice_scale = 0.0F;
    f32 slice_bias = 0.0F;
    /// x: lights. y: words per material block. z: `kClusterElementTypeCount`. w: 1 when the cluster
    /// lists were assigned and 0 when the frame had no grid, in which case the shading loop walks
    /// every light — a DECLARED fallback rather than a frame that quietly shades nothing.
    u32 counts[4] = {0, 0, 0, 0};
    /// Word offsets into a material block: base colour, roughness, metallic, emission. DERIVED from
    /// the `MaterialProgram` the table was described with, never hardcoded.
    u32 material_offsets[4] = {0, 0, 0, 0};
    /// x: history valid, y: history feedback, z: how many steps of its eight-bit sRGB target the
    /// resolve dithers over, zero — the default — being none. w reserved.
    f32 temporal_feedback[4] = {};
    /// current jitter in xy and previous jitter in zw, in pixel units.
    f32 temporal_jitter[4] = {};
    /// Word offsets of the material block's TEXTURE SLOTS: x base colour, y normal (OpenGL,
    /// green up), z occlusion-roughness-metallic, w emission. Each multiplies its factor. Derived
    /// from the `MaterialProgram` exactly as `material_offsets` above is.
    ///
    /// DEFAULTED TO "NONE", WHICH IS THE WHOLE OF THE BACKWARD COMPATIBILITY. `cy/frame.slang`
    /// samples nothing for a word that is `kNoMaterialTexture`, so a caller written before this
    /// field existed uploads the frame it always uploaded and photographs the picture it always
    /// photographed. A caller that wants a textured surface says so by writing this field, and
    /// then owns making the slots resident — see `FrameBindings::set_material_textures`.
    u32 material_textures[4] = {kNoMaterialTexture, kNoMaterialTexture, kNoMaterialTexture,
                                kNoMaterialTexture};
    /// Camera-relative to the selected directional light's clip space. Optional; shadow_control
    /// keeps existing frames unshadowed until the caller supplies a shadow map.
    f32 shadow_to_clip[16] = {};
    /// x: sampled texture slot, y: light index, z: map extent, w: enabled.
    u32 shadow_control[4] = {kNoMaterialTexture, 0, 0, 0};
    /// The ambient occlusion term. x: the set 0 texture slot holding
    /// `occlusion::AmbientOcclusionPass`'s target, or `kNoMaterialTexture` — the default, and the
    /// frame every caller that predates the field uploads. y: 1 to occlude the DIRECT term as well,
    /// `AmbientOcclusionSettings::apply_to_direct`, the non-physical option that is off by default.
    /// z: that option's strength, as `f32` bits. w: reserved.
    ///
    /// APPENDED, for the reason `material_textures` gives: every field another committed module
    /// reads stays where it was.
    u32 occlusion_control[4] = {kNoMaterialTexture, 0, 0, 0};
    /// Soft and contact shadows for the directional shadow. x: `kSoftShadowPcss` and
    /// `kSoftShadowContact` flags; y: the set 0 texture slot of `contact::ContactShadowPass`'s
    /// target, or `kNoMaterialTexture`; z: blocker search taps; w: filter taps. ZERO FLAGS, THE
    /// DEFAULT, IS THE FRAME'S 3x3 FILTER UNCHANGED. `lighting::write_soft_shadow_words` fills it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 soft_shadow_control[4] = {0, kNoMaterialTexture, 0, 0};
    /// `cy.shadow`'s `PcssShape`: x penumbra UV per unit of light-space depth, y smallest kernel
    /// (UV), z largest kernel (UV). w: unused.
    f32 soft_shadow_shape[4] = {};
    /// The irradiance volume. x: the set 0 texture slot holding the volume's packed probes
    /// (`gi::IrradianceVolume::pack_texels`), or `kNoMaterialTexture` — the default, and the flat
    /// ambient every caller that predates the field draws. yzw: probes along x, y and z.
    /// `light_probes::write_probe_volume` fills this and the two fields after it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 probe_volume_control[4] = {kNoMaterialTexture, 0, 0, 0};
    /// xyz: probe (0, 0, 0), camera-relative. w: probe spacing in metres.
    f32 probe_volume_origin[4] = {0.0F, 0.0F, 0.0F, 1.0F};
    /// x: the stored coefficients' scale. y: a query's normal offset, z: the visibility slack, in
    /// metres. w: reserved.
    f32 probe_volume_params[4] = {1.0F, 0.0F, 1.0F, 0.0F};
    /// The decal table. x: the set 0 texture slot of `decals::DecalTableTexture`, or
    /// `kNoMaterialTexture` — the default, and a frame with no decals, arithmetic for arithmetic
    /// the frame before them. y: the texture's rows. z: `decals::kDecalListsInTable` and
    /// `kDecalWalkAll`. w: reserved. `decals::write_decal_frame` fills it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 decal_control[4] = {kNoMaterialTexture, 0, 0, 0};
    /// Volumetric fog. x: the set 0 texture slot holding `fog::FogPass`'s volume, or
    /// `kNoMaterialTexture` — the default, and the unfogged frame every caller that predates the
    /// field draws. yzw: reserved.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 volumetric_fog_control[4] = {kNoMaterialTexture, 0, 0, 0};
    /// Per-object motion. x: the index in the instance buffer of the first PREVIOUS-frame row, or
    /// `kNoPreviousInstances` — the default, in which the prepass writes camera motion alone, as
    /// every frame before the field did. yzw: reserved. `FrameBindings::upload` writes it; a caller
    /// does not, because the previous rows are the ones the bindings uploaded the frame before.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 motion_control[4] = {0xFFFFFFFFU, 0, 0, 0};
    /// The baked lightmap atlas. x, y, z: the set 0 texture slots of its planes; w: the encoding,
    /// `lightmap_bake::LightmapMode` plus one, where zero — the default — draws every surface as
    /// it was whatever its draw's `gi_address` says. `lightmaps::write_lightmaps` fills this and
    /// the field after it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 lightmap_control[4] = {kNoMaterialTexture, kNoMaterialTexture, kNoMaterialTexture, 0};
    /// x: a page's side in texels. y: pages, stacked down the texture. z: the gutter, in texels.
    /// w: the set 0 texture slot of the baked shadow mask, laid out like the planes, or
    /// `kNoMaterialTexture`.
    u32 lightmap_layout[4] = {0, 0, 0, kNoMaterialTexture};
    /// The stationary lights the shadow mask shadows: channel c's light as an index into the
    /// frame's lights (`AssemblyView::lights`' order), or `kNoLightmapLight`. Read only for a
    /// lightmapped surface. `lightmaps::write_lightmaps` fills this and the two fields after it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 lightmap_shadow_lights[4] = {0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU, 0xFFFFFFFFU};
    /// The lights whose direct term the lightmap's texels already hold: a 128-bit set over frame
    /// light indices, light i in bit i % 32 of word i / 32. A lightmapped surface does not shade
    /// them again. Zero, the default, names none.
    u32 lightmap_direct_lights[4] = {0, 0, 0, 0};
    /// The frame's debug views. x: `kLightmapDensityView` draws every surface as the density its
    /// lightmap gives it against y (texels per metre, as `f32` bits) instead of lit;
    /// `kLightmapChartView` as the atlas rectangle it samples; `kGiDebugOverlayView` draws the GI
    /// debug view image at the set 0 texture slot z over the lit frame wherever its alpha is not
    /// zero (`write_gi_debug_overlay`). Zero, the default, is the lit frame. w: reserved.
    u32 lightmap_debug[4] = {0, 0, 0, 0};
    /// Dynamic global illumination. x: the set 0 texture slot of `gi_gpu::GpuScreenResolve`'s
    /// indirect diffuse target, or `kNoMaterialTexture` — the default, and the frame every caller
    /// that predates the field draws, arithmetic for arithmetic. y: the slot of its indirect
    /// specular target. z: the admission bits `gi_gpu::gi_admission` answers from
    /// `gi::exclusion_for()`. w: reserved. `gi_gpu::write_gi_control` fills it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 gi_control[4] = {kNoMaterialTexture, kNoMaterialTexture, 0, 0};
    /// Area lights and the stochastic many-light path. x: the set 0 texture slot of the LTC table
    /// (`lights_gpu::LtcTableTexture`), or `kNoMaterialTexture` — an area light then shades its
    /// diffuse term alone. y: the slot of the stochastic path's denoised direct irradiance. z: the
    /// slot of its resolved reservoir. w: `kStochasticLighting` when the stochastic path is the
    /// frame's. The defaults are the clustered frame as it was, arithmetic for arithmetic.
    /// `lights_gpu::write_lighting_control` fills it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 lighting_control[4] = {kNoMaterialTexture, kNoMaterialTexture, kNoMaterialTexture, 0};
    /// The frame's directional lights by index: x, y and z the first three in ascending order, w
    /// their count with `kDirectionalListed`. The forward pass shades exactly these instead of
    /// walking every light for them — the walk cost a frame of a thousand lights a thousand reads a
    /// pixel. Zero, the default, is the walk. `upload_for` fills it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 directional_lights[4] = {0, 0, 0, 0};
    /// The first-person weapon view: camera-relative to the VIEWMODEL's clip space — its own field
    /// of view and near plane, this frame's jitter, and its depth squeezed into the slice of the
    /// range nearest the eye — as four rows, then last frame's, unjittered and about this frame's
    /// camera. Read only by the `cyViewmodel*` vertex entries, for a draw carrying
    /// `render::kInstanceViewmodel`. `viewmodel::write_viewmodel` fills all three fields.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    f32 viewmodel_to_clip[16] = {};
    f32 previous_viewmodel_to_clip[16] = {};
    /// x: `viewmodel::kViewmodelContactShadows` — the weapon view's policies the forward pass
    /// applies. yzw: reserved. Zero, the default, is a frame with no weapon view.
    u32 viewmodel_control[4] = {0, 0, 0, 0};
    /// The spot shadow maps. x: the set 0 texture slot of `SpotShadowAtlas`, or
    /// `kNoMaterialTexture` — the default, and the frame every caller that predates the field
    /// draws. y: how many tiles were drawn. z: the slot of the `ShadowBlocks` of that atlas
    /// or of the point lamps', for lights that have a size. `write_spot_shadows` fills this and
    /// the field after it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 spot_shadow_control[4] = {kNoMaterialTexture, 0, 0, 0};
    /// Camera-relative to each tile's clip space, four rows a tile.
    f32 spot_shadow_to_clip[kMaxSpotShadows][16] = {};
    /// The sun's cascades (`sun_shadows.h`). x: how many, with `kSunShadowTiled` set when the
    /// texture `shadow_control[0]` names holds the world's map as a tile among others. Zero, the
    /// default, is one map that fills its texture, which is what every caller that predates the
    /// field draws. y: that tile's corner, x in the low half. z: a cascade's side in texels.
    /// `write_sun_shadows` fills this and the three fields after it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 sun_cascade_control[4] = {0, 0, 0, 0};
    /// Each cascade's corner, as above.
    u32 sun_cascade_corners[kMaxSunCascades] = {};
    /// x: the last part of a cascade's reach over which the next takes over. y: how much of the
    /// last cascade is used. z: `sun_softness`, zero for an edge of one width everywhere. w:
    /// `kWidestSunEdge` as a depth.
    f32 sun_cascade_blend[4] = {};
    /// From the clip space of `shadow_to_clip` to each cascade's: scale, offset x, offset y. w: the
    /// distance from the eye it reaches.
    f32 sun_cascades[kMaxSunCascades][4] = {};
    /// The shadow maps of the point lamps. x: the set 0 texture slot of their atlas
    /// (`LampShadowAtlas`), or `kNoMaterialTexture` — the default, in which every point lamp shines
    /// through what stands in its way. y: how many of the records below to read. zw: reserved.
    /// `write_lamp_shadows` fills this and the field after it.
    ///
    /// APPENDED, for the reason `material_textures` gives.
    u32 lamp_shadow_control[4] = {kNoMaterialTexture, 0, 0, 0};
    /// For each: x, the corner of its six faces, x in the low half; y, a face's side in texels,
    /// zero for none; z, the lamp's diameter in metres and w, how much of the shadow is used, both
    /// as `f32` bits.
    u32 lamp_shadows[kMaxLampShadows][4] = {};
    /// Each spot tile's lamp's diameter in metres. Zero has the edge a spot's shadow always had.
    /// `write_spot_shadows` fills it. APPENDED, for the reason `material_textures` gives.
    f32 spot_shadow_sizes[kMaxSpotShadows] = {};
};

/// `directional_lights[3]`'s flag, `cy/frame.slang`'s `kCyDirectionalListed`.
inline constexpr u32 kDirectionalListed = 0x80000000U;
/// The most directional lights `directional_lights` names; a frame with more walks every light.
inline constexpr u32 kMaxListedDirectionalLights = 3;

/// `lightmap_shadow_lights`' "no light has this channel" — `cy/frame.slang`'s `kCyNoLightmapLight`.
inline constexpr u32 kNoLightmapLight = 0xFFFFFFFFU;
/// `lightmap_debug[0]` for the texel-density view — `cy/frame.slang`'s `kCyLightmapDensityView`.
inline constexpr u32 kLightmapDensityView = 1U;
/// `lightmap_debug[0]` for the chart view — `cy/frame.slang`'s `kCyLightmapChartView`.
inline constexpr u32 kLightmapChartView = 2U;
/// `lightmap_debug[0]` for a GI debug view's image over the frame — `cy/frame.slang`'s
/// `kCyGiDebugOverlayView`.
inline constexpr u32 kGiDebugOverlayView = 3U;

/// Switch the frame to a GI debug view: the `Rgba8Unorm` image `gi::render_gi_debug_view` drew for
/// this view, at the frame's size, uploaded at set 0 texture slot `texture_slot`. The forward pass
/// draws it wherever its alpha is not zero and the lit surface elsewhere.
inline void write_gi_debug_overlay(u32 texture_slot, FrameViewData& view) noexcept {
    view.lightmap_debug[0] = kGiDebugOverlayView;
    view.lightmap_debug[1] = 0;
    view.lightmap_debug[2] = texture_slot;
    view.lightmap_debug[3] = 0;
}
/// Frame lights `lightmap_direct_lights` can name.
inline constexpr u32 kMaxLightmapDirectLights = 128;

/// `motion_control[0]` when a frame carries no previous instance rows — `cy/frame.slang`'s
/// `kCyNoPreviousInstances`.
inline constexpr u32 kNoPreviousInstances = 0xFFFFFFFFU;

/// `soft_shadow_control[0]`'s bits, `cy/frame.slang`'s `kCySoftShadowPcss` and
/// `kCySoftShadowContact`.
inline constexpr u32 kSoftShadowPcss = 1U;
inline constexpr u32 kSoftShadowContact = 2U;

static_assert(sizeof(FrameViewData) == 2032, "CyFrameData's std140 block is 2032 bytes");
static_assert(offsetof(FrameViewData, spot_shadow_sizes) == 2000);
static_assert(offsetof(FrameViewData, lamp_shadow_control) == 1472);
static_assert(offsetof(FrameViewData, lamp_shadows) == 1488);
static_assert(offsetof(FrameViewData, sun_cascade_control) == 1360);
static_assert(offsetof(FrameViewData, sun_cascade_corners) == 1376);
static_assert(offsetof(FrameViewData, sun_cascade_blend) == 1392);
static_assert(offsetof(FrameViewData, sun_cascades) == 1408);
static_assert(offsetof(FrameViewData, spot_shadow_control) == 832);
static_assert(offsetof(FrameViewData, spot_shadow_to_clip) == 848);
static_assert(offsetof(FrameViewData, viewmodel_to_clip) == 688);
static_assert(offsetof(FrameViewData, previous_viewmodel_to_clip) == 752);
static_assert(offsetof(FrameViewData, viewmodel_control) == 816);
static_assert(offsetof(FrameViewData, directional_lights) == 672);
static_assert(offsetof(FrameViewData, gi_control) == 640);
static_assert(offsetof(FrameViewData, lighting_control) == 656);
static_assert(offsetof(FrameViewData, lightmap_shadow_lights) == 592);
static_assert(offsetof(FrameViewData, lightmap_direct_lights) == 608);
static_assert(offsetof(FrameViewData, lightmap_debug) == 624);
static_assert(offsetof(FrameViewData, decal_control) == 512);
static_assert(offsetof(FrameViewData, volumetric_fog_control) == 528);
static_assert(offsetof(FrameViewData, motion_control) == 544);
static_assert(offsetof(FrameViewData, lightmap_control) == 560);
static_assert(offsetof(FrameViewData, lightmap_layout) == 576);
static_assert(offsetof(FrameViewData, soft_shadow_control) == 432);
static_assert(offsetof(FrameViewData, soft_shadow_shape) == 448);
static_assert(offsetof(FrameViewData, occlusion_control) == 416);
static_assert(offsetof(FrameViewData, probe_volume_control) == 464);
static_assert(offsetof(FrameViewData, probe_volume_origin) == 480);
static_assert(offsetof(FrameViewData, probe_volume_params) == 496);
static_assert(offsetof(FrameViewData, material_textures) == 320);
static_assert(offsetof(FrameViewData, shadow_to_clip) == 336);
static_assert(offsetof(FrameViewData, shadow_control) == 400);
static_assert(offsetof(FrameViewData, previous_relative_to_clip) == 64);
static_assert(offsetof(FrameViewData, relative_to_view) == 128);
static_assert(offsetof(FrameViewData, ambient_and_occlusion) == 192);
static_assert(offsetof(FrameViewData, extent_and_inverse) == 208);
static_assert(offsetof(FrameViewData, cluster_dimensions) == 224);
static_assert(offsetof(FrameViewData, near_plane) == 240);
static_assert(offsetof(FrameViewData, counts) == 256);
static_assert(offsetof(FrameViewData, material_offsets) == 272);

/// `cy/frame.slang`'s `CyInstanceTransform`: one instance's placement, model to CAMERA-RELATIVE.
///
/// Supplied by the caller rather than read out of `render::GpuScene`, for the reason
/// `FrameAssembly` gives about the mesh table: the GPU scene is the render server's and this module
/// holds no second copy of it. A caller that has one publishes its rows here.
struct alignas(16) InstanceTransform {
    f32 row0[4] = {1.0F, 0.0F, 0.0F, 0.0F};
    f32 row1[4] = {0.0F, 1.0F, 0.0F, 0.0F};
    f32 row2[4] = {0.0F, 0.0F, 1.0F, 0.0F};
    /// rgb: a per-instance tint the material's base colour is multiplied by. a: unused.
    f32 tint[4] = {1.0F, 1.0F, 1.0F, 1.0F};
};

static_assert(sizeof(InstanceTransform) == 64);

/// The one push constant: which draw is being recorded.
struct DrawPush {
    u32 draw_index = 0;
};

// --- The pipelines ------------------------------------------------------------------------------

/// What the pipelines are created for. Every field is a decision somebody else already made — the
/// formats and the sample count come off an `AssemblyDescription`, and the feature booleans come
/// off the `FrameFeatures` the post chain derived.
struct PipelineSetup {
    rhi::Format color_format = rhi::Format::Rgba16Sfloat;
    rhi::Format depth_format = rhi::Format::D32Sfloat;
    rhi::Format output_format = rhi::Format::Rgba8Unorm;
    u32 sample_count = 1;
    /// Create the alpha-blended pipeline. Off when `FrameFeatures::transparency` is off, in which
    /// case the frame declares no transparent pass for it to be bound in.
    bool transparency = true;
    /// Create the tonemapping resolve. Off when `FrameFeatures::post_process` is off, in which case
    /// the frame's colour target never reaches the output through this module.
    bool tonemap = true;
    /// The prepass attachments its shader writes. Velocity implies normal.
    bool prepass_normal = false;
    bool prepass_velocity = false;
    /// Create the SKINNED variants of the depth, opaque and transparent pipelines: the same state
    /// with the normal attribute declared `Rgba16Snorm` — the skinning pass's own frame encoding —
    /// and `cySkinnedDepthVertex` / `cySkinnedForwardVertex`. Off, the default, creates nothing a
    /// frame before skinned draws did not create. Appended, so a brace-initialised setup keeps its
    /// meaning.
    bool skinned = false;
    /// Create the WEAPON VIEW's variants of the depth, opaque and transparent pipelines — the same
    /// state with `cyViewmodelDepthVertex` / `cyViewmodelForwardVertex`, which project through the
    /// viewmodel's rows (`FrameViewData::viewmodel_to_clip`) — and, with `skinned`, their skinned
    /// forms. A draw carrying `render::kInstanceViewmodel` binds them. Off, the default, creates
    /// nothing a frame before the weapon view did not create. Appended.
    bool viewmodel = false;
    /// The most samples along a slant a material texture is read with, clamped to the device's.
    /// This and not the texture table's own sampler: the frame binds its own over that one. One,
    /// the default, reads what every frame before this did.
    f32 material_anisotropy = 1.0F;
    /// Shadow maps are depth attachments and nothing beside them: what casts has no fragment stage,
    /// unless its material cuts holes in it. The lights' maps have to be made for it (`depth_only`
    /// of the atlases). Off, the default, a fragment stage writes the depth into a colour
    /// attachment as well, which is the map that is read.
    bool shadow_depth_only = false;
};

/// What a see-through surface's colour does to what is behind it.
enum class SeeThroughEffect : u8 {
    /// Hides as much of it as the alpha says, and is added: light that is already times the alpha.
    Cover,
    /// Is added. The alpha is not read.
    Add,
    /// Multiplies it, each channel by itself: the tint of a glass.
    Tint
};

/// Which pipeline a pass binds.
enum class FramePipelineKind : u8 {
    Depth = 0,
    Opaque,
    Transparent,
    Resolve,
    Temporal,
    Shadow,
    Count,
};

inline constexpr u32 kFramePipelineKindCount = static_cast<u32>(FramePipelineKind::Count);

[[nodiscard]] const char* frame_pipeline_kind_name(FramePipelineKind kind) noexcept;

/// The pipeline state objects one view's frame binds, and the layout they share.
///
/// Created once and held across frames: a pipeline is the expensive thing in a renderer and
/// `shader-system`'s `PipelineStateCache` states outright that "blocking the frame to compile a
/// pipeline state SHALL NOT occur in shipping builds". Nothing here is created inside `assemble`.
class FramePipelines {
public:
    FramePipelines() noexcept = default;
    ~FramePipelines();

    FramePipelines(const FramePipelines&) = delete;
    FramePipelines& operator=(const FramePipelines&) = delete;
    FramePipelines(FramePipelines&&) = delete;
    FramePipelines& operator=(FramePipelines&&) = delete;

    /// Create the modules, the layouts and the pipelines. Call once.
    ///
    /// Refuses a zero sample count and a sample count that is not 1, 2, 4 or 8, for the reason
    /// `ForwardFrame::build` refuses the same thing: a pipeline created with a count the frame's
    /// attachments do not have is a validation error at draw time rather than at creation time.
    [[nodiscard]] Status initialize(rhi::Device& device, const PipelineSetup& setup) noexcept;

    /// Release everything. Idempotent, and called by the destructor — a caller that tears down
    /// while the device is still busy calls `rhi::Device::wait_idle()` first, which is the same
    /// contract every other device-owning object in the tree states.
    void shutdown() noexcept;

    [[nodiscard]] bool ready() const noexcept { return ready_; }
    [[nodiscard]] const PipelineSetup& setup() const noexcept { return setup_; }

    [[nodiscard]] rhi::PipelineLayoutHandle layout() const noexcept { return layout_; }
    [[nodiscard]] rhi::DescriptorSetLayoutHandle set_layout(u32 set) const noexcept;
    [[nodiscard]] rhi::GraphicsPipelineHandle pipeline(FramePipelineKind kind) const noexcept;
    /// The pipeline a SKINNED draw binds in a pass of `kind`: the skinned variant for depth, opaque
    /// and transparent, and the standard shadow pipeline — which reads the position alone, so a
    /// skinned position stream needs nothing else. Null for any other kind, and for every kind when
    /// the pipelines were created without `PipelineSetup::skinned`.
    [[nodiscard]] rhi::GraphicsPipelineHandle skinned_pipeline(
        FramePipelineKind kind) const noexcept;
    /// The pipeline a WEAPON VIEW draw binds in a pass of `kind`: the viewmodel variant of depth,
    /// opaque and transparent — rigid or `skinned` — and the standard shadow pipeline, because a
    /// weapon that casts into the world's shadow map casts from where it is in the world. Null for
    /// any other kind, and for every kind when the pipelines were created without
    /// `PipelineSetup::viewmodel` (or, for a skinned draw, without `PipelineSetup::skinned`).
    [[nodiscard]] rhi::GraphicsPipelineHandle viewmodel_pipeline(FramePipelineKind kind,
                                                                 bool skinned) const noexcept;
    /// Create a caller-owned geometry pipeline with compiled material shaders. The supplied
    /// layout must preserve the frame's sets 0-2 and may append material set 3. A fragment shader
    /// may replace the standard one in opaque and transparent passes; depth and shadow keep their
    /// fixed outputs. Graph vertex variants bind all three streams because expressions may read
    /// UVs.
    [[nodiscard]] Expected<rhi::GraphicsPipelineHandle, Error> create_vertex_variant(
        FramePipelineKind kind, rhi::ShaderModuleHandle vertex, rhi::PipelineLayoutHandle layout,
        rhi::ShaderModuleHandle fragment = {}) const noexcept;
    /// `create_vertex_variant` for a surface that decides which texels it covers: a leaf's cut-out.
    /// The fragment stage replaces the standard one in the depth, shadow or opaque pass and has to
    /// write what that pass writes — `CyDepthOutput`, the depth as one float, or the colour — and
    /// `cull` replaces the pass's own, so a card can have two sides. Opaque still tests depth
    /// EQUAL, so it shades what the depth variant kept. A `skinned` one reads the skinning pass's
    /// output, and last frame's positions as its fourth stream in the depth and shadow passes:
    /// `DrawPipelineSelection::skinned`.
    [[nodiscard]] Expected<rhi::GraphicsPipelineHandle, Error> create_surface_variant(
        FramePipelineKind kind, rhi::ShaderModuleHandle vertex, rhi::PipelineLayoutHandle layout,
        rhi::ShaderModuleHandle fragment, rhi::CullMode cull, bool skinned = false) const noexcept;
    /// The same for a surface drawn see-through, in the transparent pass, by a fragment stage that
    /// writes one colour: `effect` is what that colour does to the picture behind. The vertex stage
    /// and `skinned` are the opaque pass's.
    [[nodiscard]] Expected<rhi::GraphicsPipelineHandle, Error> create_see_through_variant(
        rhi::ShaderModuleHandle vertex, rhi::PipelineLayoutHandle layout,
        rhi::ShaderModuleHandle fragment, SeeThroughEffect effect, rhi::CullMode cull,
        bool skinned = false) const noexcept;
    /// The standard rigid vertex stage of the opaque and transparent passes: what a variant that
    /// replaces only the fragment hands `create_vertex_variant`. The depth prepass's positions are
    /// this stage's, which the opaque pass's EQUAL test relies on.
    [[nodiscard]] rhi::ShaderModuleHandle forward_vertex() const noexcept {
        return forward_vertex_;
    }
    [[nodiscard]] rhi::SamplerHandle linear_clamp() const noexcept { return sampler_; }
    /// The sampler bound at (set 0, binding 2) — `cy/material.slang`'s `cyMaterialSampler`.
    ///
    /// NOT `linear_clamp()`, and the difference is the picture rather than a preference. The post
    /// chain samples a full-screen target and wants clamped edges and no mip chain; a material
    /// samples an authored texture across a UV that tiles and wants REPEAT and the cooked mip
    /// levels. One sampler for both would either tile the scene colour or read a wrapped surface
    /// at level 0 and alias.
    [[nodiscard]] rhi::SamplerHandle material_sampler() const noexcept { return material_sampler_; }
    /// What `material_sampler` was made from, for a caller that wants one like it.
    [[nodiscard]] const rhi::SamplerDescription& material_sampler_description() const noexcept {
        return material_sampler_description_;
    }

    /// How many pipeline states were created. The number that separates "the layer is wired up"
    /// from "the layer exists": temporal resolve is retained even when a frame leaves it unused.
    [[nodiscard]] u32 created() const noexcept { return created_; }

private:
    [[nodiscard]] Status create_modules(rhi::Device& device) noexcept;
    [[nodiscard]] Status create_layouts(rhi::Device& device, f32 material_anisotropy) noexcept;
    [[nodiscard]] Status create_pipelines(rhi::Device& device, const PipelineSetup& setup) noexcept;
    [[nodiscard]] Status create_geometry_pipeline(rhi::Device& device, const PipelineSetup& setup,
                                                  FramePipelineKind kind) noexcept;
    [[nodiscard]] Status create_skinned_pipelines(rhi::Device& device,
                                                  const PipelineSetup& setup) noexcept;
    [[nodiscard]] Status create_viewmodel_pipelines(rhi::Device& device,
                                                    const PipelineSetup& setup) noexcept;
    [[nodiscard]] Status create_shadow_pipeline(rhi::Device& device) noexcept;
    [[nodiscard]] Expected<rhi::GraphicsPipelineHandle, Error> make_geometry_pipeline(
        rhi::Device& device, const PipelineSetup& setup, FramePipelineKind kind,
        rhi::ShaderModuleHandle vertex, rhi::PipelineLayoutHandle layout, bool graph_vertex,
        rhi::ShaderModuleHandle fragment = {}, bool skinned = false,
        rhi::CullMode cull = rhi::CullMode::Back,
        const SeeThroughEffect* effect = nullptr) const noexcept;
    [[nodiscard]] Expected<rhi::GraphicsPipelineHandle, Error> make_shadow_pipeline(
        rhi::Device& device, rhi::ShaderModuleHandle vertex, rhi::PipelineLayoutHandle layout,
        bool graph_vertex, rhi::ShaderModuleHandle fragment = {},
        // Front-face culling keeps the receiver from shadowing itself at a shallow sun angle.
        rhi::CullMode cull = rhi::CullMode::Front, bool skinned = false) const noexcept;
    [[nodiscard]] Status create_resolve_pipeline(rhi::Device& device,
                                                 const PipelineSetup& setup) noexcept;
    [[nodiscard]] Status create_temporal_pipeline(rhi::Device& device,
                                                  const PipelineSetup& setup) noexcept;

    rhi::Device* device_ = nullptr;
    PipelineSetup setup_;
    rhi::ShaderModuleHandle depth_vertex_;
    rhi::ShaderModuleHandle depth_fragment_;
    rhi::ShaderModuleHandle shadow_vertex_;
    rhi::ShaderModuleHandle shadow_fragment_;
    rhi::ShaderModuleHandle forward_vertex_;
    rhi::ShaderModuleHandle forward_fragment_;
    rhi::ShaderModuleHandle resolve_vertex_;
    rhi::ShaderModuleHandle resolve_fragment_;
    rhi::ShaderModuleHandle temporal_fragment_;
    rhi::ShaderModuleHandle skinned_depth_vertex_;
    rhi::ShaderModuleHandle skinned_forward_vertex_;
    rhi::ShaderModuleHandle viewmodel_depth_vertex_;
    rhi::ShaderModuleHandle viewmodel_forward_vertex_;
    rhi::ShaderModuleHandle skinned_viewmodel_depth_vertex_;
    rhi::ShaderModuleHandle skinned_viewmodel_forward_vertex_;
    rhi::DescriptorSetLayoutHandle sets_[kSetCount];
    rhi::PipelineLayoutHandle layout_;
    rhi::SamplerHandle sampler_;
    rhi::SamplerHandle material_sampler_;
    rhi::SamplerDescription material_sampler_description_;
    rhi::GraphicsPipelineHandle pipelines_[kFramePipelineKindCount];
    /// Indexed by `FramePipelineKind`; only depth, opaque and transparent are ever filled.
    rhi::GraphicsPipelineHandle skinned_[kFramePipelineKindCount];
    /// The weapon view's, rigid and skinned, indexed the same way and filled the same way.
    rhi::GraphicsPipelineHandle viewmodel_[kFramePipelineKindCount];
    rhi::GraphicsPipelineHandle skinned_viewmodel_[kFramePipelineKindCount];
    u32 created_ = 0;
    bool ready_ = false;
};

}  // namespace cy::rendering::pipeline
