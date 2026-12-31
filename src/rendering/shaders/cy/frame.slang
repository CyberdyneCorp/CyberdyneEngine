// The frame's own shaders: what `src/rendering/pipeline/` records into `FrameAssembly`'s passes.
// M8.c task 1b.1.
//
// ================================================================================================
// WHY THIS FILE EXISTS
// ================================================================================================
//
// M8.b assembled a frame out of the renderer's own parts and stopped one layer short:
// `FrameAssembly` hands each pass's record callback to its CALLER and every caller in the tree
// supplied none. So the frame was declared, compiled, barriered and executed — and recorded nothing.
// This module is the shading half of the layer that closes that: the entry points a pass binds, and
// nothing else.
//
// It is CONTENT, not code: the compiled modules are staged next to the standard library and the
// pipeline layer consumes SPIR-V. Everything below imports the standard library rather than
// restating it — `cy.brdf`, `cy.light`, `cy.cluster`, `cy.material`, `cy.packing` — which is what
// makes "the engine supplies a shader standard library" a fact about a shipped frame rather than a
// directory of unread modules.
//
// ================================================================================================
// FOUR EXPLICIT ROWS INSTEAD OF float4x4, FOR THE REASON samples/03-first-light GIVES
// ================================================================================================
//
// A matrix in a constant block has a layout that is a property of the compiler's flags rather than
// of this file, and `mul(M, v)` against `mul(v, M)` silently transposes the result. Rows and dot
// products have no convention for the two sides to disagree about. `cy.view`'s `CyViewData` is the
// engine's per-view block and declares `float4x4`; this module deliberately does NOT import it, so
// that the frame's correctness does not depend on which matrix-layout flag the shader cook ran
// with. tests/render/shaders/conventions.slang and samples/03-first-light/shaders/ made the same
// decision for the same reason.
//
// ================================================================================================
// THE DESCRIPTOR SET CONVENTION IS THE ENGINE'S, NOT THIS FILE'S
// ================================================================================================
//
// `cy/backends/shader/reflection.h`: set 0 global, set 1 view, set 2 pass, set 3 draw.
//
//   set 0, binding 0   cyGlobals            imported from cy.globals — time, delta, exposure, wind
//   set 0, binding 1   cyMaterialTextures[] imported from cy.material — the global texture table
//   set 0, binding 2   cyMaterialSampler    imported from cy.material — its one sampler
//   set 1, binding 0   cyFrame              this frame's view: rows, cluster grid, counts, offsets
//   set 1, binding 1   cyLights             `GpuLight`, which IS cy.light's `Light`, field for field
//   set 1, binding 2   cyClusterHeaders     `ClusterHeader{offset, count}` per (cluster, type)
//   set 1, binding 3   cyClusterIndices     the concatenated per-cluster lists
//   set 1, binding 4   cyDrawInstances      `GpuDrawInstance`, indexed by the draw's push constant
//   set 1, binding 5   cyInstances          the model-to-camera-relative rows, per GPU scene slot
//   set 1, binding 6   cyMaterialWords      the GPU material table, as words
//
// The per-draw index is a PUSH CONSTANT rather than a fourth set: it is one word, it changes per
// draw, and `rhi-and-render-graph`'s portability limit is 128 bytes — spending four of them here
// costs no descriptor traffic at all.
//
// ================================================================================================
// THE MATERIAL TABLE IS READ BY OFFSET, AND THE OFFSETS ARE DERIVED
// ================================================================================================
//
// M7's closing gate: "the material compiler fills a GPU material table nothing draws with". The
// opaque fragment shader below reads base colour, roughness, metallic and emission OUT OF THAT
// TABLE. It does not know where they are: `cyFrame.materialOffsets` carries the four word offsets,
// and the pipeline layer resolves them from the `MaterialProgram` the table was described with. A
// hardcoded offset here would be correct on the day it was written and wrong on a later day nobody
// can name, which is the same argument that made M1's reflection generated.
//
// ================================================================================================
// AND THE TEXTURE SLOTS ARE READ THE SAME WAY — M11.c task 3.7's last mile
// ================================================================================================
//
// Until this change `surfaceOf()` read FOUR CONSTANTS and sampled nothing, so every object in a
// frame the engine assembled was a flat colour whatever its material was cooked with. The pieces
// were all built and none of them met: `cy/material.slang` declared `cyMaterialTextures[]` at
// (set 0, binding 1), `rhi::Device::global_texture_table()` filled it, and
// `MaterialTextureTable` made cooked pixels resident in it — but this program's set 0 carried
// `cy/globals.slang`'s block at binding 0 and nothing else, AND A PIPELINE BINDS ONE SET PER
// INDEX. The set 0 this module is compiled against now carries BOTH, which is the whole of what
// was missing; `frame_pipelines.h` builds that layout and `frame_bindings.cpp` writes it.
//
// `cyFrame.materialTextures` carries the slot WORD OFFSETS, for the same reason `materialOffsets`
// carries the constant ones and with the same sentinel discipline — see the field.
//
// ================================================================================================
// REGENERATING THE COMPILED MODULES
// ================================================================================================
//
//   slangc frame.slang -target spirv -profile spirv_1_5 -I <shaders dir> \
//          -entry cyDepthVertex    -stage vertex   -o frame_depth_vertex.spv
//   slangc ... -entry cyForwardVertex   -stage vertex   -o frame_forward_vertex.spv
//   slangc ... -entry cyForwardFragment -stage fragment -o frame_forward_fragment.spv
//   slangc ... -entry cyDepthFragment   -stage fragment -o frame_depth_fragment.spv
//
// `src/rendering/pipeline/shaders/embed_spirv.py` turns them into the committed header, for the
// reason samples/03-first-light's does: `CY_SHADER_SLANG` is off by default and a milestone
// artefact that only runs on a machine with a shader toolchain is one nobody can run.
//
// For Metal, compile with CY_FRAME_METAL=1 and CY_MATERIAL_METAL_ARGUMENT_BUFFER=1. The view
// resources below form one argument buffer. `embed_msl.py` checks Slang's compacted entry indices
// and maps them to the RHI's fixed set and push slots. Set 0 carries the bounded material texture
// table at the RHI's argument indices: globals 0, textures 1..128, sampler 129.

module frame;

import cy.brdf;
import cy.cluster;
import cy.decal;
import cy.globals;
import cy.light;
import cy.material;
import cy.packing;
import cy.shadow;
import cy.spot_shadow_bias;
import cy.volumetric_fog;

/// The atlas' tiles, their side in texels and how many stand in a row. `pipeline::kMaxSpotShadows`,
/// `kSpotShadowTile` and `kSpotShadowColumns` are the same numbers.
public static const uint kCyMaxSpotShadows = 8u;
public static const uint kCySpotShadowTile = 512u;
public static const uint kCySpotShadowColumns = 4u;
static const uint kCySpotShadowRows = kCyMaxSpotShadows * 4u;
/// The most point lamps with shadow maps, the share of its side a face sees past its quarter of
/// the sphere on each side, and the nearest a caster is to a lamp. `pipeline::kMaxLampShadows`,
/// `kLampShadowGuard` and `kLampShadowNear` are the same numbers.
public static const uint kCyMaxLampShadows = 32u;
static const float kCyLampShadowGuard = 0.0390625;
static const float kCyLampShadowNear = 0.1;
/// The most cascades the sun has before the world's own map. `kMaxSunCascades` is the same number.
public static const uint kCyMaxSunCascades = 4u;

// --- The per-view block -------------------------------------------------------------------------

/// What one assembled frame tells its passes. `cy::rendering::pipeline::FrameViewData` is this
/// struct's C++ half and the two are asserted equal, field offset for field offset.
public struct CyFrameData
{
    /// Camera-relative space to clip space. Reversed-Z: near maps to 1, far to 0. See the header
    /// comment for why these are rows and not a `float4x4`.
    public float4 relativeToClipRow0;
    public float4 relativeToClipRow1;
    public float4 relativeToClipRow2;
    public float4 relativeToClipRow3;
    public float4 previousRelativeToClipRow0;
    public float4 previousRelativeToClipRow1;
    public float4 previousRelativeToClipRow2;
    public float4 previousRelativeToClipRow3;
    /// Camera-relative space to VIEW space. Only the third row is ever read — the cluster slice
    /// needs a view-space depth and nothing else does — but all four are carried so a pass that
    /// wants a view-space normal has them without a second upload.
    public float4 relativeToViewRow0;
    public float4 relativeToViewRow1;
    public float4 relativeToViewRow2;
    public float4 relativeToViewRow3;

    /// The sky's irradiance contribution, and the ambient occlusion strength in `w`.
    public float4 ambientAndOcclusion;
    /// xy: the render extent in pixels. zw: its reciprocal.
    public float4 extentAndInverse;

    public ClusterGrid clusterGrid;

    /// x: how many lights `cyLights` holds. y: how many words one material block is.
    /// z: `kClusterElementTypeCount`, so the header stride is data rather than a constant repeated
    /// on two sides. w: 1 when the cluster lists were assigned, 0 when the frame had no grid — in
    /// which case the shading loop walks every light instead, which is the honest fallback and is
    /// what a frame with `cluster_count() == 0` actually gets.
    public uint4 counts;
    /// Word offsets into a material block: base colour, roughness, metallic, emission. Derived from
    /// the `MaterialProgram`; see the header comment.
    public uint4 materialOffsets;
    /// x: previous history is valid. y: feedback weight.
    public float4 temporalFeedback;
    /// Current jitter in xy and previous jitter in zw, in pixel units.
    public float4 temporalJitter;
    /// Word offsets of the material block's TEXTURE SLOTS: x base colour, y normal, z packed
    /// occlusion-roughness-metallic, w emission. Any of them may be `kCyNoMaterialTexture`. Derived
    /// from the `MaterialProgram` exactly as `materialOffsets` above is, and for the same reason.
    ///
    /// APPENDED RATHER THAN INSERTED, which is what keeps the other committed modules valid:
    /// `cy/particle.slang` imports this module and its SPIR-V is embedded in
    /// `src/rendering/particles/shaders/`, compiled against the block as it was. Every field it
    /// reads is at the offset it was at, the buffer is simply longer than the block it declares,
    /// and it needs no regeneration. An INSERTED field would have moved `temporalJitter` under it.
    ///
    /// `kCyNoMaterialTexture` in x means THE FRAME DECLARED NO TEXTURED BASE COLOUR, and the
    /// surface below is the four constants it has always been. That is the default of
    /// `FrameViewData::material_textures`, so a caller that knows nothing about this field gets
    /// the frame it got before it existed — the picture does not change under a caller that did
    /// not ask for it, which is what keeps every committed capture in the tree honest.
    public uint4 materialTextures;
    /// Optional directional shadow map, appended to preserve existing frame-block offsets.
    public float4 shadowToClipRow0;
    public float4 shadowToClipRow1;
    public float4 shadowToClipRow2;
    public float4 shadowToClipRow3;
    /// x: frame texture slot; y: light index; z: map extent; w: enabled.
    public uint4 shadowControl;
    /// The ambient occlusion term, appended for the reason `materialTextures` gives. x: the frame
    /// texture slot of `occlusion::AmbientOcclusionPass`'s target — visibility in `.a` — or
    /// `kCyNoMaterialTexture`, which is the default and draws the frame as it was. y: 1 to occlude
    /// the direct term too, the non-physical option `rendering-post-processing` requires to be off
    /// by default. z: that option's strength, as float bits.
    public uint4 occlusionControl;
    /// Soft and contact shadows for the directional shadow above, appended for the reason
    /// `materialTextures` gives. x: flags — `kCySoftShadowPcss` filters with a blocker search and a
    /// penumbra from the light's angular radius, `kCySoftShadowContact` adds the contact term. y:
    /// the frame texture slot of `contact::ContactShadowPass`'s target, or `kCyNoMaterialTexture`.
    /// z: blocker search taps. w: filter taps. ZERO FLAGS, THE DEFAULT, IS THE 3x3 FILTER THE FRAME
    /// ALWAYS HAD, arithmetic for arithmetic.
    public uint4 softShadowControl;
    /// `PcssShape` as floats: x penumbra UV per unit of light-space depth, y smallest kernel (UV),
    /// z largest kernel (UV). w: unused.
    public float4 softShadowShape;
    /// The irradiance volume, appended for the reason `materialTextures` gives. x: the frame
    /// texture slot of the volume's packed probes (`gi::IrradianceVolume::pack_texels`), or
    /// `kCyNoMaterialTexture` — the default, which draws the flat ambient as it was. yzw: probes
    /// along x, y and z.
    public uint4 probeVolumeControl;
    /// xyz: probe (0, 0, 0), CAMERA-RELATIVE like every position here. w: probe spacing in metres.
    public float4 probeVolumeOrigin;
    /// x: the scale the stored coefficients were divided by. y: the normal offset of a query, and
    /// z: the visibility test's slack, both in metres. w: reserved.
    public float4 probeVolumeParams;
    /// The decal table, appended for the reason `materialTextures` gives. x: the frame texture slot
    /// of `decals::DecalTableTexture`, or `kCyNoMaterialTexture` — the default, which draws no
    /// decals and is the frame as it was. y: the texture's rows. z: `kCyDecalListsInTable` and
    /// `kCyDecalWalkAll`. w: reserved.
    public uint4 decalControl;
    /// Volumetric fog, appended for the reason `materialTextures` gives. x: the frame texture slot
    /// of `fog::FogPass`'s volume, or `kCyNoMaterialTexture` — the default, which draws every
    /// surface as it was lit. yzw: reserved.
    public uint4 volumetricFogControl;
    /// Per-object motion, appended for the reason `materialTextures` gives. x: the index in
    /// `cyInstances` of the first PREVIOUS-frame row — row `x + slot` is where instance `slot` was
    /// last frame, already expressed about this frame's camera — or `kCyNoPreviousInstances`, the
    /// default, in which case every instance is taken to be where it is now and the prepass writes
    /// camera motion alone, arithmetic for arithmetic what it always wrote. yzw: reserved.
    /// `pipeline::FrameBindings::upload` fills it from the rows it uploaded the frame before.
    public uint4 motionControl;
    /// The baked lightmap atlas, appended for the reason `materialTextures` gives. x, y, z: the
    /// frame texture slots of its planes (`lightmap_bake::LightmapTexels`), unused ones
    /// `kCyNoMaterialTexture`. w: the encoding — `kCyLightmapNone`, the default, which draws every
    /// surface as it was whatever its draw's `giAddress` says.
    public uint4 lightmapControl;
    /// x: a page's side in texels. y: pages, stacked down the texture. z: the gutter around every
    /// rectangle's interior, in texels. w: the frame texture slot of the baked shadow mask, laid
    /// out like the planes, or `kCyNoMaterialTexture`.
    public uint4 lightmapLayout;
    /// The stationary lights the shadow mask shadows, appended for the reason `materialTextures`
    /// gives: channel c's light, as an index into `cyLights`, or `kCyNoLightmapLight`. Read only
    /// for a lightmapped surface.
    public uint4 lightmapShadowLights;
    /// The lights whose DIRECT term the lightmap's texels already hold — a 128-bit set over
    /// indices into `cyLights`, light i in bit i % 32 of word i / 32. A lightmapped surface does
    /// not shade them again. Zero, the default, names none.
    public uint4 lightmapDirectLights;
    /// The frame's debug views. x: `kCyLightmapDensityView` draws every surface as the density its
    /// lightmap gives it against y — the target, texels per metre, as float bits — instead of lit;
    /// `kCyLightmapChartView` draws it as the atlas rectangle it samples; `kCyGiDebugOverlayView`
    /// draws the GI debug view in the texture at slot z (`gi::render_gi_debug_view`'s image, the
    /// frame's size) wherever its alpha is not zero, and the lit surface elsewhere. Zero, the
    /// default, is the lit frame. w: reserved.
    public uint4 lightmapDebug;
    /// Dynamic global illumination, appended for the reason `materialTextures` gives. x: the frame
    /// texture slot of `gi_gpu::GpuScreenResolve`'s indirect diffuse target, or
    /// `kCyNoMaterialTexture` — the default, which draws every surface as it was. y: the slot of its
    /// indirect specular target. z: the admission bits, `kCyGiAdmit*` — for each kind of surface,
    /// whether the frame's GI mode admits the dynamic sources there, which `gi::exclusion_for()`
    /// answered on the host. w: reserved. `gi_gpu::write_gi_control` fills it.
    public uint4 giControl;
    /// Area lights and the stochastic many-light path, appended for the reason `materialTextures`
    /// gives. x: the frame texture slot of the LTC table (`lights_gpu::LtcTableTexture`), or
    /// `kCyNoMaterialTexture` — an area light then shades its diffuse term alone. y: the slot of
    /// the stochastic path's denoised direct irradiance (`lights_gpu::ManyLightsPass`). z: the
    /// slot of its resolved reservoir — the selected light's index and its contribution weight. w:
    /// `kCyStochasticLighting` when the stochastic path is the frame's: the clustered loop then
    /// shades the directional lights alone. Zero, the default, is the clustered frame as it was.
    public uint4 lightingControl;
    /// The frame's directional lights by index, appended for the reason `materialTextures` gives:
    /// x, y, z the first three in ascending order, w their count with `kCyDirectionalListed`. Zero,
    /// the default, walks every light for them, as the frame always did.
    public uint4 directionalLights;
    /// The first-person weapon view, appended for the reason `materialTextures` gives: camera-
    /// relative space to the VIEWMODEL's clip space — its own field of view and near plane, the
    /// frame's jitter, and a depth squeezed into the slice of the range nearest the eye
    /// (`viewmodel::compress_depth`), so it is in front of every world surface past the world's
    /// near plane. Read only by the `cyViewmodel*` entry points at the end of this file, and only
    /// for a draw that carries `kCyInstanceViewmodel`; a frame with no weapon view never reads it.
    public float4 viewmodelToClipRow0;
    public float4 viewmodelToClipRow1;
    public float4 viewmodelToClipRow2;
    public float4 viewmodelToClipRow3;
    /// The same for last frame, unjittered and about THIS frame's camera, as
    /// `previousRelativeToClip` is: where the motion vectors of a weapon view come from.
    public float4 previousViewmodelToClipRow0;
    public float4 previousViewmodelToClipRow1;
    public float4 previousViewmodelToClipRow2;
    public float4 previousViewmodelToClipRow3;
    /// x: `kCyViewmodel*` flags — the weapon view's policies the forward pass applies. yzw:
    /// reserved. Zero, the default, is a frame with no weapon view.
    public uint4 viewmodelControl;
    /// The spot shadow maps, appended for the reason `materialTextures` gives. x: the frame texture
    /// slot of `pipeline::SpotShadowAtlas`, or `kCyNoMaterialTexture` — the default, in which every
    /// spot shines through what stands in its way. y: how many tiles were drawn. z: the
    /// slot of the blocks of that atlas or of the point lamps', for lights that have a size.
    /// `pipeline::write_spot_shadows` fills this and the field after it.
    public uint4 spotShadowControl;
    /// Camera-relative space to each tile's clip space, four rows a tile.
    public float4 spotShadowToClip[kCySpotShadowRows];
    /// The sun's cascades, appended for the reason `materialTextures` gives. x: how many, with
    /// `kCySunShadowTiled` set when the texture `shadowControl.x` names holds the world's map as a
    /// tile among others. Zero, the default, is one map that fills its texture. y: that tile's
    /// corner, x in the low half. z: a cascade's side in texels. w: the
    /// slot of the texture's blocks, for a sun that has a size.
    /// `pipeline::write_sun_shadows` fills this and the three fields after it.
    public uint4 sunCascadeControl;
    /// Each cascade's corner, as above.
    public uint4 sunCascadeCorners;
    /// x: the last part of a cascade's reach over which the next takes over. y: how much of the last
    /// cascade is used. z: the tangent of half the angle the sun is wide, zero for a shadow's edge of
    /// one width everywhere. w: the widest half of an edge, metres as a depth.
    public float4 sunCascadeBlend;
    /// From the clip space of `shadowToClip` to each cascade's: scale, offset x, offset y. w: the
    /// distance from the eye it reaches.
    public float4 sunCascades[kCyMaxSunCascades];
    /// The shadow maps of the point lamps, appended for the reason `materialTextures` gives. x: the
    /// frame texture slot of `pipeline::LampShadowAtlas`, or `kCyNoMaterialTexture` — the default,
    /// in which every point lamp shines through what stands in its way. y: how many of the records
    /// below to read. zw: reserved. `pipeline::write_lamp_shadows` fills this and the field after
    /// it.
    public uint4 lampShadowControl;
    /// For each: x, the corner of its six faces, x in the low half; y, a face's side in texels, zero
    /// for none; z, the lamp's diameter in metres and w, how much of the shadow is used, as floats.
    public uint4 lampShadows[kCyMaxLampShadows];
    /// Each spot tile's lamp's diameter in metres, appended for the reason `materialTextures` gives:
    /// zero, the default, has the edge it always had. `pipeline::write_spot_shadows` fills it.
    public float4 spotShadowSizes[2];
};

