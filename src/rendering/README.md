# `src/rendering/` — layer 4

The renderer's engine-side code: everything that consumes the RHI and is not a backend.

**Governed by**: `rhi-and-render-graph`, `rendering-architecture`, `rendering-geometry-and-resources`,
`rendering-materials-and-shading`, `rendering-forward-clustered`, `rendering-lighting-and-shadows`
and `rendering-culling-and-lod`.

| Subdirectory | Target | What it is |
|---|---|---|
| `graph/` | `cy::rendering-graph` | the render graph: barriers, aliasing, scheduling and semaphores, derived from declared reads and writes |
| `contact_shadows/` | `cy::rendering-contact-shadows` | screen-space contact shadows on the device: a short trace toward the directional light through the prepass depth, into a target the forward pass reads as an addition to the shadow map's visibility, through `FrameStageDeclaration` |
| `fog/` | `cy::rendering-fog` | volumetric fog and light shafts on the device: a froxel volume filled with a height fog and authored volumes, lit by the sun through the shadow map, integrated front to back into a texture the forward pass applies to every surface — or into the atmosphere's own table — through `FrameStageDeclaration` |
| `motion_blur/` | `cy::rendering-motion-blur` | motion blur on the device: a tile reduction of the prepass velocity, the neighbourhood's dominant direction and a depth-aware gather at the shutter angle, at the frame's `MotionBlur` stage through `FrameStageDeclaration` |
| `upscale/` | `cy::rendering-upscale` | temporal upscaling on the device: the scene below the output extent with the temporal framework's jitter, reconstructed at the frame's `Temporal` stage from motion vectors and a history kept at the output, with disocclusion and shading-change rejection, a reactive mask, locks, sharpening and Quality/Balanced/Performance/native modes; the vendor upscaler seam and dynamic resolution |
| `selection/` | `cy::rendering-selection` | selection outlines and unit highlights: the marked objects drawn again into a mask with the frame's own geometry, and an edge pass over the tonemapped colour at `SelectionOutlines`, with the gameplay component that marks an entity |
| `depth_of_field/` | `cy::rendering-depth-of-field` | depth of field on the device: the physical circle of confusion gathered as separate near and far fields at half resolution, composited before bloom at `DepthOfField` through `FrameStageDeclaration` |
| `occlusion/` | `cy::rendering-occlusion` | ground-truth ambient occlusion on the device: the horizon search, the shared denoiser's cascade, and the target the forward pass samples through `FrameStageDeclaration` |
| `light_probes/` | `cy::rendering-light-probes` | an irradiance volume in the frame: `gi::IrradianceVolume`'s probes as a texture the forward pass samples in place of the flat ambient, and the view-block words that place it |
| `fog_of_war/` | `cy::rendering-fog-of-war` | fog of war in the frame: one team's grid (read, never written) as a visibility texture faded in time and smoothed at its edges, applied to every surface on linear HDR at `FogOfWar` through `FrameStageDeclaration`, and the same field as the minimap's overlay |
| `minimap/` | `cy::rendering-minimap` | the topographic minimap: a height field baked once as a map draws ground — painted colours, hillshade, contour lines at an interval, water by depth and its shore, roads — a team's fog over it through fog_of_war's own sampler, redrawn only where the field moved, and icons stamped on top |
| `decals/` | `cy::rendering-decals` | decals in the frame: a view's ranked decals and the assembly's decal lists as a word table in the frame's texture table, applied by `cy/decal.slang` to the surface before the light loop |
| `layered_surface/` | `cy::rendering-layered-surface` | a ground of many layers, at most four at a pixel: the table `cy/layered_surface.slang` reads and the processor's reference for it |
| `layered_ground/` | `cy::rendering-layered-ground` | a ground drawn with `layered_surface/`: the opaque pass's pipeline variant, the table and the ground's place under the eye a frame slot, the tiers and the reason one is not drawn. The RTS map and the editor's viewport draw with it |
| `foliage_surface/` | `cy::rendering-foliage-surface` | plants in the forward frame: cut-out leaves drawn from both sides with light through them, the wind in the vertex stage, coverage-preserving mips and a dithered cross-fade between levels, as pipelines a draw selects through `FrameRecorder::set_draw_pipeline` |
| `model_surface/` | `cy::rendering-model-surface` | an imported model's surface where the frame's own shaders do not draw it: cut out by its alpha, seen from both sides, or with textures that clamp or mirror, rigid or skinned, as pipelines a draw selects |
| `lightmap_bake/` | `cy::rendering-lightmap-bake` | the lightmap bake: shared atlas pages, every texel path traced by `gi::PathTracer`, denoised, dilated and stitched, the caches' seeds from the same run, and the cooked payload |
| `lightmaps/` | `cy::rendering-lightmaps` | a baked lightmap in the frame: the atlas planes as textures, the view-block words, and the ambient-source rule read off `gi::exclusion_for()` |
| `viewmodel/` | `cy::rendering-viewmodel` | the first-person weapon view: the viewmodel's own projection with its depth squeezed against the eye, the assembly's second cull and the mark its draws carry, the view-block words the frame's `cyViewmodel*` entries read, and last frame's lens for its motion vectors |
| `gi_world/` | `cy::rendering-gi-world` | a world of placed meshes, lights, volumes and settings kept as a `gi::IlluminationSystem`: what the editor's viewport and a packaged game are both lit from |
| `assembly/` | `cy::rendering-assembly` | **the frame**: one view of one world, culled, sorted, clustered, declared as passes and executed. M8.b task 11.2 — the module that links the eight M7's closing gate found were linked by nothing but their own tests |

## Why layer 4 and not layer 2

`rendering-architecture`'s render server is a server, and servers are layer 2. The render graph is
not a server: it calls the device, creates transient resources, records command buffers and emits the
barriers it derived. A graph at layer 2 would need the RHI injected as an abstract interface it is
not allowed to name — which is the shape you get when a layer number is chosen before the dependency
is looked at. The graph sits above the backends because it uses one.

## The invariant this directory carries

**A pass declares what it reads and what it writes, and has no API to emit a barrier.** That is M3's
whole point (design.md §2): it is a property of the thirtieth pass, and the thirtieth pass obeys it
because the first one did. `graph/include/cy/rendering/graph/graph.h` is the entire vocabulary a pass
author has, and `graph/src/compile.cpp` is where everything else is derived.

`cy::rendering::GraphExecutor` is the one type in the engine that can reach
`cy::rhi::Device::barrier_recorder()`. `tools/layercheck/layercheck.py --check barriers` fails the
build if a barrier symbol appears anywhere else, and
`tools/layercheck/fixtures/barrier-outside-graph/` is the deliberate violation that proves the check
still fires.
