# `src/rendering/pipeline/` — the layer above the frame

Layer 4. M8.c task 1b.1, and the wall M8.b's closing gate named.

**Governed by** `rendering-forward-clustered`, `shader-system`, `rhi-and-render-graph` and
`rendering-materials-and-shading`.

## Why it exists

M8.b's closing gate, verbatim:

> `FrameAssembly` hands each pass's record callback to its caller and the vertical slice supplies
> none, which is why the slice's picture is DRAWN rather than CAPTURED. A person could build all of
> M8.b and still not *see* it without writing their own renderer.

M8.b's frame is real — eight modules called in an order, thirteen stages declared into the render
graph, every barrier derived, compiled and executed on a device with validation on. And it recorded
nothing: `FrameSinks::passes` was empty in every caller in the tree, and `ForwardFrame` is explicit
that "a pass with no callback still declares its resources", which is a legitimate frame and a blank
one.

This module is the layer that was missing.

| Type | What it is |
|---|---|
| `FramePipelines` | the pipeline state objects, the three descriptor set layouts on the engine's own set convention, the pipeline layout and the sampler. Created once, never inside a frame. |
| `FrameBindings` | the ring of per-frame buffers and the descriptor sets that name them. |
| `FrameRecorder` | `sinks()` — the `FrameSinks` `FrameAssembly` has been asking for, with six real record callbacks in it, and a seventh for bloom when a `BloomRenderer` is attached. |
| `BloomRenderer` | bloom's four pipelines over the frame's full-screen vertex stage, its pass set (set 2), and the recording of every step `forward/bloom_chain.h` declares. `shaders/embed_bloom.py` regenerates its committed SPIR-V and MSL. |

## The six callbacks, and what each one closes

| Stage | What it records |
|---|---|
| `Prepare` | the copy into the frame's OWN `lights` and `draw_instances` buffers. `ForwardFrame` calls that pass "the only pass that writes them"; before this, the graph derived a transfer barrier around a transfer that never happened |
| `DepthPrepass` | the opaque draws, with normal and derived camera motion when the temporal path requests them; depth is written and compared GreaterOrEqual |
| `Opaque` | the same draws with three streams, depth compared **Equal** and not written, shaded against the cluster's light list and the **GPU material table** |
| `Transparent` | the transparent layer in the sort's own order, alpha blended, depth tested and not written. Also where `PassExtension` consumers compose — `src/rendering/particles/` is the first |
| `Temporal` | reprojects the previous completed RGBA16F history, clamps it to the current 3x3 neighbourhood, and writes the other retained history image before tone mapping |
| `Bloom` | with `set_bloom`: `cy/bloom.slang`'s prefilter, downsamples, upsamples and composite, one graph pass each; `bind()` refuses a frame whose chain has bloom and no renderer |
| `PostProcess` | `cy/fullscreen.slang`'s **own** resolve entry points: exposure, tonemap, straight into the frame's output — reading `FrameResources::post_source`, which is the bloomed colour when bloom ran. With `FrameViewData::temporal_feedback[2]` above zero it dithers over so many steps of its eight-bit sRGB target; zero, the default, is the arithmetic without it |

## The pictures

`docs/design/images/pipeline-frame-m8c-recorded.png` is this layer's frame, read back off an
RTX 5060. `docs/design/images/pipeline-frame-m8c-no-callbacks.png` is the identical frame — same
scene, same assembly, same graph, same device frame — with an empty `FrameSinks`, which is what the
engine did before this milestone. Both are written by `render.pipeline` on every run, from one code
path with one argument changed.

## Three things it refuses to own

**Geometry.** `GeometrySource` is the seam a caller fills: three stream buffers, an index buffer and
a per-draw lookup. The mesh table is the render server's and this module holds no copy of it, for
the same reason `FrameAssembly` holds none.

**Policy.** It creates the pipelines the `PipelineSetup` names, and the setup's formats, sample count
and feature flags are decisions `cy::rendering-arbiter` and the post chain already made.