/// `CyDrawInstance::flags`' bit for a draw in the weapon view. `cy::render::kInstanceViewmodel` is
/// the same number. The bit next to it, 8, is `kInstanceReceivesShadow`.
public static const uint kCyInstanceViewmodel = 256u;
public static const uint kCyInstanceReceivesShadow = 8u;
/// `sunCascadeControl.x`'s flag. `kSunShadowTiled` is the same number.
public static const uint kCySunShadowTiled = 0x80000000u;

/// `viewmodelControl.x`'s bits. `cy::rendering::viewmodel::kViewmodelContactShadows` is the same
/// number: the weapon view's surfaces take the screen-space contact term as well as the shadow
/// map's. Off by default — see `viewmodel::ViewmodelShadowPolicy`.
public static const uint kCyViewmodelContactShadows = 1u;

/// `directionalLights.w`'s flag. `cy::rendering::pipeline::kDirectionalListed` is the same number.
public static const uint kCyDirectionalListed = 0x80000000u;

/// `lightingControl.w`'s bit. `cy::rendering::lights_gpu::kStochasticLighting` is the same number.
public static const uint kCyStochasticLighting = 1u;

/// `giControl.z`'s bits. `cy::rendering::gi_gpu::kGiAdmitPlain`, `kGiAdmitLightmapped` and
/// `kGiAdmitWithVolume` are the same numbers.
public static const uint kCyGiAdmitPlain = 1u;
public static const uint kCyGiAdmitLightmapped = 2u;
public static const uint kCyGiAdmitWithVolume = 4u;

/// `motionControl.x` when the frame carries no previous instance rows.
/// `cy::rendering::pipeline::kNoPreviousInstances` is the same number.
public static const uint kCyNoPreviousInstances = 0xFFFFFFFFu;

/// `softShadowControl.x`'s bits. `cy::rendering::pipeline::kSoftShadowPcss` and
/// `kSoftShadowContact` are the same numbers.
public static const uint kCySoftShadowPcss = 1u;
public static const uint kCySoftShadowContact = 2u;

/// `decalControl.z`'s bits. `cy::rendering::decals::kDecalListsInTable` and `kDecalWalkAll` are the
/// same numbers.
public static const uint kCyDecalListsInTable = 1u;
public static const uint kCyDecalWalkAll = 2u;

/// Where `applyFrameDecals` reads the rank of its i-th decal from.
static const uint kCyDecalRanksAll = 0u;
static const uint kCyDecalRanksTable = 1u;
static const uint kCyDecalRanksClusters = 2u;

/// "This material has no texture in this slot", and also "this frame reads no such slot".
///
/// It is `rhi::kInvalidBindlessIndex` — `~0u` — spelled on the shader side, because the value in
/// the material block IS a bindless index and the two sides must agree about which index means
/// nothing. Zero cannot: zero is a perfectly good slot of the global table, and a material block
/// that was never written would name it.
public static const uint kCyNoMaterialTexture = 0xFFFFFFFFu;

/// `lightmapControl.w`: `lightmap_bake::LightmapMode` plus one, so zero is "no lightmap".
public static const uint kCyLightmapNone = 0u;
public static const uint kCyLightmapIrradiance = 1u;
public static const uint kCyLightmapDirectional = 2u;
public static const uint kCyLightmapShL1 = 3u;

/// `lightmapShadowLights`: a channel no light has. `lightmaps::kNoLightmapLight` is the same number.
public static const uint kCyNoLightmapLight = 0xFFFFFFFFu;
/// `lightmapDebug.x`: the texel-density view. `lightmaps::kLightmapDensityView` is the same number.
public static const uint kCyLightmapDensityView = 1u;
/// `lightmapDebug.x`: the chart view. `pipeline::kLightmapChartView` is the same number.
public static const uint kCyLightmapChartView = 2u;
/// `lightmapDebug.x`: a GI debug view's image over the frame. `pipeline::kGiDebugOverlayView` is
/// the same number.
public static const uint kCyGiDebugOverlayView = 3u;

/// `GpuDrawInstance` — 32 bytes, the per-draw indirection `first_instance` names.
public struct CyDrawInstance
{
    public uint instanceSlot;
    public uint material;
    public uint parameterOffset;
    public uint giAddress;
    public uint layerMask;
    public uint lodAndFade;
    public uint surface;
    public uint flags;
};

/// One instance's placement, model to CAMERA-RELATIVE. Never world space (design.md §3).
public struct CyInstanceTransform
{
    public float4 row0;
    public float4 row1;
    public float4 row2;
    /// rgb: a per-instance tint the material's base colour is multiplied by. a: unused.
    public float4 tint;
};

public struct CyFrameViewSet
{
    public ConstantBuffer<CyFrameData> frame;
    public StructuredBuffer<Light> lights;
    public StructuredBuffer<uint2> clusterHeaders;
    public StructuredBuffer<uint> clusterIndices;
    public StructuredBuffer<CyDrawInstance> drawInstances;
    public StructuredBuffer<CyInstanceTransform> instances;
    public StructuredBuffer<uint> materialWords;
};

[[vk::binding(0, 1)]]
public ParameterBlock<CyFrameViewSet> cyFrameView;

#define cyFrame cyFrameView.frame
#define cyLights cyFrameView.lights
#define cyClusterHeaders cyFrameView.clusterHeaders
#define cyClusterIndices cyFrameView.clusterIndices
#define cyDrawInstances cyFrameView.drawInstances
#define cyInstances cyFrameView.instances
#define cyMaterialWords cyFrameView.materialWords

#if defined(CY_FRAME_METAL)
public struct CyFrameGlobalSet
{
    public ConstantBuffer<CyGlobalsData> globals;
    public Texture2D<float4> textures[128];
    public SamplerState sampler;
};

[[vk::binding(0, 0)]]
public ParameterBlock<CyFrameGlobalSet> cyFrameGlobals;

public float4 cyMaterialSampleTexture(uint bindlessIndex, float2 uv)
{
    return cyFrameGlobals.textures[bindlessIndex].Sample(cyFrameGlobals.sampler, uv);
}

public float4 cyMaterialSampleTextureLevel(uint bindlessIndex, float2 uv, float level)
{
    return cyFrameGlobals.textures[bindlessIndex].SampleLevel(cyFrameGlobals.sampler, uv, level);
}

public float4 cyMaterialSampleTextureGrad(uint bindlessIndex, float2 uv, float2 uvDdx, float2 uvDdy)
{
    return cyFrameGlobals.textures[bindlessIndex].SampleGrad(cyFrameGlobals.sampler, uv, uvDdx,
                                                             uvDdy);
}

public float4 cyMaterialLoadTexture(uint bindlessIndex, uint2 texel)
{
    return cyFrameGlobals.textures[bindlessIndex].Load(int3(int2(texel), 0));
}

/// How many texels a slot's texture has, across and down.
public float2 cyMaterialTextureSize(uint bindlessIndex)
{
    uint width;
    uint height;
    cyFrameGlobals.textures[bindlessIndex].GetDimensions(width, height);
    return float2(float(width), float(height));
}
#endif

/// The one push constant: which draw is being recorded.
public struct CyDrawPush
{
    public uint drawIndex;
};

[[vk::push_constant]]
public ConstantBuffer<CyDrawPush> cyDraw;

// --- Shared helpers -------------------------------------------------------------------------

public float4 transformToClip(float3 relative)
{
    let point = float4(relative, 1.0);
    return float4(dot(cyFrame.relativeToClipRow0, point), dot(cyFrame.relativeToClipRow1, point),
                  dot(cyFrame.relativeToClipRow2, point), dot(cyFrame.relativeToClipRow3, point));
}

public float4 transformToShadowClip(float3 relative)
{
    let point = float4(relative, 1.0);
    return float4(dot(cyFrame.shadowToClipRow0, point),
                  dot(cyFrame.shadowToClipRow1, point),
                  dot(cyFrame.shadowToClipRow2, point),
                  dot(cyFrame.shadowToClipRow3, point));
}

public float3 transformToRelative(CyInstanceTransform instance, float3 modelPosition)
{
    let point = float4(modelPosition, 1.0);
    return float3(dot(instance.row0, point), dot(instance.row1, point), dot(instance.row2, point));
}

/// The rotation half of the placement, applied to a direction. No inverse transpose: the frame's
/// instances are rigid plus uniform scale, and `rendering-geometry-and-resources` says a
/// non-uniform scale is normalised at import rather than compensated for per pixel.
public float3 rotateToRelative(CyInstanceTransform instance, float3 direction)
{
    return normalize(float3(dot(instance.row0.xyz, direction), dot(instance.row1.xyz, direction),
                            dot(instance.row2.xyz, direction)));
}

public float viewDepthOf(float3 relative)
{
    let point = float4(relative, 1.0);
    // -Z forward (`core-math`), so a point in front of the camera has a negative view-space z and
    // the positive depth the cluster slice wants is its negation.
    return -dot(cyFrame.relativeToViewRow2, point);
}

float readMaterialFloat(uint material, uint wordOffset)
{
    return asfloat(cyMaterialWords[material * cyFrame.counts.y + wordOffset]);
}

float3 readMaterialFloat3(uint material, uint wordOffset)
{
    let base = material * cyFrame.counts.y + wordOffset;
    return float3(asfloat(cyMaterialWords[base]), asfloat(cyMaterialWords[base + 1]),
                  asfloat(cyMaterialWords[base + 2]));
}

/// A `ParameterKind::Texture` is four bytes like everything else — "a texture parameter is a
/// number, which is what makes a GPU-generated draw able to reach it" — so it is read as a word and
/// not reinterpreted as a float.
uint readMaterialUint(uint material, uint wordOffset)
{
    return cyMaterialWords[material * cyFrame.counts.y + wordOffset];
}

/// Which slot of the global texture table one material's slot word names, and
/// `kCyNoMaterialTexture` when either the FRAME declares no such slot or the MATERIAL has nothing
/// bound in it. Both answers have to be possible: the offset is a property of the program and the
/// value is a property of the material, and a frame that read the value without checking the offset
/// would index the table with whatever word happens to sit at offset zero.
uint materialTextureSlot(uint material, uint wordOffset)
{
    if (wordOffset == kCyNoMaterialTexture)
    {
        return kCyNoMaterialTexture;
    }
    return readMaterialUint(material, wordOffset);
}

/// The surface the frame shades, read OUT OF THE MATERIAL TABLE. See the header comment.
///
/// AND SAMPLED OUT OF THE GLOBAL TEXTURE TABLE, which until M11.c nothing in the engine's own
/// forward path did: this function read four constants and every object in a frame the engine
/// assembled was one flat colour. The base colour factor is now a FACTOR — it multiplies the
/// sampled texel, which is glTF's own rule and what makes "the same surface with the texture
/// replaced by its declared average" a comparable picture rather than a differently-lit one.
///
/// A PLAIN INDEX, AND THE CONDITION IT RESTS ON IS WRITTEN DOWN RATHER THAN ASSUMED.
/// `FrameRecorder` records one draw per `DrawItem` with an instance count of ONE
/// (`frame_recorder.cpp`: `draw_indexed(..., 1, ...)`), and a material is a property of the draw —
/// so every fragment of a drawing command shades the same material and the slot is dynamically
/// uniform, which is what indexing a descriptor array without `NonUniformResourceIndex` requires.
/// The day this layer merges draws that share geometry and differ in material, that stops being
/// true and this call needs the non-uniform form: Slang's `NonUniformResourceIndex` is REFUSED BY
/// THE METAL TARGET today ("uses features that are not available in 'fragment' stage for 'metal'
/// compilation target"), and `frame_msl.h` is a shipped artefact, so writing it here would trade a
/// condition that holds for a backend that does not build.
///
/// The array and the sampler are `cy.material`'s, imported rather than restated, so the Slang
/// compiler checks the set and binding numbers against the declaration the RHI's own global table
/// is built from.
///
/// THE IMPLICIT LEVEL OF DETAIL, which is task 3.8's own point. `cyMaterialSampleTextureLevel(...,
/// 0.0)` is what the generated prelude calls because it cannot know it is in a pixel stage; this
/// function can, so a minified surface reads the cooked mip chain instead of aliasing against
/// level 0.
Surface surfaceOf(uint material, float3 tint, float2 uv)
{
    Surface surface = defaultSurface();
    surface.albedo = readMaterialFloat3(material, cyFrame.materialOffsets.x) * tint;
    surface.roughness = clamp(readMaterialFloat(material, cyFrame.materialOffsets.y), 0.02, 1.0);
    surface.metallic = saturate(readMaterialFloat(material, cyFrame.materialOffsets.z));
    surface.emission = readMaterialFloat3(material, cyFrame.materialOffsets.w);

    let albedoSlot = materialTextureSlot(material, cyFrame.materialTextures.x);
    if (albedoSlot != kCyNoMaterialTexture)
    {
        surface.albedo *= cyMaterialSampleTexture(albedoSlot, uv).rgb;
    }
    let ormSlot = materialTextureSlot(material, cyFrame.materialTextures.z);
    if (ormSlot != kCyNoMaterialTexture)
    {
        let orm = cyMaterialSampleTexture(ormSlot, uv).rgb;
        surface.occlusion = orm.r;
        surface.roughness = clamp(surface.roughness * orm.g, 0.02, 1.0);
        surface.metallic *= orm.b;
    }
    let emissionSlot = materialTextureSlot(material, cyFrame.materialTextures.w);
    if (emissionSlot != kCyNoMaterialTexture)
    {
        surface.emission *= cyMaterialSampleTexture(emissionSlot, uv).rgb;
    }
    return surface;
}

/// The shading normal: the interpolated one, turned by the material's normal map when it has one.
///
/// THE TANGENT FRAME IS THE SCREEN'S OWN: how position and UV change from pixel to pixel gives the
/// surface directions u and v grow along, so a rigid, a skinned and a graph-deformed vertex stage
/// need no tangent interpolant and a mirrored UV island needs no handedness. The determinant's sign
/// makes the frame the same whichever way the target's rows run.
///
/// The map is OpenGL-oriented, which `rendering-materials-and-shading` requires and the importer
/// converts to: green points up the picture, against v.
float3 surfaceNormalOf(uint material, CyForwardVertex input)
{
    let normal = normalize(input.normal);
    let slot = materialTextureSlot(material, cyFrame.materialTextures.y);
    if (slot == kCyNoMaterialTexture)
    {
        return normal;
    }
    let texel = cyMaterialSampleTexture(slot, input.uv).rgb * 2.0 - 1.0;
    let acrossX = ddx(input.relativePosition);
    let acrossY = ddy(input.relativePosition);
    let uvX = ddx(input.uv);
    let uvY = ddy(input.uv);
    let alongX = cross(acrossY, normal);
    let alongY = cross(normal, acrossX);
    let facing = dot(acrossX, alongX) < 0.0 ? -1.0 : 1.0;
    let towardsU = (alongX * uvX.x + alongY * uvY.x) * facing;
    let towardsV = (alongX * uvX.y + alongY * uvY.y) * facing;
    let longest = max(dot(towardsU, towardsU), dot(towardsV, towardsV));
    if (longest <= 0.0)
    {
        return normal;  // A triangle with no UV area has no directions to turn along.
    }
    let scale = rsqrt(longest);
    return normalize(towardsU * (texel.x * scale) - towardsV * (texel.y * scale) +
                     normal * texel.z);
}

// --- The depth prepass ------------------------------------------------------------------------

public struct CyShadowVertex
{
    public float4 position : SV_Position;
};

[shader("vertex")]
public CyShadowVertex cyShadowVertex(float3 modelPosition : POSITION)
{
    let draw = cyDrawInstances[cyDraw.drawIndex];
    let instance = cyInstances[draw.instanceSlot];
    CyShadowVertex output;
    output.position = transformToShadowClip(transformToRelative(instance, modelPosition));
    return output;
}

[shader("fragment")]
public float cyShadowFragment(CyShadowVertex input) : SV_Target
{
    return input.position.z;
}
//
// POSITION ONLY. `render::kDepthPassStreams` is `stream_bit(Position)` and this shader is why that
// constant exists: binding the normal and UV streams for a pass that writes depth is exactly the
// bandwidth `rendering-geometry-and-resources` split the streams to avoid.

public struct CyDepthVertex
{
    public float4 position : SV_Position;
    public float3 normal : TEXCOORD0;
    public float4 currentClip : TEXCOORD1;
    public float4 previousClip : TEXCOORD2;
};

/// Where this vertex was last frame, camera-relative to THIS frame's camera.
///
/// DERIVED, NOT AUTHORED — `temporal-rendering`'s "Motion vectors are derived". The placement is
/// last frame's row of the same GPU scene slot when the frame carries one, and the model-space
/// position is the previous frame's output of whatever deformed the mesh: the other half of a
/// skinned mesh's double-buffered output, or — for a rigid mesh — the very same stream bound a
/// second time, so the value is the current one bit for bit. With no previous rows the result is
/// `transformToRelative(instance, modelPosition)` exactly, which is the expression this prepass
/// always pushed through the previous projection: camera motion and nothing else.
float3 previousRelativeOf(uint slot, CyInstanceTransform current, float3 previousModelPosition)
{
    let base = cyFrame.motionControl.x;
    let placement = base == kCyNoPreviousInstances ? current : cyInstances[base + slot];
    return transformToRelative(placement, previousModelPosition);
}

[shader("vertex")]
public CyDepthVertex cyDepthVertex(float3 modelPosition : POSITION, float4 packedNormal : NORMAL,
                                   float3 previousModelPosition : PREVIOUS_POSITION)
{
    let draw = cyDrawInstances[cyDraw.drawIndex];
    let instance = cyInstances[draw.instanceSlot];
    CyDepthVertex output;
    let relative = transformToRelative(instance, modelPosition);
    output.position = transformToClip(relative);
    output.currentClip = output.position;
    let point = float4(previousRelativeOf(draw.instanceSlot, instance, previousModelPosition), 1.0);
    output.previousClip = float4(dot(cyFrame.previousRelativeToClipRow0, point),
                                 dot(cyFrame.previousRelativeToClipRow1, point),
                                 dot(cyFrame.previousRelativeToClipRow2, point),
                                 dot(cyFrame.previousRelativeToClipRow3, point));
    output.normal = rotateToRelative(instance, decodeOctahedral(packedNormal.xy));
    return output;
}

public struct CyDepthOutput
{
    public float4 normalRoughness : SV_Target0;
    public float2 velocity : SV_Target1;
};

[shader("fragment")]
public CyDepthOutput cyDepthFragment(CyDepthVertex input)
{
    CyDepthOutput output;
    output.normalRoughness = float4(encodeOctahedral(normalize(input.normal)), 1.0, 1.0);
    // JITTER REMOVED HERE, which is `temporal-rendering`'s convention and the one
    // `src/rendering/temporal/README.md` states: `history_uv = current_uv + motion`, and a still
    // surface under a still camera has a motion vector of exactly zero. `currentClip` is the
    // JITTERED position the rasteriser used and `previousClip` the unjittered one, so the offset
    // `upload_for` added (2 * jitter / extent in NDC) is taken back out. Leaving it in made every
    // still pixel's motion the current jitter, and the resolve re-sampled its history at a
    // different sub-pixel offset every frame.
    let currentNdc = input.currentClip.xy / input.currentClip.w -
                     cyFrame.temporalJitter.xy * 2.0 * cyFrame.extentAndInverse.zw;
    let previousNdc = input.previousClip.xy / input.previousClip.w;
    output.velocity = float2((previousNdc.x - currentNdc.x) * 0.5,
                             (currentNdc.y - previousNdc.y) * 0.5);
    return output;
}

// --- The forward pass ---------------------------------------------------------------------------

public struct CyForwardVertex
{
    public float4 position : SV_Position;
    public float3 relativePosition : TEXCOORD0;
    public float3 normal : TEXCOORD1;
    public float2 uv : TEXCOORD2;
    public nointerpolation uint drawIndex : TEXCOORD3;
    /// The cooked `TexCoords2` stream: the mesh's own lightmap unit square, which the draw's
    /// `giAddress` places in the atlas. Appended, so the interpolants above keep their locations.
    public float2 lightmapUv : TEXCOORD4;
};

/// THE FOURTH STREAM IS ALWAYS BOUND. A geometry source with no lightmap coordinates binds its UV0
/// buffer there (`FrameRecorder`), which is read and never used: a draw reads `lightmapUv` only when
/// its `giAddress` names a rectangle, and a mesh without UV2 is never given one.
[shader("vertex")]
public CyForwardVertex cyForwardVertex(float3 modelPosition : POSITION,
                                       float4 packedNormal : NORMAL, float2 uv : TEXCOORD0,
                                       float2 lightmapUv : TEXCOORD1)
{
    let draw = cyDrawInstances[cyDraw.drawIndex];
    let instance = cyInstances[draw.instanceSlot];

    CyForwardVertex output;
    output.relativePosition = transformToRelative(instance, modelPosition);
    output.position = transformToClip(output.relativePosition);
    // `render::PackedNormalTangent` is two 16-bit signed normalised pairs: the octahedral normal in
    // xy and the octahedral tangent in zw. Only the normal is read here; a material that wants a
    // tangent frame reads zw the same way.
    output.normal = rotateToRelative(instance, decodeOctahedral(packedNormal.xy));
    output.uv = uv;
    output.drawIndex = cyDraw.drawIndex;
    output.lightmapUv = lightmapUv;
    return output;
}

/// The frame's shadow map, as `cy.shadow`'s soft filter reads it: through the texture table, the
/// way the 3x3 filter below reads it.
struct CyFrameShadowMap : IShadowDepthSource
{
    uint slot;
    float storedDepth(float2 uv)
    {
        return cyMaterialSampleTextureLevel(slot, uv, 0.0).r;
    }
};

/// Percentage-closer soft shadows over the frame's map: `cy.shadow`'s three steps with the shape
/// `softShadowShape` carries. See `softShadowControl`.
float softShadowVisibility(float2 uv, float reference, float2 pixel)
{
    CyFrameShadowMap map;
    map.slot = cyFrame.shadowControl.x;
    PcssShape shape;
    shape.penumbraPerDepth = cyFrame.softShadowShape.x;
    shape.minRadius = cyFrame.softShadowShape.y;
    shape.maxRadius = cyFrame.softShadowShape.z;
    shape.blockerTaps = int(max(cyFrame.softShadowControl.z, 1u));
    shape.filterTaps = int(max(cyFrame.softShadowControl.w, 1u));
    return pcssVisibility(map, uv, reference, shape, shadowDiscRotation(pixel));
}

/// The contact term at a pixel: `contact::ContactShadowPass`'s visibility, 1 where its screen-space
/// trace found nothing. The target is the frame's own extent, so the fragment's centre is a
/// texel's centre.
float contactShadowVisibility(float2 fragmentCentre)
{
    if ((cyFrame.softShadowControl.x & kCySoftShadowContact) == 0u ||
        cyFrame.softShadowControl.y == kCyNoMaterialTexture)
    {
        return 1.0;
    }
    let uv = fragmentCentre * cyFrame.extentAndInverse.zw;
    return cyMaterialSampleTextureLevel(cyFrame.softShadowControl.y, uv, 0.0).r;
}

// --- Shadows from a light that has a size ----------------------------------------------------------
//
// `pipeline/soft_shadows.h` says what this is. In short: how far away what is in the way is says how
// wide the edge is, and that much of the map says how much of the light is let through.
//
// THE TEXELS ARE THE MAP'S OWN, every second, fourth or eighth of them where the disc is wide,
// and the disc slides over them with a soft rim. So an edge is a smooth function of where the
// surface is and of nothing on the screen: it has no noise for a temporal filter to clear, and it
// stands still while the camera moves.
//
// WHAT IS IN THE WAY MUST BE AS FAR UP AS IT IS ASIDE, by the light's own angle: nearer, it hides
// nothing of the light. A slope under a wide disc does not darken itself by that.

/// The half width of the narrowest edge, texels: the tent's below.
static const float kCySoftShadowNarrowest = 1.83;
/// `pipeline::kUnsizedLights`. Zero is the program of a frame whose lights have no size, which
/// is without all of this: a branch that is never taken still costs every pixel its registers. The
/// recorder binds that one by what the frame's block says, and it draws the same picture.
[[vk::constant_id(40)]] const uint kCySizedLights = 1u;
bool cySizedLights()
{
    __target_switch
    {
    case spirv: return kCySizedLights != 0u;
    default: return true;
    }
}

/// The most half an edge is wide, texels, and how wide a block of `shadowBlocks` is.
static const float kCySoftShadowWidest = 22.4;
static const int kCySoftShadowBlock = 16;

/// One map, and one place that asks it.
struct CySoftMap
{
    uint slot;
    /// The atlas's blocks, `cy/shadow_blocks.slang`.
    uint blocks;
    int2 corner;
    int side;
    /// The place, in texels of the map from the middle of its first, and its depth.
    float2 at;
    float reference;
    /// A texel towards the light, as a depth.
    float step;
    /// How much wider half the edge is, texels, for each unit of depth to what is in the way.
    float slope;
    /// Half of the widest edge, texels.
    float widest;
    /// How the surface's own depth changes from texel to texel, for a map that holds the faces the
    /// lamp lights: the surface that asks is in it then, and is not in its own way.
    float2 lean;
};

/// `CySoftMap::lean`. `plane` is the surface's, `from` the place from the lamp, `depth` what the map
/// adds to its far plane's for the place times how far along the axis that is, `across` and `down`
/// the map's axes over the focal length, and `side` its texels.
float2 softMapLean(float3 plane, float3 from, float depth, float3 across, float3 down, float side)
{
    // One over the distance along the axis is linear over a map, and so is a plane's depth.
    let off = dot(plane, from);
    let share = 2.0 * depth / (side * (abs(off) < 1e-4 ? 1e-4 : off));
    return float2(dot(plane, across), dot(plane, down)) * share;
}

/// The way back from `cyLampFace`.
float3 cyLampFacePlace(int face, float2 at, float along)
{
    switch (face)
    {
    case 0: return float3(along, at.y, -at.x);
    case 1: return float3(-along, at.y, at.x);
    case 2: return float3(-at.x, along, at.y);
    case 3: return float3(at.x, -along, at.y);
    case 4: return float3(at.x, at.y, along);
    default: return float3(-at.x, at.y, -along);
    }
}

/// One texel of `slot`, whose texels are `block` of the map's wide, kept inside the map.
float softMapDepth(CySoftMap map, uint slot, int block, int2 texel)
{
    let last = map.side / block - 1;
    let inside = (map.corner / block) + clamp(texel, int2(0, 0), int2(last, last));
    return cyMaterialLoadTexture(slot, uint2(inside)).r;
}