**Shader compilation.** The SPIR-V is committed (`shaders/frame_spirv.h`) because `CY_SHADER_SLANG`
is off by default and off in Profile and Shipping, and `shader-system` requires a shipping build to
"contain compiled backend-native shader artefacts and no Slang compiler".
`src/rendering/shaders/cy/frame.slang` is the source and its header carries the invocations.

## Set 0 carries the globals block and the material texture table — M11.c task 3.7

The frame's fragment shader samples `cyMaterialTextures[]` out of the engine's global texture table,
and until this task it could not. The pieces were all built and none of them met:
`cy/material.slang` declared the array at **(set 0, binding 1)** and its sampler at **(set 0,
binding 2)**, `rhi::Device::global_texture_table()` filled that set, and `MaterialTextureTable` made
cooked pixels resident in it — while this module's set 0 carried `cy/globals.slang`'s block at
binding 0 and nothing else. **A pipeline binds one set per index**, so a program that wants both
needs a set 0 that has both. `FramePipelines::create_layouts` now builds that set, and
`FrameBindings::write_sets` writes both halves of it every frame, because the set is allocated every
frame.

**The slot index stays the device's.** `FrameBindings::set_material_textures` writes each resident
view at `array_index = slot`, and the slot is what `Device::bind_texture_globally` handed out — this
module allocates none of its own. So a material's slot word means the same thing to the frame's set,
to the device's own table, and to any other consumer of either; the two sets differ in which
descriptors are written, never in what a number means.

**Environment fields use set 0, binding 3.** `cy.field` declares an array of packed field-image
storage buffers there. `FramePipelines` includes a bounded 16-slot table in its global layout and
`FrameBindings::set_environment_fields` accepts the slot and buffer supplied by the scene. The
frame rewrites those descriptors alongside its globals each frame. A caller with no field images
leaves the table empty; non-empty tables require a bindless device, and a field material may use
only a slot the caller actually bound. Field slots
are separate from the material texture table. The editor viewport still needs to create and bind
the weather-owned wind image before it can enable its authored wind graph.

**The macOS viewport's answer was read first and could not be lifted.** `samples/03-first-light`
solved the same problem two days earlier by giving its compiled-material path a SECOND pipeline
layout — the device's table at set 0, the material's parameters at set 1, and its own globals moved
to set 2 — which works because a sample owns its shaders and can renumber them. The frame cannot:
`cy/globals.slang` fixes the globals block at (set 0, binding 0) for every shader in the engine, and
sets 1 and 2 are the view and the pass. Moving the frame's globals would move them for
`cy/fullscreen.slang` and everything else compiled against the standard library, so the set that
carries both is the only arrangement that leaves the convention intact.

**Four maps a material.** The words are base colour, normal, occlusion-roughness-metallic and
emission, and each picture multiplies its factor. A normal map needs no vertex tangents:
`surfaceNormalOf` in `cy/frame.slang` finds the directions the UVs grow along from the pixel's own
derivatives, so a skinned or a graph-deformed vertex stage takes one as it is.

**A frame that says nothing samples nothing.** `FrameViewData::material_textures` defaults to
`kNoMaterialTexture`, so a caller written before the field existed uploads the frame it always
uploaded and photographs the picture it always photographed. `apply_standard_defaults` now writes
the same sentinel into every texture slot of a material, which the comment there had claimed since
M3 while the block actually held zero — and zero is a perfectly good slot of the global table.

**Metal now captures the frame.** The view resources in `cy/frame.slang` are one `ParameterBlock`,
matching the Metal RHI's argument buffer for set 1. Slang compacts the MSL entry-point indices when
other sets are unused; `shaders/embed_msl.py` checks and remaps the view to buffer 1 and the draw
push constant to buffer 3. The captured geometry is committed as
`docs/design/images/pipeline-frame-metal-recorded.png`. Metal still shades material constants: its
bounded material texture argument buffer remains separate work.