/// Half the edge at a place, texels, from how far away the things in its light's way are, in the
/// `Count` by `Count` blocks that the widest edge can reach. Zero for a place with nothing in the way:
/// `shadowBlocks` misses nothing. The narrowest where all there is may be the surface itself, or
/// something low on it.
float softMapEdge<let Count : int>(CySoftMap map)
{
    let wide = float(kCySoftShadowBlock);
    let first = int2(floor((map.at + 0.5 - map.widest) / wide));
    let rise = 0.5 / map.slope;
    // The surface's own nearest in a block it is in.
    let own = map.reference + (0.5 * wide * (abs(map.lean.x) + abs(map.lean.y)));
    float found = 0.0;
    float depth = 0.0;
    float nearest = 0.0;
    [unroll] for (int y = 0; y < Count; ++y)
    {
        [unroll] for (int x = 0; x < Count; ++x)
        {
            let block = first + int2(x, y);
            let middle = (float2(block) + 0.5) * wide - 0.5 - map.at;
            let aside = length(max(abs(middle) - 0.5 * wide, 0.0));
            let stored = softMapDepth(map, map.blocks, kCySoftShadowBlock, block);
            let above = max(own + dot(map.lean, middle),
                            map.reference + rise * (aside - kCySoftShadowNarrowest));
            let hidden = stored > above ? saturate((map.widest - aside) / wide) : 0.0;
            nearest = max(nearest, stored);
            found += hidden;
            depth += hidden * stored;
        }
    }
    let edge = map.slope * ((depth / max(found, 1e-6)) - map.reference);
    let narrow = nearest > map.reference ? kCySoftShadowNarrowest : 0.0;
    return found > 0.0 ? clamp(edge, kCySoftShadowNarrowest, map.widest) : narrow;
}

/// The narrowest edge: a tent of four by four comparisons, as a spot's without a size. Where a wall
/// meets a floor each is under the other's filter, and is as much nearer the lamp there as it is
/// further aside.
float softMapTent(CySoftMap map)
{
    let base = floor(map.at);
    let part = map.at - base;
    let weightX = float4(1.0 - part.x, 1.0, 1.0, part.x) / 3.0;
    let weightY = float4(1.0 - part.y, 1.0, 1.0, part.y) / 3.0;
    float visible = 0.0;
    [unroll] for (int y = 0; y < 4; ++y)
    {
        [unroll] for (int x = 0; x < 4; ++x)
        {
            let stored = softMapDepth(map, map.slot, 1, int2(base) + int2(x - 1, y - 1));
            let aside = abs(float2(float(x - 1), float(y - 1)) - part);
            let lit = map.reference + (map.step * max(aside.x, aside.y)) >= stored;
            visible += lit ? weightX[x] * weightY[y] : 0.0;
        }
    }
    return visible;
}

/// A wider one, of `Across` by `Across` texels: eight for one that has no more, and sixteen that stand
/// one, two or four apart. With fewer the edge is found to the nearest of them, and comes out
/// scalloped. They weigh the less the farther out they are, as far out as makes an edge as wide as a
/// disc of `radius` does: a disc's own rim falls between texels, and the edge would step where they
/// come to stand twice as far apart. A fixed number of them, which a device reads ten times as fast as
/// a loop that finds out how many it needs.
float softMapDisc<let Across : int>(CySoftMap map, float radius)
{
    let whole = 1.25 * radius;
    let stride = whole <= 7.5 ? 1 : (whole <= 15.0 ? 2 : 4);
    let first = int2(ceil((map.at / float(stride)) - (0.5 * float(Across - 1))));
    let rise = 0.5 / map.slope;
    float all = 0.0;
    float hidden = 0.0;
    for (int y = 0; y < Across; ++y)
    {
        [unroll] for (int x = 0; x < Across; ++x)
        {
            let texel = (first + int2(x, y)) * stride;
            let aside = length(float2(texel) - map.at);
            let weight = saturate(1.0 - ((aside * aside) / (whole * whole)));
            let lift = max(map.step * aside, rise * (aside - kCySoftShadowNarrowest));
            let stored = softMapDepth(map, map.slot, 1, texel);
            // What is above the surface and yet too low to be before the light is beside the way to
            // it. It says nothing of what is behind it, and the texels about it answer.
            let above = stored > map.reference + (map.step * aside);
            let before = stored > map.reference + lift;
            all += above && !before ? 0.0 : weight;
            hidden += before ? weight : 0.0;
        }
    }
    return 1.0 - (hidden / max(all, 1e-6));
}

float softMapVisibility<let Count : int>(CySoftMap map)
{
    let radius = softMapEdge<Count>(map);
    if (radius <= 0.0)
    {
        return 1.0;
    }
    if (radius <= kCySoftShadowNarrowest)
    {
        return softMapTent(map);
    }
    return 1.25 * radius <= 3.5 ? softMapDisc<8>(map, radius) : softMapDisc<16>(map, radius);
}

// --- The sun's cascades ---------------------------------------------------------------------------
//
// `pipeline::SunShadowAtlas`: the world's map and up to four finer ones about the camera, all in one
// light space. A receiver reads the first cascade that reaches it, by its distance from the eye;
// over the last part of that reach the next one takes over, and past them all the world's map is
// what is left. Read texel by texel: which texels a place falls on depends on the map alone, so a
// shadow's edge stands still under a camera that moves.

/// One lookup in the sun's maps: which, and how much of the one after it. Index `count` is the
/// world's.
public struct CySunMaps
{
    public uint count;
    public uint index;
    public float next;
};

/// `select_sun_cascade`.
public CySunMaps cySunShadowMaps(float3 relativePosition)
{
    CySunMaps maps;
    maps.count = min(cyFrame.sunCascadeControl.x & 0xFFu, kCyMaxSunCascades);
    maps.index = maps.count;
    maps.next = 0.0;
    let away = length(relativePosition);
    for (uint candidate = 0u; candidate < maps.count; ++candidate)
    {
        let reach = cyFrame.sunCascades[candidate].w;
        if (away < reach)
        {
            let band = max(reach * cyFrame.sunCascadeBlend.x, 1e-3);
            maps.next = saturate((away - (reach - band)) / band);
            if (candidate + 1u == maps.count)
            {
                maps.next = 1.0 - ((1.0 - maps.next) * cyFrame.sunCascadeBlend.y);
            }
            maps.index = candidate;
            break;
        }
    }
    return maps;
}

/// Where a place is in one of the sun's maps.
public struct CySunPlace
{
    /// In texels of the map, from the middle of its first.
    public float2 texel;
    /// Its depth, reversed Z, with the bias: about two of the map's texels towards the sun.
    public float reference;
    /// One of the map's texels as a depth.
    public float texelDepth;
    public int2 corner;
    public int side;
    public bool inside;
};

public CySunPlace cySunPlace(uint map, float3 relativePosition)
{
    let point = float4(relativePosition, 1.0);
    var at = float2(dot(cyFrame.shadowToClipRow0, point), dot(cyFrame.shadowToClipRow1, point));
    CySunPlace place;
    var corner = cyFrame.sunCascadeControl.y;
    var side = cyFrame.shadowControl.z;
    // The world's map is as wide as half the depth it covers.
    var texelDepth = 0.5 / float(max(side, 1u));
    if (map < min(cyFrame.sunCascadeControl.x & 0xFFu, kCyMaxSunCascades))
    {
        let cascade = cyFrame.sunCascades[map];
        at = (at * cascade.x) + cascade.yz;
        corner = cyFrame.sunCascadeCorners[map];
        side = cyFrame.sunCascadeControl.z;
        texelDepth = 0.5 / (cascade.x * float(max(side, 1u)));
    }
    place.corner = int2(int(corner & 0xFFFFu), int(corner >> 16u));
    place.side = int(side);
    place.texelDepth = texelDepth;
    place.inside = all(abs(at) <= 1.0);
    place.texel = ((float2(at.x, -at.y) * 0.5) + 0.5) * float(side) - 0.5;
    place.reference = dot(cyFrame.shadowToClipRow2, point) + (2.0 * texelDepth);
    return place;
}

/// The depth one of its texels holds, kept inside the map: what lies beside it is another.
public float cySunDepth(CySunPlace place, int2 texel)
{
    let inside = clamp(texel, int2(0, 0), int2(place.side - 1, place.side - 1));
    return cyMaterialLoadTexture(cyFrame.shadowControl.x, uint2(place.corner + inside)).r;
}

/// How much of the sun one map lets through: a tent of four by four comparisons, as a spot's.
float sunMapVisibility(uint map, float3 relativePosition)
{
    let place = cySunPlace(map, relativePosition);
    if (!place.inside)
    {
        return 1.0;
    }
    if (cySizedLights() && cyFrame.sunCascadeBlend.z > 0.0)
    {
        CySoftMap soft;
        soft.slot = cyFrame.shadowControl.x;
        soft.blocks = cyFrame.sunCascadeControl.w;
        soft.corner = place.corner;
        soft.side = place.side;
        soft.at = place.texel;
        soft.reference = place.reference;
        soft.step = place.texelDepth;
        soft.slope = cyFrame.sunCascadeBlend.z / place.texelDepth;
        soft.widest = max(min(min(cyFrame.sunCascadeBlend.w / place.texelDepth,
                                  kCySoftShadowWidest),
                              soft.slope * (1.0 - place.reference)),
                          kCySoftShadowNarrowest);
        soft.lean = float2(0.0, 0.0);
        return softMapVisibility<4>(soft);
    }
    let base = floor(place.texel);
    let part = place.texel - base;
    let weightX = float4(1.0 - part.x, 1.0, 1.0, part.x) / 3.0;
    let weightY = float4(1.0 - part.y, 1.0, 1.0, part.y) / 3.0;
    float visible = 0.0;
    for (int y = 0; y < 4; ++y)
    {
        for (int x = 0; x < 4; ++x)
        {
            let stored = cySunDepth(place, int2(base) + int2(x - 1, y - 1));
            visible += place.reference >= stored ? weightX[x] * weightY[y] : 0.0;
        }
    }
    return visible;
}

float sunCascadeVisibility(float3 relativePosition, float3 normal)
{
    let maps = cySunShadowMaps(relativePosition);
    let from = relativePosition + normal * 0.005;
    float visible = 0.0;
    // Once for most pixels, and twice in the band between two maps. A loop, so that the filter is in
    // the program once.
    for (uint step = 0u; step < 2u; ++step)
    {
        let share = step == 0u ? 1.0 - maps.next : maps.next;
        if (share > 0.0)
        {
            visible += share * sunMapVisibility(maps.index + step, from);
        }
    }
    return visible;
}

/// Four taps `spread` texels from a place, for light that has been through a leaf or a blade.
/// `lift` is a depth, how far behind what shades it the place may be and still be lit.
public float cySunThroughVisibility(float3 relativePosition, float spread, float lift)
{
    let maps = cySunShadowMaps(relativePosition);
    // The nearer half of the band reads one map and the farther half the other: nobody sees the seam
    // in what shines through a leaf.
    let place = cySunPlace(maps.next < 0.5 ? maps.index : maps.index + 1u, relativePosition);
    if (!place.inside)
    {
        return 1.0;
    }
    float visible = 0.0;
    for (uint tap = 0u; tap < 4u; ++tap)
    {
        let offset = float2((tap & 1u) != 0u ? spread : -spread, (tap & 2u) != 0u ? spread : -spread);
        let stored = cySunDepth(place, int2(floor(place.texel + 0.5 + offset)));
        visible += place.reference + lift >= stored ? 0.25 : 0.0;
    }
    return visible;
}

/// The light loop, over the cluster this pixel falls in.
///
/// `counts.w` of zero means the frame declared no cluster grid — a view with no lights, or a grid
/// configured to nothing — and the loop then walks every light. That is a DECLARED fallback rather
/// than a silent one: it is slower and it is correct, and a frame that quietly shaded nothing
/// because its grid was empty is the failure this branch exists to make impossible.
float directionalShadowVisibility(float3 relativePosition, float3 normal, float2 fragmentCentre)
{
    if (cyFrame.shadowControl.w == 0 || cyFrame.shadowControl.x == kCyNoMaterialTexture)
    {
        return 1.0;
    }
    if ((cyFrame.sunCascadeControl.x & kCySunShadowTiled) != 0u)
    {
        return sunCascadeVisibility(relativePosition, normal);
    }
    let clip = transformToShadowClip(relativePosition + normal * 0.005);
    if (clip.w <= 0.0)
    {
        return 1.0;
    }
    let ndc = clip.xyz / clip.w;
    let uv = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0)
    {
        return 1.0;
    }
    let radius = 1.0 / float(max(cyFrame.shadowControl.z, 1u));
    let reference = ndc.z + 0.0005;
    if ((cyFrame.softShadowControl.x & kCySoftShadowPcss) != 0u)
    {
        return softShadowVisibility(uv, reference, fragmentCentre);
    }
    float visible = 0.0;
    for (int y = -1; y <= 1; ++y)
    {
        for (int x = -1; x <= 1; ++x)
        {
            let sampleUv = uv + float2(float(x), float(y)) * radius;
            let stored = cyMaterialSampleTextureLevel(cyFrame.shadowControl.x, sampleUv, 0.0).r;
            visible += reference >= stored ? 1.0 : 0.0;
        }
    }
    return visible / 9.0;
}

// --- Spot shadow maps ----------------------------------------------------------------------------
//
// `pipeline::SpotShadowAtlas`: one perspective map a tile, reversed Z, texel by texel. Everything
// about the filter is fixed to the map and nothing to the screen, so a shadow's edge is a function
// of where the surface is and stands still under a moving camera.
//
// THE BIAS IS A DISTANCE, because a tile's texel is one: `w` metres down the lamp's axis it is
// `2 w / (focal * side)` metres wide. A flat receiver reaches `kCySpotShadowReach` texels under the
// filter, over which its depth changes by that times the tangent of its slope; moving the lookup
// off the surface by that times the SINE covers it exactly. Facing the lamp it is nothing, so a
// shadow stays attached to what casts it. `cy/spot_shadow_bias.slang` says off which surface.

/// Half the filter's width, texels: the tent reaches two on each side and weighs its rim near zero.
static const float kCySpotShadowReach = 2.0;
/// Towards the lamp whatever the slope, texels: what rounding and a curved receiver need.
static const float kCySpotShadowLift = 0.5;

/// The surface a pixel lies in, from how the position changes across the screen: a normal map or a
/// smoothed normal is not the plane the map drew. Not to be trusted alone, either:
/// `cy/spot_shadow_bias.slang`. `fallback` where a pixel gives no plane.
float3 receiverPlane(float3 relativePosition, float3 fallback)
{
    let across = cross(ddx(relativePosition), ddy(relativePosition));
    let squared = dot(across, across);
    return squared > 0.0 ? across * rsqrt(squared) : fallback;
}

/// The widest half of a lamp's soft edge, as a part of its map's side.
static const float kCyLampShadowWidest = 1.0 / 32.0;

float spotShadowDepth(uint map, int2 texel)
{
    let side = int(kCySpotShadowTile);
    let corner = int2(int(map % kCySpotShadowColumns), int(map / kCySpotShadowColumns)) * side;
    // Held inside its own tile: the one beside it is another lamp's.
    let inside = clamp(texel, int2(0, 0), int2(side - 1, side - 1));
    return cyMaterialLoadTexture(cyFrame.spotShadowControl.x, uint2(corner + inside)).r;
}

/// What the spot shadow maps need of a surface; not active where there are none to read or the draw
/// receives no shadow.
struct CySpotReceiver
{
    bool active;
    float3 plane;
    float3 normal;
};

/// How much of map `map`'s lamp reaches a surface: 1 for all of it, and for a lamp without a map.
/// A tent of four by four comparisons. `towards` is the lamp's direction, `lamp` where it is.
float spotShadowVisibility(uint map, float3 relativePosition, CySpotReceiver receiver,
                           float3 towards, float3 lamp)
{
    if (map >= min(cyFrame.spotShadowControl.y, kCyMaxSpotShadows) ||
        cyFrame.spotShadowControl.x == kCyNoMaterialTexture)
    {
        return 1.0;
    }
    let first = map * 4u;
    let row0 = cyFrame.spotShadowToClip[first];
    let row1 = cyFrame.spotShadowToClip[first + 1u];
    let row2 = cyFrame.spotShadowToClip[first + 2u];
    let row3 = cyFrame.spotShadowToClip[first + 3u];
    let along = dot(row3, float4(relativePosition, 1.0));
    if (along <= 0.0)
    {
        return 1.0;
    }
    let side = float(kCySpotShadowTile);
    // The first row is the focal length times a unit axis.
    let texel = 2.0 * along * rsqrt(max(dot(row0.xyz, row0.xyz), 1e-12)) / side;
    let off = cySpotShadowOffset(receiver.plane, receiver.normal, towards, kCySpotShadowReach);
    let from = float4(relativePosition + (off + towards * kCySpotShadowLift) * texel, 1.0);
    let clip = float4(dot(row0, from), dot(row1, from), dot(row2, from), dot(row3, from));
    if (clip.w <= 0.0)
    {
        return 1.0;
    }
    let ndc = clip.xyz / clip.w;
    if (abs(ndc.x) > 1.0 || abs(ndc.y) > 1.0)
    {
        return 1.0;  // Outside the map, which is wider than the cone.
    }
    let at = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5) * side - 0.5;
    let size = cyFrame.spotShadowSizes[map / 4u][map % 4u];
    if (cySizedLights() && size > 0.0)
    {
        // A perspective map's depth is `far + rest / w`, and `far` is what its rows agree in.
        let far = dot(row2.xyz, row3.xyz) / max(dot(row3.xyz, row3.xyz), 1e-12);
        let nearer = max(ndc.z - far, 1e-9);
        CySoftMap soft;
        soft.slot = cyFrame.spotShadowControl.x;
        soft.blocks = cyFrame.spotShadowControl.z;
        soft.corner = int2(int(map % kCySpotShadowColumns), int(map / kCySpotShadowColumns)) *
                      int(kCySpotShadowTile);
        soft.side = int(kCySpotShadowTile);
        soft.at = at;
        soft.reference = ndc.z;
        soft.step = nearer * texel / along;
        soft.slope = 0.5 * size / (texel * nearer);
        soft.widest = side * kCyLampShadowWidest;
        // The rows are the axes times the focal length.
        let squared = max(dot(row0.xyz, row0.xyz), 1e-12);
        soft.lean = softMapLean(receiver.plane, relativePosition - lamp, nearer * along,
                                row0.xyz / squared, -row1.xyz / squared, side);
        return softMapVisibility<3>(soft);
    }
    let base = floor(at);
    let part = at - base;
    // A tent three texels wide, slid under the texels: smooth in where the surface is.
    let weightX = float4(1.0 - part.x, 1.0, 1.0, part.x) / 3.0;
    let weightY = float4(1.0 - part.y, 1.0, 1.0, part.y) / 3.0;
    float visible = 0.0;
    for (int y = 0; y < 4; ++y)
    {
        for (int x = 0; x < 4; ++x)
        {
            let stored = spotShadowDepth(map, int2(base) + int2(x - 1, y - 1));
            visible += ndc.z >= stored ? weightX[x] * weightY[y] : 0.0;
        }
    }
    return visible;
}

// --- Point lamps' shadow maps ---------------------------------------------------------------------
//
// `pipeline::LampShadowAtlas`: six perspective maps a lamp, as a spot's, each a little wider than a
// quarter of the sphere. Which one a place is in and where follows from its direction and needs no
// matrix; the filter never leaves the one, because of that little.

/// `pipeline::lamp_face_clip`'s axes: the face a direction points at, and its place on it. xy is the
/// place, z how far along the face's axis, w the face.
public float4 cyLampFace(float3 from)
{
    let size = abs(from);
    if (size.x >= size.y && size.x >= size.z)
    {
        return from.x >= 0.0 ? float4(-from.z, from.y, size.x, 0.0)
                             : float4(from.z, from.y, size.x, 1.0);
    }
    if (size.y >= size.z)
    {
        return from.y >= 0.0 ? float4(-from.x, from.z, size.y, 2.0)
                             : float4(from.x, from.z, size.y, 3.0);
    }
    return from.z >= 0.0 ? float4(from.x, from.y, size.z, 4.0)
                         : float4(-from.x, from.y, size.z, 5.0);
}

/// How much of a point lamp reaches a surface: `spotShadowVisibility` in the face the surface is in.
float lampShadowVisibility(Light lamp, float3 relativePosition, CySpotReceiver receiver,
                           float3 towards)
{
    if (!cySizedLights() ||
        lamp.shapeWord >= min(cyFrame.lampShadowControl.y, kCyMaxLampShadows) ||
        cyFrame.lampShadowControl.x == kCyNoMaterialTexture)
    {
        return 1.0;
    }
    let record = cyFrame.lampShadows[lamp.shapeWord];
    if (record.y == 0u)
    {
        return 1.0;
    }
    let side = float(record.y);
    let focal = 1.0 - (2.0 * kCyLampShadowGuard);
    let place = relativePosition - lamp.positionRelativeToCamera;
    let away = max(max(abs(place.x), abs(place.y)), abs(place.z));
    let texel = 2.0 * away / (focal * side);
    let off = cySpotShadowOffset(receiver.plane, receiver.normal, towards, kCySpotShadowReach);
    let face = cyLampFace(place + (off + towards * kCySpotShadowLift) * texel);
    if (face.z <= kCyLampShadowNear)
    {
        return 1.0;
    }
    let ndc = face.xy * (focal / face.z);
    let nearness = kCyLampShadowNear / (lamp.range - kCyLampShadowNear);
    let reference = nearness * ((lamp.range / face.z) - 1.0);
    // As a depth, a texel towards the lamp.
    let step = nearness * lamp.range * texel / (face.z * face.z);
    let index = uint(face.w);
    let corner = uint2(record.x & 0xFFFFu, record.x >> 16u) +
                 uint2(index % 3u, index / 3u) * record.y;
    CySoftMap soft;
    soft.slot = cyFrame.lampShadowControl.x;
    soft.blocks = cyFrame.spotShadowControl.z;
    soft.corner = int2(corner);
    soft.side = int(record.y);
    soft.at = float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5) * side - 0.5;
    soft.reference = reference;
    soft.step = step;
    soft.slope = 0.5 * asfloat(record.z) / (texel * (reference + nearness));
    soft.widest = side * kCyLampShadowWidest;
    soft.lean = softMapLean(receiver.plane, place, (reference + nearness) * face.z,
                            cyLampFacePlace(int(index), float2(1.0, 0.0), 0.0) / focal,
                            cyLampFacePlace(int(index), float2(0.0, -1.0), 0.0) / focal, side);
    let visible = softMapVisibility<3>(soft);
    return lerp(1.0, visible, asfloat(record.w));
}

/// What the lightmap says about the lights, for one surface: whether the surface is lightmapped at
/// all, and its shadow mask, sampled once outside the light loop.
struct CyBakedLights
{
    bool active;
    float4 mask;
};

/// How much of one light's direct term a lightmapped surface still shades: none of a light whose
/// direct term is in the texels, a stationary light's baked visibility, and all of any other.
float bakedLightFactor(uint index, float4 mask)
{
    if (index < 128u && ((cyFrame.lightmapDirectLights[index >> 5u] >> (index & 31u)) & 1u) != 0u)
    {
        return 0.0;
    }
    for (uint channel = 0u; channel < 4u; ++channel)
    {
        if (cyFrame.lightmapShadowLights[channel] == index)
        {
            return mask[channel];
        }
    }
    return 1.0;
}

CySpotReceiver spotReceiverOf(uint instanceFlags, float3 relativePosition, float3 normal)
{
    CySpotReceiver receiver;
    receiver.active = (cyFrame.spotShadowControl.y != 0u ||
                       (cySizedLights() && cyFrame.lampShadowControl.y != 0u)) &&
                      (instanceFlags & kCyInstanceReceivesShadow) != 0u;
    receiver.plane = normal;
    receiver.normal = normal;
    if (receiver.active)
    {
        receiver.plane = receiverPlane(relativePosition, normal);
    }
    return receiver;
}

// --- Area lights ----------------------------------------------------------------------------------
//
// THE LTC TABLE IS A TEXTURE OF THE FRAME'S: `lights_gpu::LtcTableTexture` uploads
// `LtcTable`'s 24x24 entries as two stacked 24x24 halves of an `Rgba32Sfloat` image — the inverse
// transform's (a, b, c, d) above, (magnitude, fresnel) below — and `lightingControl.x` names its
// slot. `LtcTable::sample`'s bilinear filter is transcribed here texel for texel, read at texel
// centres, so the device interpolates in f32 exactly as the host does rather than in a sampler's
// fixed-point weights.

static const uint kCyLtcSize = 24u;

float4 frameLtcTexel(uint x, uint y)
{
    let size = float(kCyLtcSize);
    let uv = float2((float(x) + 0.5) / size, (float(y) + 0.5) / (2.0 * size));
    return cyMaterialSampleTextureLevel(cyFrame.lightingControl.x, uv, 0.0);
}

/// `LtcTable::sample`.
AreaLtc frameAreaLtc(float roughness, float cosTheta)
{
    let last = float(kCyLtcSize - 1u);
    let u = sqrt(saturate(roughness)) * float(kCyLtcSize) - 0.5;
    let v = sqrt(saturate(1.0 - cosTheta)) * float(kCyLtcSize) - 0.5;
    let uf = clamp(u, 0.0, last);
    let vf = clamp(v, 0.0, last);
    let x0 = uint(uf);
    let y0 = uint(vf);
    let x1 = min(x0 + 1u, kCyLtcSize - 1u);
    let y1 = min(y0 + 1u, kCyLtcSize - 1u);
    let fx = uf - float(x0);
    let fy = vf - float(y0);
    let top = lerp(frameLtcTexel(x0, y0), frameLtcTexel(x1, y0), fx);
    let bottom = lerp(frameLtcTexel(x0, y1), frameLtcTexel(x1, y1), fx);
    let lowerTop = lerp(frameLtcTexel(x0, y0 + kCyLtcSize), frameLtcTexel(x1, y0 + kCyLtcSize), fx);
    let lowerBottom =
        lerp(frameLtcTexel(x0, y1 + kCyLtcSize), frameLtcTexel(x1, y1 + kCyLtcSize), fx);
    let energy = lerp(lowerTop, lowerBottom, fy);
    AreaLtc entry;
    entry.transform = lerp(top, bottom, fy);
    entry.magnitude = energy.x;
    return entry;
}

/// One area light's two terms at a surface: `shade_area_light`.
AreaShading frameAreaShading(uint index, Surface surface, float3 relativePosition, float3 normal,
                             float3 viewDir)
{
    let hasLtc = cyFrame.lightingControl.x != kCyNoMaterialTexture;
    AreaLtc ltc;
    ltc.transform = float4(1.0, 0.0, 1.0, 0.0);
    ltc.magnitude = 1.0;
    if (hasLtc)
    {
        ltc = frameAreaLtc(surface.roughness, clamp(dot(normal, viewDir), 1e-3, 1.0));
    }
    return shadeAreaLight(cyLights[index], relativePosition, normal, viewDir, surface.albedo,
                          surface.roughness, surface.metallic, hasLtc, ltc);
}

// --- The stochastic many-light path -------------------------------------------------------------
//
// `lights_gpu::ManyLightsPass` resolves, per pixel, a reservoir over every local light: its
// selected light and the contribution weight `W * V` that makes `f(y) W V` an unbiased estimate of
// the sum of every light's shadowed contribution. The DIFFUSE half of that estimate is denoised
// (`denoising`'s `StochasticDirect` signal) and arrives as irradiance; the SPECULAR half needs the
// material, which only this pass has, so it is the reservoir's light shaded by `accumulateLights`'
// local loop and weighted — one sample a pixel, reused spatially and temporally, and not denoised.

/// A punctual light's sample, less what its shadow map and the lightmap took of it: the darker of the
/// two, so what both saw in the way counts once. Unchanged, bit for bit, on a surface with neither.
LightSample shadowedLightSample(uint index, float3 relativePosition, CySpotReceiver receiver,
                                CyBakedLights baked)
{
    var sample = evaluateLight(cyLights[index], relativePosition);
    float visibility = baked.active ? bakedLightFactor(index, baked.mask) : 1.0;
    // Only a lit surface asks its map. A light of another kind carries something else in the word.
    if (receiver.active && sample.attenuation > 0.0 && dot(receiver.normal, sample.direction) > 0.0)
    {
        if (cyLights[index].kind == kLightSpot)
        {
            visibility = min(visibility, spotShadowVisibility(cyLights[index].shapeWord,
                                                              relativePosition, receiver,
                                                              sample.direction,
                                                              cyLights[index].positionRelativeToCamera));
        }
        else if (cyLights[index].kind == kLightPoint)
        {
            visibility = min(visibility, lampShadowVisibility(cyLights[index], relativePosition,
                                                              receiver, sample.direction));
        }
    }
    if (visibility != 1.0)
    {
        sample.illuminance *= visibility;
    }
    return sample;
}

/// The contact term a surface takes. A weapon view's surface takes it only when its policy asks
/// (`kCyViewmodelContactShadows`): its depth is squeezed into the slice nearest the eye, so the
/// screen-space trace marches through a weapon flattened against the near plane and finds it as
/// its own occluder. Every other surface takes it exactly as it always did.
float frameContactVisibility(uint instanceFlags, float2 fragmentCentre)
{
    if ((instanceFlags & kCyInstanceViewmodel) != 0u &&
        (cyFrame.viewmodelControl.x & kCyViewmodelContactShadows) == 0u)
    {
        return 1.0;
    }
    return contactShadowVisibility(fragmentCentre);
}

/// One directional light's term at a surface, shadowed.
float3 directionalContribution(uint global, Surface surface, float3 relativePosition, float3 normal,
                               float3 viewDir, float2 fragmentCentre, uint instanceFlags,
                               CyBakedLights baked)
{
    let sunSample = evaluateLight(cyLights[global], relativePosition);
    // THE CONTACT TERM IS AN ADDITION TO THE MAP'S, NOT A REPLACEMENT: `virtual-shadows`'
    // "Contact and traced refinement". The darker of the two, so an occluder both see is not
    // counted twice and one only the trace sees still darkens the contact.
    var visibility = global == cyFrame.shadowControl.y && (instanceFlags & 8u) != 0u
                         ? min(directionalShadowVisibility(relativePosition, normal,
                                                           fragmentCentre),
                               frameContactVisibility(instanceFlags, fragmentCentre))
                         : 1.0;
    // A STATIONARY SUN ON A LIGHTMAPPED SURFACE: the baked mask is its shadow from the static
    // world, the map (when there is one) its shadow from everything, and the darker of the two
    // counts an occluder both see once. A static sun's direct term is in the texels: zero.
    if (baked.active)
    {
        visibility = min(visibility, bakedLightFactor(global, baked.mask));
    }
    return shadeSurfaceWithLight(surface, normal, viewDir, sunSample) * visibility;
}

/// The local lights a pixel shades, and how: every light in index order, a cluster's list, or —
/// on the stochastic path — the reservoir's one selected light, its specular term weighted. ONE
/// LOOP SHADES ALL THREE, so each kind of light is shaded at one place in the shader: the fragment
/// is one inlined function, and every call site of the area and shadow code is a copy of it the
/// driver compiles.
struct LocalLightWalk
{
    uint count;
    uint offset;
    bool clustered;
    bool stochastic;
    uint selected;
    float weight;
};

/// THE PIXEL WHOSE CLUSTER HOLDS A SURFACE: the fragment's own for every world surface, and for a
/// weapon view's surface the pixel its position projects to through the WORLD's projection — the
/// one the cluster grid tiles — because the fragment it was rasterised at is the viewmodel's
/// projection of it and lies under another column of clusters. A position outside the world's
/// frustum, or nearer than its near plane, is in no cluster at all: (-1, -1), and the light loop
/// walks every light, the frame's declared fallback.
float2 frameClusterPixel(uint instanceFlags, float3 relativePosition, float2 fragmentCentre)
{
    if ((instanceFlags & kCyInstanceViewmodel) == 0u)
    {
        return fragmentCentre;
    }
    let clip = transformToClip(relativePosition);
    if (clip.w <= 0.0 || viewDepthOf(relativePosition) < cyFrame.clusterGrid.nearPlane)
    {
        return float2(-1.0, -1.0);
    }
    let ndc = clip.xy / clip.w;
    if (abs(ndc.x) > 1.0 || abs(ndc.y) > 1.0)
    {
        return float2(-1.0, -1.0);
    }
    return float2(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5) * cyFrame.extentAndInverse.xy;
}