**A module longer than a string literal is joined at compile time.** Decals, fog, motion blur and
lightmaps grew the forward fragment's MSL to 66,597 bytes, and Apple clang refuses a literal over
65,536 even when it is split into adjacent pieces (`-Woverlength-strings`, an error under `-Werror`).
`shaders/embed_msl.py` emits any module over 16,000 bytes as line-aligned chunks that a `consteval`
function copies into one array. The name and type stay the same, so `sizeof(k) - 1` at the call
sites is unchanged. `integration.render_embed_msl` compiles a 70 KB module with the engine's
compiler and warnings and checks it comes back byte for byte.

## The ambient occlusion term — `FrameViewData::occlusion_control`

Appended to the view block, defaulted to "none", so every caller that predates it uploads the frame
it always uploaded. A caller that runs `occlusion::AmbientOcclusionPass` names its target at a slot
of set 0's texture table (`FrameBindings::set_material_textures`) and writes the slot into `.x`;
`cy/frame.slang`'s forward fragment then multiplies the AMBIENT term by the visibility and leaves the
direct sum alone unless `.y` asks for the non-physical option. The six `frame.slang` entry points
were regenerated for the longer block; the fullscreen resolve and temporal entries are unchanged.
`render.ambient_occlusion` renders this module's scene with the stage on.

## Soft and contact shadows — `FrameViewData::soft_shadow_control` and `soft_shadow_shape`

Appended after `occlusion_control`, for the same reason. `.x` of the control carries two flags:
`kSoftShadowPcss` filters the directional shadow with `cy/shadow.slang`'s percentage-closer soft
filter, whose shape — the penumbra per unit of light-space depth, and the smallest and largest
kernel — is `soft_shadow_shape`, and `kSoftShadowContact` takes the darker of the map's visibility
and the contact term named by the slot in `.y`. `lighting::write_soft_shadow_words` fills both from
`make_pcss_shape`. ZERO FLAGS, THE DEFAULT, IS THE 3x3 FILTER UNCHANGED: `render.soft_shadows` pins
the frame with the setting off to a reference rendered by the pre-change SPIR-V. The frame's modules
were regenerated: the five `frame.slang` entry points that read the block changed, and the shadow
fragment and the fullscreen resolve and temporal entries came out byte-identical.

## The irradiance volume — `FrameViewData::probe_volume_*`

Three words appended after `soft_shadow_shape` (the block is 512 bytes), defaulted to "none". A
caller that runs `light_probes::ProbeVolumeTexture` names the texture at a slot of set 0's texture
table and calls `light_probes::write_probe_volume`, which writes the slot and grid size, the volume's
origin RELATIVE TO THE CAMERA and its spacing, and the coefficient scale, normal offset and
visibility slack. `cy/frame.slang`'s forward fragment then takes the ambient radiance from
`probeVolumeAmbient` in place of the flat sky term, and ambient occlusion multiplies it as before.
The five `frame.slang` entries that read the block were regenerated for the longer one; the shadow
fragment and the fullscreen resolve and temporal entries came out byte-identical.
`render.light_probes` renders this module's scene with it.

## Volumetric fog — `FrameViewData::volumetric_fog_control`

One word appended after `decal_control` (the block is 544 bytes), defaulted to "none". A caller
that runs `fog::FogPass` names its volume at a slot of set 0's texture table and writes the slot into
`.x`; `cy/frame.slang`'s forward fragment then multiplies its colour by the transmittance between
the surface and the eye and adds the in-scattering, through `cy/volumetric_fog.slang`, which reads
the volume texel by texel. The five `frame.slang` entries that read the block were regenerated for
the longer one; the fullscreen resolve and temporal entries are unchanged. `render.volumetric_fog` pins the frame with the slot unset to a reference rendered by the pre-change
SPIR-V, and with an empty volume bound to the frame with none.