LocalLightWalk localLightWalk(float3 relativePosition, float2 clusterPixel, float2 fragmentCentre)
{
    LocalLightWalk walk;
    walk.count = cyFrame.counts.x;
    walk.offset = 0u;
    walk.clustered = false;
    walk.stochastic = false;
    walk.selected = 0u;
    walk.weight = 0.0;
    // THE STOCHASTIC PATH REPLACES THE CLUSTER LOOP FOR EVERY LOCAL LIGHT, and never adds to it:
    // the reservoir already stands for every light the loop would have walked.
    if ((cyFrame.lightingControl.w & kCyStochasticLighting) != 0u)
    {
        let uv = fragmentCentre * cyFrame.extentAndInverse.zw;
        let reservoir = cyMaterialSampleTextureLevel(cyFrame.lightingControl.z, uv, 0.0);
        walk.stochastic = true;
        walk.weight = reservoir.y;
        let valid = reservoir.x >= 0.0 && walk.weight > 0.0 && reservoir.x < float(walk.count);
        walk.selected = valid ? uint(reservoir.x) : 0u;
        walk.count = valid ? 1u : 0u;
        return walk;
    }
    if (cyFrame.counts.w == 0 || cyFrame.clusterGrid.dimensions.z == 0 || clusterPixel.x < 0.0)
    {
        return walk;
    }
    let extent = uint2(cyFrame.extentAndInverse.xy);
    let coord = clusterCoordOf(cyFrame.clusterGrid, uint2(clusterPixel), extent,
                               viewDepthOf(relativePosition));
    let cluster = clusterIndexOf(cyFrame.clusterGrid, coord);
    // The headers are indexed `cluster * kClusterElementTypeCount + type`, and the light type is
    // zero. The stride comes from `counts.z` so the two sides cannot disagree about it.
    let header = cyClusterHeaders[cluster * cyFrame.counts.z];
    walk.clustered = true;
    walk.offset = header.x;
    walk.count = header.y;
    return walk;
}

uint localLightIndex(LocalLightWalk walk, uint slot)
{
    if (walk.stochastic)
    {
        return walk.selected;
    }
    return walk.clustered ? cyClusterIndices[walk.offset + slot] : slot;
}

float3 accumulateLights(Surface surface, float3 relativePosition, float3 normal, float3 viewDir,
                        float2 fragmentCentre, uint instanceFlags, CyBakedLights baked)
{
    let clusterPixel = frameClusterPixel(instanceFlags, relativePosition, fragmentCentre);
    let receiver = spotReceiverOf(instanceFlags, relativePosition, normal);
    float3 lit = float3(0.0);
    let lightCount = cyFrame.counts.x;

    // A DIRECTIONAL LIGHT IS NEVER IN A CLUSTER LIST, and this loop is why the frame is not black.
    // `FrameAssembly::build_lights` says so in as many words — "a directional light has an infinite
    // bound and is not clustered: it reaches every cluster, and putting it in every list would be
    // the whole grid holding one index" — so the cluster list carries the PUNCTUAL lights and the
    // sun is evaluated globally. The first version of this shader looped the cluster list alone; the
    // captured frame came back lit by two point lights and nothing else, which is how the omission
    // was found. There are a handful of directional lights in any frame, so the loop is short.
    // THE DIRECTIONAL LIGHTS BY NAME, WHEN THE FRAME NAMES THEM. Walking the whole list for them
    // costs every pixel every light of the frame — a thousand lights made this loop, not the
    // clustered one, seven milliseconds of a 1080p frame — so `directionalLights` lists them, in
    // ascending order, and the walk is the fallback for a frame that does not. Either way the same
    // lights are shaded in the same order, so the sum is the same bits; and either way through ONE
    // call site, so the shadow code is compiled once.
    let listed = (cyFrame.directionalLights.w & kCyDirectionalListed) != 0u;
    let directionalCount = listed ? min(cyFrame.directionalLights.w & 0xFFu, 3u) : lightCount;
    for (uint slot = 0u; slot < directionalCount; ++slot)
    {
        let global = listed ? cyFrame.directionalLights[slot] : slot;
        if (!listed && cyLights[global].kind != kLightDirectional)
        {
            continue;
        }
        lit += directionalContribution(global, surface, relativePosition, normal, viewDir,
                                       fragmentCentre, instanceFlags, baked);
    }

    let walk = localLightWalk(relativePosition, clusterPixel, fragmentCentre);
    // The stochastic path's DIFFUSE half arrives denoised, as irradiance (`denoising`'s
    // `StochasticDirect` signal); its SPECULAR half needs the material, which only this pass has, so
    // it is the reservoir's light shaded below and weighted — one sample a pixel, reused spatially
    // and temporally, and not denoised. Kept apart from `lit` and added last.
    float3 sampled = float3(0.0);
    if (walk.stochastic)
    {
        let uv = fragmentCentre * cyFrame.extentAndInverse.zw;
        let irradiance = cyMaterialSampleTextureLevel(cyFrame.lightingControl.y, uv, 0.0).rgb;
        sampled = surface.albedo * (1.0 - surface.metallic) * (1.0 / 3.14159265) * irradiance;
    }
    for (uint slot = 0; slot < walk.count; ++slot)
    {
        let index = localLightIndex(walk, slot);
        if (index >= lightCount || cyLights[index].kind == kLightDirectional ||
            cyLights[index].kind == kLightBaked)
        {
            continue;  // already accumulated above, or baked whole
        }
        // PAST ITS REACH A LIGHT ADDS EXACTLY ZERO — its window is (1 - 1)^2 there, for a punctual
        // light and an area light alike — so the test that skips it changes no bit of the sum. A
        // cluster's list is every light whose sphere touches the cluster's box, and a box far down
        // a grazing floor is metres deep; most of its lights reach no pixel of it.
        let reach = cyLights[index].positionRelativeToCamera - relativePosition;
        if (walk.clustered && dot(reach, reach) >= cyLights[index].range * cyLights[index].range)
        {
            continue;
        }
        if (isAreaLight(cyLights[index].kind))
        {
            let shading = frameAreaShading(index, surface, relativePosition, normal, viewDir);
            if (walk.stochastic)
            {
                sampled += shading.specular * walk.weight;
                continue;
            }
            // Scaled by what the lightmap left of it.
            let factor = baked.active ? bakedLightFactor(index, baked.mask) : 1.0;
            lit += (shading.diffuse + shading.specular) * factor;
            continue;
        }
        if (walk.stochastic)
        {
            let sample = evaluateLight(cyLights[index], relativePosition);
            let normalDotLight = saturate(dot(normal, sample.direction));
            let f0 = computeF0(surface.albedo, surface.metallic);
            sampled += specularGgx(normal, viewDir, sample.direction, surface.roughness, f0) *
                       sample.illuminance * normalDotLight * walk.weight;
            continue;
        }
        let sample = shadowedLightSample(index, relativePosition, receiver, baked);
        lit += shadeSurfaceWithLight(surface, normal, viewDir, sample);
    }
    return walk.stochastic ? lit + sampled : lit;
}

/// The ambient occlusion term's visibility at a fragment. The target is the frame's own extent, so
/// the fragment's centre is a texel's centre and the table's filtering returns that texel.
float occlusionVisibility(float2 fragmentCentre)
{
    let uv = fragmentCentre * cyFrame.extentAndInverse.zw;
    return cyMaterialSampleTextureLevel(cyFrame.occlusionControl.x, uv, 0.0).a;
}

// --- Dynamic global illumination -----------------------------------------------------------------
//
// The per-pixel resolve's two targets, `gi_gpu::GpuScreenResolve`'s: the denoised indirect diffuse
// (a mean radiance, the quantity the ambient term already is) and the indirect specular in the
// reflection direction. Both cover the frame's own extent, so the fragment's centre is a texel's
// centre and the table's filtering returns that texel, as the ambient occlusion term is read.

float3 frameGiSample(uint slot, float2 fragmentCentre)
{
    return cyMaterialSampleTextureLevel(slot, fragmentCentre * cyFrame.extentAndInverse.zw, 0.0).rgb;
}

/// THE DOUBLE-COUNTING RULE AT THE COMPOSITE, which is `gi::exclusion_for()`'s answer for the three
/// kinds of surface the frame draws: a lightmapped one, one inside the irradiance volume's reach,
/// and one with neither. Where the mode admits the dynamic sources the GI replaces the ambient —
/// it already holds the sky and every bounce, so adding it would count both twice; where it does
/// not, the ambient is what it was. A HYBRID volume keeps its probes where it covers and blends to
/// the GI over its last cell, exactly as it blends to the flat ambient today.
float3 frameGiAmbient(bool lightmapped, float2 fragmentCentre, float3 relativePosition,
                      float3 normal, float3 ambient)
{
    let admit = cyFrame.giControl.z;
    let gi = frameGiSample(cyFrame.giControl.x, fragmentCentre);
    if (lightmapped)
    {
        return (admit & kCyGiAdmitLightmapped) != 0u ? gi : ambient;
    }
    if (cyFrame.probeVolumeControl.x != kCyNoMaterialTexture)
    {
        if ((admit & kCyGiAdmitWithVolume) != 0u)
        {
            return gi;
        }
        return (admit & kCyGiAdmitPlain) != 0u ? probeVolumeAmbient(relativePosition, normal, gi)
                                                : ambient;
    }
    return (admit & kCyGiAdmitPlain) != 0u ? gi : ambient;
}

/// Whether the frame's GI mode admits the dynamic sources on this surface: the specular is
/// composited exactly where the diffuse is.
bool frameGiAdmits(bool lightmapped)
{
    let admit = cyFrame.giControl.z;
    if (lightmapped)
    {
        return (admit & kCyGiAdmitLightmapped) != 0u;
    }
    return (admit & (kCyGiAdmitPlain | kCyGiAdmitWithVolume)) != 0u;
}

/// The split-sum environment BRDF's analytic fit (Karis, "Physically Based Shading on Mobile",
/// 2014): what fraction of the light arriving from the reflection lobe a GGX surface returns, with
/// Fresnel, for reflectance `f0` at `roughness` and `normalDotView`.
float3 frameEnvironmentBrdf(float3 f0, float roughness, float normalDotView)
{
    let c0 = float4(-1.0, -0.0275, -0.572, 0.022);
    let c1 = float4(1.0, 0.0425, 1.04, -0.04);
    let r = roughness * c0 + c1;
    let a004 = min(r.x * r.x, exp2(-9.28 * normalDotView)) * r.x + r.y;
    let ab = float2(-1.04, 1.04) * a004 + r.zw;
    return f0 * ab.x + ab.y;
}

// --- The irradiance volume ----------------------------------------------------------------------
//
// A TRANSCRIPTION of `gi::IrradianceVolume::sample` and `ambient`, over the texels its
// `pack_texels` writes: five per probe — the red, green and blue channels' SH L1 coefficients,
// then (validity, +x, -x, +y) and (-y, +z, -z, 0) world distances. The host is the reference and
// `render.light_probes` holds the two to the same pictures.

static const uint kCyProbeTexels = 5u;

float4 probeVolumeTexel(uint3 probe, uint texel)
{
    let counts = cyFrame.probeVolumeControl.yzw;
    let coordinate =
        float2(float(probe.x * kCyProbeTexels + texel), float(probe.y + counts.y * probe.z));
    let size = float2(float(counts.x * kCyProbeTexels), float(counts.y * counts.z));
    // Texel centres, so the table's filtering returns the texel.
    return cyMaterialSampleTextureLevel(cyFrame.probeVolumeControl.x, (coordinate + 0.5) / size,
                                        0.0);
}

/// Backface times distance visibility, `IrradianceVolume::visibility`.
float probeVisibility(float4 distances0, float4 distances1, float3 probePosition,
                      float3 position, float3 normal, float3 query)
{
    let towards = probePosition - position;
    let towardsSquared = dot(towards, towards);
    let toProbe = towardsSquared > 1.0e-12 ? towards * rsqrt(towardsSquared) : normal;
    let facing = max(1.0e-4, (dot(toProbe, normal) + 1.0) * 0.5);
    let backface = facing * facing + 0.2;

    // The six distances bound a box of free space around the probe; outside it on any axis, the
    // query is behind something.
    let offset = query - probePosition;
    let free = float3(offset.x >= 0.0 ? distances0.y : distances0.z,
                      offset.y >= 0.0 ? distances0.w : distances1.x,
                      offset.z >= 0.0 ? distances1.y : distances1.z);
    let slack = cyFrame.probeVolumeParams.z;
    let reach = saturate((free + slack - abs(offset)) / slack);
    return backface * min(reach.x, min(reach.y, reach.z));
}

/// The ambient radiance at a surface with the volume attached: `flat` outside it, the volume's
/// visibility-weighted trilinear blend inside, and a blend over one cell at its boundary.
float3 probeVolumeAmbient(float3 position, float3 normal, float3 flat)
{
    let counts = cyFrame.probeVolumeControl.yzw;
    let spacing = cyFrame.probeVolumeOrigin.w;
    let query = position + normal * cyFrame.probeVolumeParams.y;
    let grid = (query - cyFrame.probeVolumeOrigin.xyz) / spacing;
    let last = float3(counts) - 1.0;
    let outside = max(max(-grid, grid - last), 0.0);
    let coverage = saturate(1.0 - max(outside.x, max(outside.y, outside.z)));
    if (coverage <= 0.0)
    {
        return flat;
    }
    let clamped = clamp(grid, 0.0, last);
    let base = min(uint3(floor(clamped)), uint3(max(int3(counts) - 2, int3(0))));
    let fraction = clamped - float3(base);

    // SH L1's cosine convolution, divided by pi: `decode_payload`'s basis, in its (y, z, x) order.
    let basis = float4(0.282095, 0.488603 * (2.0 / 3.0) * normal.y,
                       0.488603 * (2.0 / 3.0) * normal.z, 0.488603 * (2.0 / 3.0) * normal.x);
    var total = float3(0.0);
    var weightSum = 0.0;
    for (uint corner = 0u; corner < 8u; ++corner)
    {
        let step = uint3(corner & 1u, (corner >> 1u) & 1u, (corner >> 2u) & 1u);
        let probe = min(base + step, counts - 1u);
        let pick = float3(step);
        let t = pick * fraction + (1.0 - pick) * (1.0 - fraction);
        let distances0 = probeVolumeTexel(probe, 3u);
        let weight = t.x * t.y * t.z * distances0.x;
        if (weight <= 0.0)
        {
            continue;
        }
        let distances1 = probeVolumeTexel(probe, 4u);
        let probePosition = cyFrame.probeVolumeOrigin.xyz + float3(probe) * spacing;
        let visible =
            weight * probeVisibility(distances0, distances1, probePosition, position, normal, query);
        let irradiance = float3(dot(probeVolumeTexel(probe, 0u), basis),
                                dot(probeVolumeTexel(probe, 1u), basis),
                                dot(probeVolumeTexel(probe, 2u), basis)) *
                         cyFrame.probeVolumeParams.x;
        total += max(irradiance, 0.0) * visible;
        weightSum += visible;
    }
    let volume = weightSum > 1.0e-6 ? total / weightSum : flat;
    return lerp(flat, volume, coverage);
}

// --- Decals -------------------------------------------------------------------------------------
//
// `cy.decal` does the work; what is here is where the table and the lists come from. The table is a
// texture in the frame's own texture table, one word per texel, and a decal's rank is found in the
// cluster lists the light loop reads — the header of type 1, `ClusterElementType::Decal` — because
// the assembly assigns decals in the same pass as lights, as their own element type.

/// The table, read out of the frame's texture table at the slot `decalControl.x` names.
struct CyFrameDecalSource : ICyDecalSource
{
    /// How far apart two pixels are on the receiver, across the picture and down it.
    float3 acrossX;
    float3 acrossY;

    uint word(uint index)
    {
        let uv = cyDecalWordUv(index, cyFrame.decalControl.y);
        return cyDecalWordFromTexel(cyMaterialSampleTextureLevel(cyFrame.decalControl.x, uv, 0.0));
    }
    float mask(uint slot, float2 uv)
    {
        return cyMaterialSampleTextureLevel(slot, uv, 0.0).a;
    }
    float4 image(uint slot, float2 uv, float3 axisX, float3 axisY)
    {
        let perAcross = float2(dot(acrossX, axisX), dot(acrossX, axisY)) * 0.5;
        let perDown = float2(dot(acrossY, axisX), dot(acrossY, axisY)) * 0.5;
        // The table's sampler repeats, and a picture's far edge is not to show at its near one.
        let reach = max(max(abs(perAcross), abs(perDown)), 0.5 / cyMaterialTextureSize(slot));
        let margin = min(reach, float2(0.5));
        let inside = clamp(uv, margin, 1.0 - margin);
        return cyMaterialSampleTextureGrad(slot, inside, perAcross, perDown);
    }
};

/// Apply the decals that reach this pixel to its surface and its shading normal, BEFORE the light
/// loop sees either.
void applyFrameDecals(inout Surface surface, inout float3 normal, float3 relativePosition,
                      float2 fragmentCentre, uint receiverChannels)
{
    CyFrameDecalSource source;
    source.acrossX = ddx(relativePosition);
    source.acrossY = ddy(relativePosition);
    CyDecalReceiver receiver;
    receiver.relativePosition = relativePosition;
    receiver.geometricNormal = normal;
    receiver.eyeDistance = length(relativePosition);
    receiver.channels = receiverChannels;
    CyDecalSurface decalled;
    decalled.albedo = surface.albedo;
    decalled.roughness = surface.roughness;
    decalled.metallic = surface.metallic;
    decalled.emission = surface.emission;
    decalled.normal = normal;

    // ONE LOOP, WHEREVER THE RANKS COME FROM: the walk over every decal, the table's own lists
    // and the assembly's cluster lists differ only in which rank slot `i` names, so the decal
    // itself is applied from one call site rather than one per source.
    let flags = cyFrame.decalControl.z;
    let count = cyDecalCount(source);
    var mode = kCyDecalRanksAll;
    var list = uint2(0u, count);
    if ((flags & kCyDecalWalkAll) != 0u)
    {
        mode = kCyDecalRanksAll;
    }
    else if ((flags & kCyDecalListsInTable) != 0u)
    {
        mode = kCyDecalRanksTable;
        list = count != 0u ? cyDecalTableList(source, relativePosition, fragmentCentre) : uint2(0u);
    }
    else if (cyFrame.counts.w != 0 && cyFrame.clusterGrid.dimensions.z != 0)
    {
        let extent = uint2(cyFrame.extentAndInverse.xy);
        let coord = clusterCoordOf(cyFrame.clusterGrid, uint2(fragmentCentre), extent,
                                   viewDepthOf(relativePosition));
        let cluster = clusterIndexOf(cyFrame.clusterGrid, coord);
        mode = kCyDecalRanksClusters;
        list = cyClusterHeaders[cluster * cyFrame.counts.z + 1u];
    }
    // Otherwise no grid: the declared fallback the light loop takes, for the same reason, and
    // every decal is walked.
    for (uint slot = 0; slot < list.y; ++slot)
    {
        var rank = slot;
        if (mode == kCyDecalRanksTable)
        {
            rank = cyDecalTableListEntry(source, list.x + slot);
        }
        else if (mode == kCyDecalRanksClusters)
        {
            rank = cyClusterIndices[list.x + slot];
        }
        if (rank < count)
        {
            cyApplyDecal(source, rank, receiver, decalled);
        }
    }

    surface.albedo = decalled.albedo;
    surface.roughness = clamp(decalled.roughness, 0.02, 1.0);
    surface.metallic = saturate(decalled.metallic);
    surface.emission = decalled.emission;
    normal = decalled.normal;
}

// --- Volumetric fog -----------------------------------------------------------------------------
//
// `fog::FogPass`'s volume, read texel by texel out of the frame's texture table: the lookup
// `cy.volumetric_fog` makes interpolates the columns and the slices itself, so the table's sampler
// never filters a texel of it.

struct CyFrameFogVolume : ICyFogVolumeSource
{
    uint slot;
    float4 texel(int2 coordinate)
    {
#if defined(CY_FRAME_METAL)
        return cyFrameGlobals.textures[slot].Load(int3(coordinate, 0));
#else
        return cyMaterialTextures[slot].Load(int3(coordinate, 0));
#endif
    }
};

// --- The lightmap -------------------------------------------------------------------------------
//
// A TRANSCRIPTION of `lightmap_bake::atlas_coordinate` and `sample_lightmap`: the draw's
// `giAddress` is the rectangle — seven bits each of block x, block y, width and height, and the
// page plus one — and the mesh's UV2 spans its interior, one gutter in from each edge. The host is
// the reference and `render.lightmaps` holds the two to the same picture.

static const uint kCyLightmapBlocks = 128u;

/// Where UV2 lands in the stacked atlas, normalised to the texture.
float2 lightmapCoordinate(uint address, float2 uv2)
{
    let pageSize = float(cyFrame.lightmapLayout.x);
    let block = float(cyFrame.lightmapLayout.x / kCyLightmapBlocks);
    let gutter = float(cyFrame.lightmapLayout.z);
    let page = float((address >> 28u) - 1u);
    let corner = float2(float(address & 127u), float((address >> 7u) & 127u)) * block;
    let extent = float2(float(((address >> 14u) & 127u) + 1u),
                        float(((address >> 21u) & 127u) + 1u)) * block;
    let texel = corner + gutter + uv2 * (extent - 2.0 * gutter) + float2(0.0, page * pageSize);
    return texel / float2(pageSize, pageSize * float(cyFrame.lightmapLayout.y));
}

/// The ambient radiance the atlas holds for this surface, decoded by the encoding. `normal` is the
/// shading normal: the directional and SH L1 encodings respond to it, irradiance does not.
///
/// THE IMPLICIT LEVEL OF DETAIL: a minified surface reads the mip chain the atlas's gutter and
/// chart padding were laid out for (`lightmap_bake::build_lightmap_mips`), which is filtered per
/// chart so a coarse tap reads only its own. An atlas uploaded with one level reads level 0, as it
/// always did. Called only under a draw-uniform branch, so the derivatives are defined.
float3 lightmapAmbient(float2 uv, float3 normal)
{
    let first = cyMaterialSampleTexture(cyFrame.lightmapControl.x, uv);
    let mode = cyFrame.lightmapControl.w;
    if (mode == kCyLightmapDirectional)
    {
        let direction = cyMaterialSampleTexture(cyFrame.lightmapControl.y, uv);
        let factor = max(0.0, 1.0 + dot(direction.xyz, normal)) / max(direction.w, 1.0e-3);
        return first.rgb * factor;
    }
    if (mode == kCyLightmapShL1)
    {
        let green = cyMaterialSampleTexture(cyFrame.lightmapControl.y, uv);
        let blue = cyMaterialSampleTexture(cyFrame.lightmapControl.z, uv);
        return float3(max(0.0, first.w + dot(first.xyz, normal)),
                      max(0.0, green.w + dot(green.xyz, normal)),
                      max(0.0, blue.w + dot(blue.xyz, normal)));
    }
    return first.rgb;
}

/// The lights a lightmapped surface's lightmap speaks for: its shadow mask, read at the atlas
/// coordinate the ambient term reads, before the light loop so the read is in uniform control flow.
CyBakedLights bakedLightsOf(bool lightmapped, float2 uv)
{
    CyBakedLights baked;
    baked.active = lightmapped;
    baked.mask = float4(1.0);
    if (lightmapped && cyFrame.lightmapLayout.w != kCyNoMaterialTexture)
    {
        baked.mask = cyMaterialSampleTexture(cyFrame.lightmapLayout.w, uv);
    }
    return baked;
}

// --- The lightmap texel-density view ------------------------------------------------------------
//
// An engine debug view the editor requests (`editor-viewport-and-gizmos`: a view mode is "an engine
// debug view requested by the editor, not editor-side drawing"). Every lightmapped surface is drawn
// as a checker of its own lightmap texels, coloured by the density the atlas gives it against the
// level's target: green on target, toward blue at half of it and below, toward red at twice it and
// above. A surface with no lightmap is flat grey. The density is measured, not looked up: texels
// per metre are the screen-space derivatives of the atlas coordinate over those of the position,
// so what is drawn is what the frame actually samples.

static const float3 kCyDensityUnder = float3(0.1, 0.25, 1.0);
static const float3 kCyDensityOnTarget = float3(0.1, 0.9, 0.2);
static const float3 kCyDensityOver = float3(1.0, 0.15, 0.1);
static const float3 kCyDensityUnlit = float3(0.18, 0.18, 0.18);

/// The frame's exposure, which the resolve applies to every pixel after this pass.
float frameExposureStops()
{
#if defined(CY_FRAME_METAL)
    return cyFrameGlobals.globals.exposureStops;
#else
    return cyGlobalSet.data.exposureStops;
#endif
}

/// The view's colour, divided by the exposure the resolve will multiply it by, so the view reads
/// the same under a 100 000 lux sun as in a cellar.
float3 lightmapDensityColour(bool lightmapped, float2 uv, float3 relativePosition)
{
    return lightmapDensityHue(lightmapped, uv, relativePosition) * exp2(-frameExposureStops());
}

float3 lightmapDensityHue(bool lightmapped, float2 uv, float3 relativePosition)
{
    if (!lightmapped)
    {
        return kCyDensityUnlit;
    }
    let size = float2(float(cyFrame.lightmapLayout.x),
                      float(cyFrame.lightmapLayout.x * cyFrame.lightmapLayout.y));
    let texel = uv * size;
    let texels = sqrt(dot(ddx(texel), ddx(texel)) + dot(ddy(texel), ddy(texel)));
    let metres = sqrt(dot(ddx(relativePosition), ddx(relativePosition)) +
                      dot(ddy(relativePosition), ddy(relativePosition)));
    let target = max(asfloat(cyFrame.lightmapDebug.y), 1.0e-6);
    let octaves = clamp(log2(max(texels / max(metres, 1.0e-9), 1.0e-9) / target), -1.0, 1.0);
    let colour = octaves < 0.0 ? lerp(kCyDensityOnTarget, kCyDensityUnder, -octaves)
                               : lerp(kCyDensityOnTarget, kCyDensityOver, octaves);
    let cell = uint2(floor(texel));
    return ((cell.x + cell.y) & 1u) == 0u ? colour : colour * 0.55;
}

/// The chart view: one hue per atlas rectangle — the draw's `giAddress` names it — with the texel
/// grid it is sampled at, and the same flat grey as the density view for a surface with none.
float3 lightmapChartColour(bool lightmapped, uint address, float2 uv)
{
    if (!lightmapped)
    {
        return kCyDensityUnlit * exp2(-frameExposureStops());
    }
    // An integer hash first: the address's bits are the rectangle's corner and extent, and two
    // neighbouring rectangles differ in a few low bits a float multiply would not separate.
    let hashed = (address * 2654435761u) ^ (address >> 15u);
    let hue = float(hashed >> 8u) * (6.0 / 16777216.0);
    let rising = frac(hue);
    let sector = uint(hue) % 6u;
    float3 colour = float3(0.9, 0.9 * (1.0 - 0.65 * (1.0 - rising)), 0.315);
    if (sector == 1u) colour = float3(0.9 * (1.0 - 0.65 * rising), 0.9, 0.315);
    if (sector == 2u) colour = float3(0.315, 0.9, 0.9 * (1.0 - 0.65 * (1.0 - rising)));
    if (sector == 3u) colour = float3(0.315, 0.9 * (1.0 - 0.65 * rising), 0.9);
    if (sector == 4u) colour = float3(0.9 * (1.0 - 0.65 * (1.0 - rising)), 0.315, 0.9);
    if (sector == 5u) colour = float3(0.9, 0.315, 0.9 * (1.0 - 0.65 * rising));
    let size = float2(float(cyFrame.lightmapLayout.x),
                      float(cyFrame.lightmapLayout.x * cyFrame.lightmapLayout.y));
    let cell = uint2(floor(uv * size));
    let checker = ((cell.x + cell.y) & 1u) == 0u ? 1.0 : 0.7;
    return colour * checker * exp2(-frameExposureStops());
}

/// How much of the sky's own light the indirect light about a fragment is, 1 with no GI bound. The
/// GI's and the occlusion's images are of the opaque surface behind a see-through one, so that one
/// takes the mean of what is about it: `around` is that, or `ambient` where nothing opaque is.
float indirectAround(float2 fragmentCentre, float3 ambient, out float3 around)
{
    around = ambient;
    if (cyFrame.giControl.x == kCyNoMaterialTexture)
    {
        return 1.0;
    }
    static const float kApart = 32.0;
    let luma = float3(0.2126, 0.7152, 0.0722);
    float4 total = float4(0.0);
    for (int row = -1; row <= 1; ++row)
    {
        for (int column = -1; column <= 1; ++column)
        {
            let at = clamp(fragmentCentre + float2(float(column), float(row)) * kApart,
                           float2(0.5), cyFrame.extentAndInverse.xy - 0.5);
            let light = frameGiSample(cyFrame.giControl.x, at);
            total += dot(light, luma) > 0.0 ? float4(light, 1.0) : float4(0.0);
        }
    }
    if (total.a == 0.0)
    {
        return 1.0;
    }
    around = total.rgb / total.a;
    return saturate(dot(around, luma) / max(dot(ambient, luma), 1.0e-6));
}

/// What `cySeeThrough` answers: the light a sheet sends to the eye itself, and how much of what is
/// behind it goes through. What the eye sees is `light + through * behind`.
public struct CySeenThrough
{
    public float3 light;
    public float3 through;
};

/// The light that a see-through surface reflects from where nothing in the frame says better.
public struct CySurroundings
{
    public float3 zenith;
    public float3 horizon;
    public float3 ground;
};

/// The surroundings towards `direction`, over the lobe that `roughness` spreads.
float3 surroundingsToward(CySurroundings about, float3 direction, float roughness)
{
    let sky = lerp(about.horizon, about.zenith, sqrt(saturate(direction.y)));
    let edge = 0.02 + roughness;
    return lerp(about.ground, sky, smoothstep(-edge, edge, direction.y));
}

/// A thin see-through sheet. `opacity` is how much of the fragment there is of it, and
/// `transmission` how much of the light it does not reflect that part lets through, tinted by its
/// colour. The rest of the light is `cyShadeForward`'s, for a surface that is behind nothing.
///
/// A ROUGH SHEET SPREADS WHAT GOES THROUGH IT, which would take a blurred copy of the picture. What
/// it does here is keep a part back and give it off evenly, so that frosted glass is milky.
///
/// THE FOG BEHIND THE SHEET is in the picture already. Only what is before it is added, and that is
/// the part that what comes through does not bring.
public CySeenThrough cySeeThrough(Surface surface, CyForwardVertex input, float opacity,
                                  float transmission, CySurroundings about)
{
    let normal = normalize(input.normal);
    let viewDir = normalize(-input.relativePosition);
    let reflected = frameEnvironmentBrdf(computeF0(surface.albedo, surface.metallic),
                                         surface.roughness, saturate(dot(normal, viewDir)));
    let passes = transmission * (1.0 - surface.metallic);
    let spread = 0.6 * surface.roughness * surface.roughness;
    CySeenThrough seen;
    let through = surface.albedo * passes * (1.0 - spread) * (1.0 - reflected);
    seen.through = (1.0 - opacity) + opacity * through;

    float3 around;
    let open = indirectAround(input.position.xy, cyFrame.ambientAndOcclusion.rgb, around);
    var rest = surface;
    rest.albedo *= 1.0 - passes * (1.0 - spread);
    var light = shadeForward<1>(rest, input, around).rgb;
    light += surroundingsToward(about, reflect(-viewDir, normal), surface.roughness) * reflected *
             surface.occlusion * open;
    light *= opacity;
    if (cyFrame.volumetricFogControl.x != kCyNoMaterialTexture)
    {
        CyFrameFogVolume source;
        source.slot = cyFrame.volumetricFogControl.x;
        let fog = cyFogAt(source, input.relativePosition);
        light = light * fog.transmittance + fog.inScattering * (1.0 - seen.through);
    }
    seen.light = light;
    return seen;
}

/// Shared forward lighting for the standard material and a compiled scene material surface.
/// The caller supplies a resolved surface; both paths keep the frame's decals, lights, lightmap,
/// probes, AO and fog.
public float4 cyShadeForward(Surface resolved, CyForwardVertex input)
{
    return shadeForward<0>(resolved, input, float3(0.0));
}