## Spot shadow maps — `spot_shadows.h`

`choose_spot_shadows` takes the eight casting spots in the picture that matter most, and `SpotShadowAtlas` draws one tile
of 512 texels for each, every frame, with the pipelines that draw the sun's map: `FrameUpload::spot_shadows` gives each
tile a view block of its own, whose shadow rows are that spot's. `AssemblyView::spot_shadow_casters` culls the scene once
for each, and draws that no other pass has follow the sun's extra casters in the draw list. A view leaves out what is smaller
than a texel from where the light is. The camera has no say in it: a lamp's tile is kept while the camera moves.

**The forward pass reads them**, and volumetric fog. `write_spot_shadows` gives the view block the atlas' texture slot, the
number of maps and each one's four rows, appended after `viewmodel_control` (the block is 1360 bytes) and defaulted to
"none". `accumulateLights` then takes less of a spot by what its map says, for every material the forward lighting shades,
on a draw that receives shadows. A frame with no map is byte for byte the frame it was. `spots_without_map` lists the casting
spots a frame had no map for.

- **The filter is fixed to the map**: a tent of 4 x 4 comparisons, three texels wide, by texel loads held inside the tile.
  An edge is a function of where the surface is, so it is still while the camera moves and has no noise for temporal
  accumulation to resolve. The rotated disc and the blocker search of the sun's map are not used.
- **The bias is a distance**, from what a texel measures at the surface: two texels times
  the sine of the slope off the derivatives' plane and off the shading normal's both, either of which can be wrong
  (`cy/spot_shadow_bias.slang`), and half a texel towards the lamp.
- **The maps hold the faces the lamp lights.** The shadow pipelines keep the faces turned away; a map's projection is
  mirrored, which swaps the two. With the far faces, a solid that stands on the ground let a line of light through along its
  foot.
- **The stochastic path over many lights** has a visibility of its own and does not read them.

## Maps of depth alone — `PipelineSetup::shadow_depth_only`

With it the shadow pipelines have no colour attachment, and no fragment stage but where a material cuts holes. The map is the
sampled depth texture itself; there is no depth bias in the rasteriser, so it holds the numbers that the colour held. The atlases here
need it. Without it, the default, a frame has the two targets it had: `FrameResources::shadow_color` is the same resource as
`shadow_depth` in the one case and another in the other.

## Fewer triangles for small shadows — `coarse_casters.h`

`CoarseMesh::build` makes up to five coarser index lists over a mesh's own vertices, by putting them into grids, and measures how far
each is off. A `FrameGeometrySource` asks the recorder which map is being drawn (`draws_sun_world`, `drawn_sun_cascade`,
`drawn_lamp_view`) and gives the coarsest list that `coarse_level` allows. `RecorderReport::shadow_triangles` counts them. These
are for shadows: a list is off by whole cells and has no normals of its own.

## The sun's shadow maps — `sun_shadows.h`

A frame that draws an authored world has one map of the whole of it, 2048 texels wide, and up to four finer ones about the camera,
1536 wide, in one texture (`SunShadowAtlas`). `rendering/lighting/cascades.h`'s `fit_sun_shadows` says how large each is and
where; `sun_world_casters` and `sun_cascade_casters` are their views for `AssemblyView`; `write_sun_shadows` tells the view
block; `FrameUpload::sun_cascades` gives each cascade a view block of its own, and `FrameRecorder::set_sun_atlas` has the
shadow pass draw the world's tile and then each cascade's from the draws `FrameAssembly::cascade_casts` names.

- **One light space.** A cascade is the world map's clip space scaled and moved in x and y, so a reader transforms a place once.
- **Chosen by distance from the eye**, for a surface, a blade and a sample of fog alike. In the last 15 per cent of its reach
  a map gives way to the next. Which distances the maps have goes by the eye and the world's box, never by what is in view.
- **The filter is the spots'**, a tent of 4 x 4 comparisons held inside the tile, and the bias two of the map's own texels. The
  nine even comparisons, and the rotated disc with its blocker search, are for a frame with one map that fills its texture, which
  is what a block that says nothing of cascades has.
- **The maps hold the faces turned from the sun**, unlike a spot's: a sheet thinner than the filter reaches across its depth
  shades itself where the sun grazes it.
- **What is in a map**: `leave_out_unseen` tells the casters' views who reads each map. A caster whose shadow falls only where
  another map is read is left out, which no picture shows, and so is one under a texel or a pixel. Without it a view takes
  everything.
- **Memory**: 16 MiB for the world's map alone, 63 with cascades: depth and nothing else. The larger texture is made when a world first needs one,
  and kept. Replacing it needs a device that waits, so `make_room` is called before the texture is bound.
- `SunShadowAtlas::timed` takes the pass' time on the device.

Four fields hold it, appended after `spot_shadow_to_clip` (the block is 1472 bytes).

## Per-object motion — `FrameViewData::motion_control` and `instance_history.h`

One word appended after `volumetric_fog_control` (the block is 560 bytes). `FrameBindings` keeps the
instance rows it uploaded last frame and writes each row's previous placement AFTER the current rows
in the same instance buffer — the ring is sized twice as deep, so the view set's layout is
unchanged — and `motion_control.x` says where they begin. A kept row is rebased by the camera's
displacement (`FrameUpload::camera_motion`, which `upload_for` takes from the temporal framework).
Which kept row is a slot's last one is told by its stable identity (`FrameUpload::instance_ids`): the
same slot's as a rule, and when a row came or went before it, the one that is looked up. A row whose
identity was not there, one that went more than `kFarthestInstanceStep` (it was put there) and any row
after a history cut (`FrameUpload::motion_cut`) is new, and its previous row is its current one. A
camera that only turned fast cuts the picture's history and not the rows'. `FrameUpload::object_motion`
is on by default; off writes `kNoPreviousInstances` and the prepass writes camera motion alone.

`InstanceHistory` writes the previous rows through `RowSink`, which cannot be read. The ring is mapped
device memory, and comparing each row there after writing it was 0.6 ms a frame for a thousand
instances.

The depth pipeline binds THREE streams: position, the packed normal, and the previous positions at
`kPreviousPositionStream` — the position stream again for a rigid mesh, so the value is the current
one bit for bit. A lookup that sets `DrawGeometry::has_previous_vertices` names last frame's vertices
in the other half of a double-buffered output with `previous_vertex_offset`; the recorder draws from
the smaller of the two starts and offsets each binding to its own half, because a vertex-buffer
offset cannot be negative. The five `frame.slang` entries that read the block were regenerated; the
shadow fragment and the fullscreen resolve and temporal entries came out byte-identical.

**The recorder binds each pass's pipeline before its descriptor sets** (`bind_frame_sets` takes the
pass's `FramePipelineKind`). A Vulkan set binds to the bind point of the last pipeline bound, and a
compute stage between two graphics passes — motion blur between the temporal resolve and the
post-process — left it at compute: the post-process's sets went there and the resolve sampled the
temporal pass's set, so the blur never reached the frame. `render.motion_blur` (d)'s open-shutter
control is the regression case.

## Area lights and many lights — `FrameViewData::lighting_control` and `directional_lights`

Two `uint4` appended to the view block (688 bytes). `lighting_control`: x the LTC table's texture
slot, y the stochastic path's irradiance slot, z its reservoir slot, w `kStochasticLighting` — each
`kCyNoMaterialTexture`/zero when unused. `directional_lights`: up to three directional light
indices, flagged `kDirectionalListed`, so the fragment does not walk every light to find them (at a
thousand lights the walk alone cost 7.7 ms of a 1080p frame). `FrameUpload` gains
`cluster_headers_buffer`, `cluster_indices_buffer` and `lights_buffer`, which bind the device's lists
in place of the host's.