/// The body of both. `SeeThrough` is 1 for `cySeeThrough`, which applies the fog itself and hands in
/// the indirect light, since the frame's images of it and of the occlusion are of what is behind.
float4 shadeForward<let SeeThrough : int>(Surface resolved, CyForwardVertex input, float3 around)
{
    let draw = cyDrawInstances[input.drawIndex];
    var surface = resolved;
    // A LIGHTMAPPED SURFACE: `lightmaps::write_lightmaps` set `lightmapControl.w` only under a mode
    // `gi::exclusion_for()` admits lightmaps in. Uniform over the draw.
    let lightmapped = draw.giAddress != 0u && cyFrame.lightmapControl.w != kCyLightmapNone;
    let lightmapUv = lightmapped ? lightmapCoordinate(draw.giAddress, input.lightmapUv)
                                 : float2(0.0);
    if (cyFrame.lightmapDebug.x == kCyLightmapDensityView)
    {
        return float4(lightmapDensityColour(lightmapped, lightmapUv, input.relativePosition), 1.0);
    }
    if (cyFrame.lightmapDebug.x == kCyLightmapChartView)
    {
        return float4(lightmapChartColour(lightmapped, draw.giAddress, lightmapUv), 1.0);
    }
    if (cyFrame.lightmapDebug.x == kCyGiDebugOverlayView)
    {
        // The image is the frame's size, so a fragment's centre is a texel's centre and the read
        // is that texel. Divided by the exposure the resolve multiplies by, as the density view is.
        let overlay = cyMaterialSampleTextureLevel(
            cyFrame.lightmapDebug.z, input.position.xy * cyFrame.extentAndInverse.zw, 0.0);
        if (overlay.a > 0.0)
        {
            return float4(overlay.rgb * exp2(-frameExposureStops()), 1.0);
        }
    }

    var normal = normalize(input.normal);
    // DECALS CHANGE THE SURFACE BEFORE IT IS LIT, so the light loop, the shadow and the ambient
    // occlusion below all see the decal as part of the receiver. No slot, the default, and nothing
    // here runs.
    if (cyFrame.decalControl.x != kCyNoMaterialTexture)
    {
        applyFrameDecals(surface, normal, input.relativePosition, input.position.xy,
                         draw.layerMask);
    }
    // Camera-relative, so the camera is at the origin and the direction to it is the negated
    // position. There is nowhere in this file to put a world-space camera, which is the point.
    let viewDir = normalize(-input.relativePosition);

    // THE BAKED LIGHTS: a stationary light's direct term through its shadow-mask channel, and no
    // direct term at all from a light whose direct term the texels hold. With no lightmap on the
    // draw nothing here changes a bit of the light loop's arithmetic.
    let baked = bakedLightsOf(lightmapped, lightmapUv);
    var color = accumulateLights(surface, input.relativePosition, normal, viewDir,
                                 input.position.xy, draw.flags, baked);
    // AMBIENT OCCLUSION DARKENS THE AMBIENT TERM AND NOTHING ELSE. `rendering-post-processing`:
    // "AO SHALL modulate indirect lighting only; applying it to direct light SHALL be an explicitly
    // non-physical artistic option, off by default." The direct sum above is untouched unless that
    // option is on, and with no occlusion slot the arithmetic below is the frame's as it was.
    // THE IRRADIANCE VOLUME REPLACES THE FLAT AMBIENT, and AO still multiplies what it replaced
    // with. With no volume slot the ambient is the frame's as it was.
    //
    // A LIGHTMAPPED SURFACE TAKES THE LIGHTMAP AND NOTHING ELSE: `gi::exclusion_for()`'s rule, which
    // `lightmaps::write_lightmaps` consulted before it set `lightmapControl.w` — a mode that
    // excludes lightmaps leaves it at `kCyLightmapNone`, and every mode that admits one excludes
    // the volume for the surface that has it. The lightmap already holds the sky and the bounces,
    // so it replaces the flat ambient as the volume does, and a surface without one is lit exactly
    // as before.
    var ambientRadiance = cyFrame.ambientAndOcclusion.rgb;
    if (lightmapped)
    {
        ambientRadiance = lightmapAmbient(lightmapUv, normal);
    }
    else if (cyFrame.probeVolumeControl.x != kCyNoMaterialTexture)
    {
        ambientRadiance = probeVolumeAmbient(input.relativePosition, normal, ambientRadiance);
    }
    // DYNAMIC GI, where the irradiance volume's ambient sits and under the same rule
    // (`frameGiAmbient`). With no GI slot, the default, nothing below changes a bit of the
    // arithmetic above: the frame is the frame it was.
    var indirectSpecular = float3(0.0);
    let giBound = cyFrame.giControl.x != kCyNoMaterialTexture;
    if (SeeThrough != 0)
    {
        ambientRadiance = giBound ? around : ambientRadiance;
    }
    else if (giBound)
    {
        ambientRadiance = frameGiAmbient(lightmapped, input.position.xy, input.relativePosition,
                                         normal, ambientRadiance);
        if (cyFrame.giControl.y != kCyNoMaterialTexture && frameGiAdmits(lightmapped))
        {
            let reflectance = frameEnvironmentBrdf(computeF0(surface.albedo, surface.metallic),
                                                   surface.roughness,
                                                   saturate(dot(normal, viewDir)));
            indirectSpecular = frameGiSample(cyFrame.giControl.y, input.position.xy) *
                               reflectance * surface.occlusion;
        }
    }
    var ambient = surface.albedo * ambientRadiance * surface.occlusion;
    if (SeeThrough == 0 && cyFrame.occlusionControl.x != kCyNoMaterialTexture)
    {
        let visibility = occlusionVisibility(input.position.xy);
        ambient *= visibility;
        // Ambient occlusion modulates indirect light, the specular as well as the diffuse.
        indirectSpecular *= visibility;
        if (cyFrame.occlusionControl.y != 0u)
        {
            color *= lerp(1.0, visibility, asfloat(cyFrame.occlusionControl.z));
        }
    }
    color += surface.emission;
    color += ambient;
    if (giBound)
    {
        color += indirectSpecular;
    }
    // THE FOG BETWEEN THE EYE AND THE SURFACE, last: what the medium transmits of the surface's
    // radiance and what it scatters toward the eye on the way. With no volume slot the colour is
    // the frame's as it was.
    if (SeeThrough == 0 && cyFrame.volumetricFogControl.x != kCyNoMaterialTexture)
    {
        CyFrameFogVolume fog;
        fog.slot = cyFrame.volumetricFogControl.x;
        color = cyApplyFog(fog, color, input.relativePosition);
    }
    return float4(color, surface.opacity);
}

[shader("fragment")]
public float4 cyForwardFragment(CyForwardVertex input) : SV_Target
{
    let draw = cyDrawInstances[input.drawIndex];
    let instance = cyInstances[draw.instanceSlot];
    var shaded = input;
    shaded.normal = surfaceNormalOf(draw.material, input);
    return cyShadeForward(surfaceOf(draw.material, instance.tint.rgb, input.uv), shaded);
}

// --- Skinned geometry -----------------------------------------------------------------------------
//
// A SKINNED DRAW BINDS THE SKINNING PASS'S OWN OUTPUT, whose frame is `render::PackedNormalTangent`:
// the octahedral pairs as 16-bit SIGNED normalised components, bound as `Rgba16Snorm`, so the
// vertex fetch hands these entries values in [-1, 1]. The rigid streams carry the same pairs
// remapped to [0, 1] as half floats (`pack_normal_stream`), and that is the range
// `decodeOctahedral` takes, so these two entries move the signed pair into it.
//
// THE BODIES ARE THE RIGID ENTRIES' OWN, LINE FOR LINE, and are written out rather than called: an
// entry point that calls another entry point crashes Slang's `translateEntryPointInParamToBorrow`
// pass when the module is compiled through the API (`cy_shaderc build` reproduces it), and moving
// the rigid bodies into a shared function would change the rigid modules' bytes. So the rigid
// entries above are untouched — which is what keeps a frame with no skinned draw the frame it was
// before skinned draws existed — and the section is at the END of the file so that no line of them
// moves either, and their MSL, which carries #line directives, is the same text. A change to
// `cyDepthVertex` or `cyForwardVertex` is made here too; `render.skinned_frame` (b) holds the
// skinned draw to a golden image and (d) its motion vectors to the rigid path's rule.
//
//   slangc ... -entry cySkinnedDepthVertex   -stage vertex -o frame_skinned_depth_vertex.spv
//   slangc ... -entry cySkinnedForwardVertex -stage vertex -o frame_skinned_forward_vertex.spv
//
// `src/rendering/pipeline/shaders/regenerate.py` runs both with the rest.

float2 cySkinnedNormalToStream(float4 frame)
{
    return frame.xy * 0.5 + 0.5;
}

[shader("vertex")]
public CyDepthVertex cySkinnedDepthVertex(float3 modelPosition : POSITION, float4 frame : NORMAL,
                                          float3 previousModelPosition : PREVIOUS_POSITION)
{
    let draw = cyDrawInstances[cyDraw.drawIndex];
    let instance = cyInstances[draw.instanceSlot];
    CyDepthVertex output;
    let relative = transformToRelative(instance, modelPosition);
    output.position = transformToClip(relative);
    output.currentClip = output.position;
    let point = float4(previousRelativeOf(draw.instanceSlot, instance, previousModelPosition), 1.0);
    output.previousClip = float4(dot(cyFrame.previousRelativeToClipRow0, point),
                                 dot(cyFrame.previousRelativeToClipRow1, point),
                                 dot(cyFrame.previousRelativeToClipRow2, point),
                                 dot(cyFrame.previousRelativeToClipRow3, point));
    output.normal = rotateToRelative(instance, decodeOctahedral(cySkinnedNormalToStream(frame)));
    return output;
}

[shader("vertex")]
public CyForwardVertex cySkinnedForwardVertex(float3 modelPosition : POSITION, float4 frame : NORMAL,
                                              float2 uv : TEXCOORD0, float2 lightmapUv : TEXCOORD1)
{
    let draw = cyDrawInstances[cyDraw.drawIndex];
    let instance = cyInstances[draw.instanceSlot];

    CyForwardVertex output;
    output.relativePosition = transformToRelative(instance, modelPosition);
    output.position = transformToClip(output.relativePosition);
    output.normal = rotateToRelative(instance, decodeOctahedral(cySkinnedNormalToStream(frame)));
    output.uv = uv;
    output.drawIndex = cyDraw.drawIndex;
    output.lightmapUv = lightmapUv;
    return output;
}

// --- The first-person weapon view -----------------------------------------------------------------
//
// `camera-system`: "WHEN a first-person camera renders the world and a separate weapon view THEN
// both SHALL be render views derived from one evaluated camera". The weapon view is drawn INTO THE
// WORLD'S FRAME — one depth buffer, one prepass, one light loop — rather than composited from a
// second one, and these four entries are the whole of what makes a draw belong to it: they push the
// same camera-relative position through `viewmodelToClip` instead of `relativeToClip`.
//
// WHAT THAT GIVES, AND WHY THE POSITION IS STILL THE WORLD'S. The rows carry the viewmodel's own
// field of view and near plane, so the arms and the weapon keep their shape whatever the world's
// lens does, and a depth squeezed into the slice of the range nearest the eye, so a weapon pushed
// into a wall is drawn in front of it rather than through it. But `relativePosition` — what the
// forward pass lights, shadows, fogs and samples the irradiance volume at — is where the instance
// row put the weapon in the world: a weapon in a dark corridor is lit by the corridor.
//
// THE MOTION IS THE VIEWMODEL'S OWN: last frame's viewmodel projection over last frame's placement,
// so a weapon carried by a turning camera has no motion relative to the screen and the temporal
// resolve does not smear it, and a weapon whose field of view changes as it is raised to the eye
// moves the way it was drawn to move.
//
// New entries rather than a branch in the rigid ones, for the reason the skinned section gives:
// the rigid entries are untouched, so a frame with no weapon view runs the code it always ran.
//
//   slangc ... -entry cyViewmodelDepthVertex          -stage vertex -o frame_viewmodel_depth.spv
//   slangc ... -entry cyViewmodelForwardVertex        -stage vertex -o frame_viewmodel_forward.spv
//   slangc ... -entry cySkinnedViewmodelDepthVertex   -stage vertex -o ...
//   slangc ... -entry cySkinnedViewmodelForwardVertex -stage vertex -o ...

public float4 transformToViewmodelClip(float3 relative)
{
    let point = float4(relative, 1.0);
    return float4(dot(cyFrame.viewmodelToClipRow0, point), dot(cyFrame.viewmodelToClipRow1, point),
                  dot(cyFrame.viewmodelToClipRow2, point), dot(cyFrame.viewmodelToClipRow3, point));
}

float4 transformToPreviousViewmodelClip(float3 relative)
{
    let point = float4(relative, 1.0);
    return float4(dot(cyFrame.previousViewmodelToClipRow0, point),
                  dot(cyFrame.previousViewmodelToClipRow1, point),
                  dot(cyFrame.previousViewmodelToClipRow2, point),
                  dot(cyFrame.previousViewmodelToClipRow3, point));
}

[shader("vertex")]
public CyDepthVertex cyViewmodelDepthVertex(float3 modelPosition : POSITION,
                                            float4 packedNormal : NORMAL,
                                            float3 previousModelPosition : PREVIOUS_POSITION)
{
    let draw = cyDrawInstances[cyDraw.drawIndex];
    let instance = cyInstances[draw.instanceSlot];
    CyDepthVertex output;
    let relative = transformToRelative(instance, modelPosition);
    output.position = transformToViewmodelClip(relative);
    output.currentClip = output.position;
    output.previousClip = transformToPreviousViewmodelClip(
        previousRelativeOf(draw.instanceSlot, instance, previousModelPosition));
    output.normal = rotateToRelative(instance, decodeOctahedral(packedNormal.xy));
    return output;
}

[shader("vertex")]
public CyForwardVertex cyViewmodelForwardVertex(float3 modelPosition : POSITION,
                                                float4 packedNormal : NORMAL,
                                                float2 uv : TEXCOORD0,
                                                float2 lightmapUv : TEXCOORD1)
{
    let draw = cyDrawInstances[cyDraw.drawIndex];
    let instance = cyInstances[draw.instanceSlot];

    CyForwardVertex output;
    output.relativePosition = transformToRelative(instance, modelPosition);
    output.position = transformToViewmodelClip(output.relativePosition);
    output.normal = rotateToRelative(instance, decodeOctahedral(packedNormal.xy));
    output.uv = uv;
    output.drawIndex = cyDraw.drawIndex;
    output.lightmapUv = lightmapUv;
    return output;
}

[shader("vertex")]
public CyDepthVertex cySkinnedViewmodelDepthVertex(float3 modelPosition : POSITION,
                                                   float4 frame : NORMAL,
                                                   float3 previousModelPosition : PREVIOUS_POSITION)
{
    let draw = cyDrawInstances[cyDraw.drawIndex];
    let instance = cyInstances[draw.instanceSlot];
    CyDepthVertex output;
    let relative = transformToRelative(instance, modelPosition);
    output.position = transformToViewmodelClip(relative);
    output.currentClip = output.position;
    output.previousClip = transformToPreviousViewmodelClip(
        previousRelativeOf(draw.instanceSlot, instance, previousModelPosition));
    output.normal = rotateToRelative(instance, decodeOctahedral(cySkinnedNormalToStream(frame)));
    return output;
}

[shader("vertex")]
public CyForwardVertex cySkinnedViewmodelForwardVertex(float3 modelPosition : POSITION,
                                                       float4 frame : NORMAL,
                                                       float2 uv : TEXCOORD0,
                                                       float2 lightmapUv : TEXCOORD1)
{
    let draw = cyDrawInstances[cyDraw.drawIndex];
    let instance = cyInstances[draw.instanceSlot];

    CyForwardVertex output;
    output.relativePosition = transformToRelative(instance, modelPosition);
    output.position = transformToViewmodelClip(output.relativePosition);
    output.normal = rotateToRelative(instance, decodeOctahedral(cySkinnedNormalToStream(frame)));
    output.uv = uv;
    output.drawIndex = cyDraw.drawIndex;
    output.lightmapUv = lightmapUv;
    return output;
}

/// The draw's material at a pixel, and its shading normal, as `cyForwardFragment` resolves them: for
/// a variant that changes the surface before `cyShadeForward` lights it.
public Surface cyForwardSurface(CyForwardVertex input, out float3 normal)
{
    let draw = cyDrawInstances[input.drawIndex];
    let instance = cyInstances[draw.instanceSlot];
    normal = surfaceNormalOf(draw.material, input);
    return surfaceOf(draw.material, instance.tint.rgb, input.uv);
}