## The render extent — temporal upscaling

With `AssemblyDescription::render_width`/`render_height` below the output, `FrameRecorder` records
every scene pass — prepass, opaque, sky, translucency — at `FrameAssembly::render_width()`/
`render_height()`, and `upload_for` writes the jitter, the shaders' extent and the cluster grid at
it; the post-process, the outlines and the interface still record at the output extent after the
temporal producer. The frame's own temporal resolve is not recorded when a producer declares the
stage. At equal extents every byte uploaded is the one uploaded before; `render.upscale_off` pins it.

## The lightmap — `FrameViewData::lightmap_*` and the fourth vertex stream

Two words appended after `motion_control` (the block is 592 bytes), defaulted to "none". A caller
that runs `lightmaps::LightmapTextures` names the atlas planes at slots of set 0's texture table and
calls `lightmaps::write_lightmaps`, which writes the slots, the encoding and the page layout — or
nothing, under a GI mode that `gi::exclusion_for()` says excludes lightmaps. A draw finds its
rectangle in `GpuDrawInstance::gi_address`, which the draw list has always carried.

THE FORWARD PIPELINES TAKE A FOURTH STREAM, the cooked `TexCoords2`, at binding and location 3
(`kLightmapUvStream`, `TEXCOORD1`). `GeometrySource::lightmap_uvs` supplies it; a source that has none
gets its UV0 buffer bound there, which no draw reads, because a draw reads `lightmapUv` only when
its `gi_address` names a rectangle. So `kForwardPassStreamCount` is four and every caller that
predates the stream binds what it bound and draws what it drew — `render.lightmaps` (c) holds the
corner with no lightmap to a reference drawn by the frame shader before lightmaps existed. The
depth pass keeps its three streams and the shadow pass its one. The frame's modules were
regenerated for the longer block and the new interpolant; the fullscreen resolve and temporal
entries came out byte-identical.
`render.lightmaps` renders this module's scene with it.

**The baked lights (`add-lightmap-frame-shadow-mask`).** Three more words appended, and the block is
640 bytes: `lightmap_shadow_lights` (the index into `cyLights` of the light each shadow-mask channel
shadows, `kNoLightmapLight` by default), `lightmap_direct_lights` (a 128-bit set over `cyLights`
indices whose direct term the texels hold, zero by default) and `lightmap_debug` (the texel-density
view, off by default); `lightmap_layout.w` is now the mask's slot, `kNoMaterialTexture` by default.
On a lightmapped draw the forward fragment reads the mask once and the light loop takes
`min(realtime visibility, mask channel)` for a stationary light and no direct term for a baked one;
the lightmap and the mask are sampled with the implicit level of detail over the uploaded mip chain.
On any other draw the light loop's arithmetic is the same, and `render.lightmaps_metal` (c) holds
the Metal frame with no lightmap to a reference drawn on the M2 Max by main's frame shaders.
`shaders/regenerate.py` runs every slangc invocation `cy/frame.slang`'s header lists and both
embedders; it reproduces the committed headers byte for byte from the same source, except
`kFrameResolveVertexSpirv`, whose two built-in variables the pinned slangc numbers in the other
order (the subtraction is the same).

## Skinned draws — `PipelineSetup::skinned` and `DrawGeometry::skinned_positions`

Issue #76 stage 3. With `PipelineSetup::skinned` the pipelines include skinned variants of the depth,
opaque and transparent pipelines (`skinned_pipeline(kind)`; the shadow pass uses its standard
pipeline, which reads the position alone): the same state with the normal attribute declared
`rhi::Format::Rgba16Snorm` — the skinning pass's `render::PackedNormalTangent`, bound as it was
written — and `cy/frame.slang`'s `cySkinnedDepthVertex` and `cySkinnedForwardVertex`, which move the
signed pair into the range `decodeOctahedral` takes and call the rigid entry points. The two entries
are appended at the END of `frame.slang`, so no rigid entry's line moves and every committed module
came out byte-identical. Off, the default, creates nothing a frame before skinned draws created.

A geometry lookup marks a draw skinned by naming the skinning output's buffers in
`DrawGeometry::skinned_positions` and `skinned_frames`, with `vertex_offset` and
`previous_vertex_offset` as vertex indices into them and `static_vertex_offset` where the mesh's UVs
are in the source's streams. The recorder binds each stream at its own byte offset and records the
draw from vertex zero, so the windows never have to line up; the prepass reads last frame's window as
`kPreviousPositionStream`. A skinned draw does not consult the caller's `DrawPipelineFn`, because a
material variant's vertex stage reads the rigid encoding, and it is skipped and counted when the
pipelines were created without the variants. `bind_draw_positions` is the same binding for a pass that
draws positions alone — the selection mask. `RecorderReport::skinned_draws` counts what was drawn.
`cy::rendering::skinning::SkinnedScene` is what produces the output, and `frame_skinning.h` fills the
`DrawGeometry`.

## What is measured and recorded rather than hidden

* **The rigid normal stream is `Rgba16Sfloat`**, carrying the octahedral pair as half floats
  remapped to [0, 1] rather than `render::PackedNormalTangent`'s 16-bit snorm form, because it was
  written when `rhi::Format` had no `Rgba16Snorm`. `pack_normal_stream` is the bridge. The format
  exists now (issue #76 stage 3) and the skinned pipelines below use it; the rigid streams keep their
  encoding, so no frame drawn before changed.
* **`SV_VertexID` costs a device feature, and the device carries it.** Slang lowers it to
  `gl_VertexIndex - gl_BaseVertex`, which declares the SPIR-V `DrawParameters` capability, so
  `src/backends/rhi/vulkan/` creates its device with `shaderDrawParameters` and refuses one without
  it. Until M11.d `cy/fullscreen.slang` took `SV_VulkanVertexID` instead, which needs no feature and
  which DXC rejects (`m11c:every-shader-reaches-every-target`). The subtraction is of zero because
  every draw of the resolve and the temporal resolve is `draw(3, 1, 0, 0)` — the one base on which
  SPIR-V and Metal agree about the index — and `integration.render_pipeline`'s *every procedural
  draw starts at vertex and instance zero* holds every procedural draw of the frame to it.
* **Multisampled frames are refused, not mis-drawn.** `bind()` fails naming the mismatch rather than
  letting a pipeline created for one sample count meet an attachment with another.

## Instanced runs — `DrawPipelineSelection::instanced`

A pipeline from `set_draw_pipeline` may say that its vertex stage reads `drawInstances` at
`drawIndex + SV_InstanceID`. The recorder then draws a run of neighbours with one call: the same key
but for its depth, surface, material and vertices, and neither skinned nor deformed. The list's order
is kept. The callback is asked once a run, so it must answer alike for all the draws of one material,
mesh and surface. `DrawPush` carries the run's first record, and the call still starts at
instance zero. The frame's own shaders index by the push constant alone and are never merged.
`set_instancing(false)` records one call a draw; `RecorderReport::draw_calls` counts the calls.

## Texture hot reload — `texture_reload.h`

`TextureAssetReloader` is the reload listener the `core-assets-and-io` hot-reload requirement asks
for: "Reload SHALL notify dependents so derived state (GPU uploads, material instances) is rebuilt".
A caller `track`s a texture asset (decoded with `decode_cooked_texture` and made resident in the
`MaterialTextureTable`) and `bind`s each material instance parameter that samples it. The reloader
registers an observer on `AssetSystem`; the observer only queues the id under a mutex, because it
runs on whichever thread reloaded. `apply()`, called once per frame on the render thread, then for
each queued id:

1. decodes the new payload and uploads it into a NEW slot — the old one stays bound meanwhile;
2. rewrites every bound material instance to the new slot (`MaterialTable::set_texture`);
3. waits for the device and releases the old image and slot (`MaterialTextureTable::release`).

A payload that does not decode (wrong size, unknown format) is refused at step 1: nothing is
rebound, the outcome says why, and `texture.reload.refused` is logged. Tests:
`integration.render_pipeline` (`test_texture_reload.cpp`, null device) and
`render.forward_material_texture` 'an edited texture asset reaches the materials that sample it
without a restart' (the new texels in a rendered frame).

## The suites

| Suite | Kind | What it proves |
|---|---|---|
| `integration.render_pipeline` | integration | the sinks carry six callbacks, including temporal resolve; a frame with them records every draw while an empty `FrameSinks` records nothing; the history and upload rings turn over beyond the frames-in-flight count; with bloom in the chain every step is recorded and the post-process reads the bloomed colour, and a chain with bloom and no renderer is refused |
| `render.pipeline` / `render.pipeline_metal` | render | Vulkan and Metal compare captured pixels, including a shaded frame against the same frame with no record callbacks, and measure temporal accumulation and determinism. Mixed backend builds register both suites; a machine without a requested backend is reported as skipped by CTest. |
| `render.bloom` | render | bloom on Vulkan, measured on the linear HDR the composite writes: a bright block's halo falls off and is centred on it; intensity zero and a scene below the knee return the input bit for bit; the frame never gains energy and the halo gives most of the threshold's energy back; the Karis average suppresses a single-texel firefly and holds it stable under a one-texel shift; anamorphic and lens dirt; the assembled `FrameScene` with bloom at zero is texel-identical to the frame without it; and with bloom off it matches `tests/references/frame_scene_before_bloom.png`, captured before bloom existed |
| `integration.render_pipeline` (`test_texture_reload.cpp`) | integration | a reloaded texture is re-uploaded and every material instance naming it rebuilt; an undecodable reload keeps the old binding and says why |
| `render.forward_material_texture` | render | the same scene rendered three times on a Vulkan device — every texture slot unbound, a pattern bound as every material's base colour, and **that texture replaced by its declared average** — and the differences between the three pictures. Vulkan only, because the case needs a device with a global bindless table |

Both go red when `FrameRecorder::sinks()` stops attaching callbacks — which was run, not assumed.

## For the next caller — `samples/08-vertical-slice`, and anything else with a device

Task 1b.2 wants the slice's frame CAPTURED rather than drawn, and the slice's
`Presentation::update_frame` already assembles one. What it has to add is six calls, in this order,
inside the host's device frame:

```cpp
// Once, after FrameAssembly::initialize and attach_device.
PipelineSetup setup;
setup.color_format  = description.color_format;   // the assembly's own
setup.depth_format  = description.depth_format;
setup.output_format = <the swapchain's format>;
pipelines.initialize(device, setup);
bindings.initialize(device, pipelines,
                    BindingCapacity::for_grid(grid, max_draws, max_instances,
                                              material_capacity, max_lights));
recorder.initialize(pipelines, bindings);
recorder.set_geometry(<three stream buffers and a per-draw lookup>);

// Per frame, between Device::begin_frame() and Device::end_frame().
recorder.bind(assembly);
FrameSinks sinks = recorder.sinks();
sinks.surfaces = <the mesh table's surface query>;
assembly.assemble(index, view, sinks, graph, report);
bindings.upload(frame_slot, upload_for(assembly, report, projection * view, view,
                                       instance_rows, globals, material_offsets));
assembly.execute(executor, graph, report);
```

`recorder.bind()` refuses rather than mis-draws when the pipelines and the frame disagree about a
format or a sample count, so the mistake surfaces at the call rather than as a validation error a
hundred frames later. `src/rendering/pipeline/tests/frame_scene.cpp` is a complete worked example of
every one of those arguments, including the instance rows and the derived material offsets.
