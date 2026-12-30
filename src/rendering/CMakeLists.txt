# src/rendering/ — layer 4: the renderer's engine-side code, above the RHI and below the runtime.
#
# M3 opens this layer with the render graph. `rendering-architecture`'s render server is layer 2 and
# lives in src/servers/render/; what belongs here is everything that consumes the RHI and is not a
# backend: the graph, the GPU scene, the passes, the material and mesh representations.
#
# WHY LAYER 4 AND NOT LAYER 2. The render graph calls the device: it creates transient resources,
# records command buffers and emits the barriers it derived. A server is layer 2 and cannot see a
# backend, so a graph at layer 2 would need the RHI injected as an abstract interface it may not
# name — which is the shape you get when a layer number is chosen before the dependency is looked
# at. The graph sits above the backends because it uses one.
add_subdirectory(graph)

# The extract stage: an ECS world and a scene tree become a render snapshot at M2's commit
# boundary. Layer 4 because it reads the scene layer, which is layer 4; it names no device, which is
# what keeps extraction on the simulation thread honest.
add_subdirectory(scene)

# 2d/ is Cyberdyne's 2D pipeline and M8.b task 9.5: primitives, the sort key, batching, tilemaps, 2D
# lights and shadows, the screen-space distance field and `Camera2D`. It is the CPU half — no device,
# no command buffer — so its whole suite runs on a machine with no display, which is the same
# division culling/ draws between deciding what is visible and drawing it.
add_subdirectory(2d)

# The material model: the BRDF the shaders implement, the GPU material table, the standard
# material, the fallbacks, and validation. Read after graph/ only because these two do not depend on
# each other — the frame's passes, which arrive later in this directory, consume both.
add_subdirectory(material)

# Culling and level of detail: the spatial indices, the per-view visible sets, and the LOD, HLOD and
# shadow-caster decisions. Before forward/ because the frame consumes a visible set; after material/
# only because neither depends on the other.
add_subdirectory(culling)

# THE HIERARCHICAL DEPTH BUFFER, and it is ONE piece of work that two rows were waiting on. M11.c
# task 4.1. `rendering-culling-and-lod`'s occlusion cull was refused by name in `GpuCullPass::upload`
# because no pyramid existed on a device, and `virtual-geometry`'s cluster-granular occlusion had its
# seam already cut with a counter reading zero. Both consume this module and neither owns it, so
# "one buffer, two consumers" is something the link line says rather than something a reader has to
# take on trust. Read before gpu_culling/ and virtual_geometry/ because both depend on it.
add_subdirectory(hzb)

# CyberGeometry: the virtualised geometry path. The cooked asset and its pages, the cluster
# hierarchy and its crack-free error metric, the GPU geometry cache and its streaming feedback, GPU
# traversal and cluster culling, and the visibility buffer with material resolve. M7 section 7.
#
# Layer 4 rather than layer 2, which is where `virtual-texturing` sits: this module dispatches
# compute and owns a render target, and a server may name neither. Its own CMakeLists.txt carries
# the argument.
add_subdirectory(virtual_geometry)

# GPU-driven culling's dispatch: the compute pass `cpu_reference_cull` was written to be checked
# against, and the first module in this tree to create a compute pipeline. M7 task 5.1. Separate from
# culling/ because that module names no device, no graph and no shader — which is what lets its whole
# suite run headless — and this one names all three.
add_subdirectory(gpu_culling)

# CyberTexture's device half: the feedback buffer a shader writes, the GPU resolve that compacts it
# without a per-pixel stream reaching the CPU, the page table a shader samples, and the two-subsystem
# residency composition that arbitration exists for. M7 tasks 4.1, 4.2 and 4.3.
# src/servers/render/virtual_texturing/README.md names this module in advance and says what it owes.
add_subdirectory(virtual_texturing)

# Lights, their physical units, the shadow atlas and the directional cascades. The CPU half of
# `rendering-lighting-and-shadows` at Seed: no device, no shader, and the GPU-side light record laid
# out to match cy/light.slang field by field.
add_subdirectory(lighting)

# The frame itself: the cluster grid and its light assignment, the depth prepass, the sorted draw
# list, and the thirteen-stage pass order declared into the render graph. Last of the C++ modules,
# because it consumes every one above it.
add_subdirectory(forward)

# The engine's own Slang source: the shader standard library `shader-system` requires, and the
# shaders the frame is built from. It compiles no C++ — the target stages the tree so a test, a tool
# or the sample reaches the modules through the virtual filesystem rather than through a source
# path. The compiler that consumes them is src/backends/shader/ at layer 3, because a SPIR-V header
# may not appear above the backends.
add_subdirectory(shaders)

# CyberShadow: the virtual shadow address space, receiver-driven pages, clipmaps and their snapping,
# the page cache, precise invalidation, update classes, the shadow budget, derived bias and the
# fallback chain. Tasks 8.1 and 8.2. After lighting/ because the conventional atlas and cascades are
# the fallback this module degrades to, and neither depends on the other.
add_subdirectory(shadows)

# CyberRay: the renderer service that owns acceleration structures — bottom-level lifecycle and
# refit policy, the top level, a geometry adapter per geometry source, the ray query interface, the
# build budget, and the capability gate. Task 9.4. Before gi/ because the hardware tracing tier is a
# consumer of this interface and not the other way round; it names no device, for the reason its own
# CMakeLists.txt gives.
add_subdirectory(raytracing)

# CyberRay on the device (issue #35 stage 3): a `rt::StructureMirror` that builds, refits and
# updates the service's structures through the RHI. After raytracing/ and graph/, which it
# depends on; gi_gpu/ below traces what it builds.
add_subdirectory(raytracing_gpu)

# CyberDenoiser: the ONE accumulation and edge-aware filter every stochastic signal goes through —
# indirect diffuse, indirect specular, ray-traced shadows, ambient occlusion and stochastic direct
# lighting. Task 9.3. Above raytracing/ only because neither depends on the other; gi/ depends on
# both, which is the point — per-signal denoisers are how a renderer acquires four filters that
# ghost differently.
add_subdirectory(denoise)

# CyberGI: the GI scene, the surface and radiance caches, the distance field, the screen, software
# and hardware tracing tiers with their sample confidence, the resolve, reflections on the same
# infrastructure, the probes, the bake and the GI budget. Tasks 9.1, 9.2 and 9.5. Last, because it
# consumes raytracing/ as one tier and denoise/ as its reconstruction.
add_subdirectory(gi)

# CyberGI on the device (issue #35): the field and the surface cards uploaded, and the card
# lighting in compute. Straight after gi/ and graph/, the two modules it depends on.
add_subdirectory(gi_gpu)

# A world of placed meshes as the GI holds it (issue #35): what the editor's viewport and a packaged
# game both light their frame from.
add_subdirectory(gi_world)

# The GI's scene content streamed with world cells (issue #35): a `world::CellEventQueue` consumer
# that ingests and evicts a cell's cards, fields, emitters and volumes a budget a tick. It links
# cy::world, which src/CMakeLists.txt reads after rendering/; the layer check defers to the end.
add_subdirectory(gi_streaming)

# CyberTemporal: ONE temporal framework — jitter, derived motion vectors, history, invalidation and
# reprojection — consumed by everything stochastic rather than reimplemented per effect. Task 8.3.
# Before post/ because the post chain's antialiasing and upscaling stages are two of its consumers.
add_subdirectory(temporal)

# CyberSky's Seed: a participating atmosphere in physical units, the celestial model and its
# declared time domain, and the sky as a LIGHT — spherical-harmonic irradiance, the three-colour
# gradient `rendering-global-illumination` consumes, and the sky view table a frame samples instead
# of ray marching. M7 task 10.4. It names nothing in gi/, which is what lets "sufficient for GI's
# sky term" be a measurement in its own suite rather than a claim.
add_subdirectory(sky)
# Optional device cloud renderer; CyberSky itself remains usable headless.
add_subdirectory(sky_gpu)

# THE COMPOSITION POINT WHERE THE ATMOSPHERE BECOMES ILLUMINATION. M11.c tasks 2.1–2.4, and the
# whole of [dependency cycle 2](docs/roadmap/dependencies.md): the physical atmosphere landed at M10
# and GI was to reach Complete there, and the seam was never joined — nothing in this tree
# constructed a `gi::SkyTerm` from an atmosphere. EXACTLY ONE LIBRARY DEPENDS ON cy::rendering-gi
# AND cy::rendering-sky AT ONCE AND IT IS THIS ONE, which is why it is a third module rather than an
# edge added to either: sky/ says in capitals that it does not depend on gi/, and gi/ runs headless
# on two dependencies. Read after both, because it composes them.
add_subdirectory(sky_illumination)

# The renderer's one budget arbiter, the subsystem controllers it allocates to, the four named
# renderer profiles and the rendering configuration asset. M7 tasks 10.1 and 10.2, and the module
# that takes `rendering-architecture` to Complete: six paged or stochastic systems arrived in this
# milestone and each of them can spend an unbounded amount of a frame. It depends on none of them —
# a subsystem declares a priced ladder and reports its own cost — which is what lets the control law
# be certified over 71 load magnitudes instead of over one screenshot.
add_subdirectory(arbiter)

# The post-process chain in its defined order: AO, subsurface, fog, reflections, the temporal stage,
# exposure, depth of field, motion blur, bloom, tonemap, grading, the display-space effects and the
# output encoding. Task 8.4. Last, because it consumes temporal/ and is the end of the frame.
add_subdirectory(post)

# GROUND-TRUTH AMBIENT OCCLUSION ON THE DEVICE. `rendering-post-processing`'s first stage: the
# horizon search over the prepass depth and normals, filtered by the shared denoiser's cascade into a
# target the forward pass samples. It names the forward frame's stage-declaration seam, the post
# chain's settings and the denoiser's configuration, so it is read after all three.
add_subdirectory(occlusion)

# SCREEN-SPACE CONTACT SHADOWS. `virtual-shadows`' "Contact and traced refinement": a short trace
# toward the directional light through the prepass depth, into a target the forward pass reads as an
# addition to the shadow map's visibility. It names the forward frame's stage-declaration seam as
# occlusion/ does, so it is read after forward/.
add_subdirectory(contact_shadows)

# VOLUMETRIC FOG AND LIGHT SHAFTS. `rendering-post-processing`'s "Volumetric fog": a froxel volume
# filled with a height fog and authored volumes, lit by the sun through the shadow map, integrated
# front to back into a texture the forward pass applies to every surface. It names the forward
# frame's stage-declaration seam and the post chain's froxel arithmetic, so it is read after both.
add_subdirectory(fog)
# MOTION BLUR. `rendering-post-processing`'s "Motion blur": a tile reduction of the prepass
# velocity, the neighbourhood's dominant direction and a depth-aware gather, after the temporal
# resolve and before bloom. It names the forward frame's stage-declaration seam and the post chain's
# shutter arithmetic, so it is read after forward/ and post/.
add_subdirectory(motion_blur)
# TEMPORAL UPSCALING. `rendering-post-processing`'s "Temporal upscaling": the scene rendered at a
# reduced internal extent and reconstructed to the output from its jittered samples, its motion
# vectors and a history kept at the output extent, declared at the frame's temporal stage. It names
# the forward frame's stage-declaration seam and the temporal framework, so it is read after both.
add_subdirectory(upscale)

# THE FRAME ITSELF, ASSEMBLED. M8.b task 11.2, and the answer to M7's closing gate: eight modules in
# this directory were linked by nothing but their own test binaries and nothing in the tree built a
# frame out of them. This one does — it is the only module here that consumes another module's
# OUTPUT rather than its interface, which is why it is last and why it has to exist at all.
#
# It depends on every one of the eight and calls each of them, so it must be read after all of them.
add_subdirectory(assembly)

# THE LAYER ABOVE THE FRAME. M8.c task 1b.1, and the wall M8.b's closing gate named: `FrameAssembly`
# hands each pass's record callback to its caller and every caller in the tree supplied none, so the
# engine had a frame that nothing drew into. This module is the pipeline state, the bindings and the
# callbacks — the first place in the tree where a pipeline the engine created is bound to a pass the
# engine declared. Last, because it consumes assembly/ and everything assembly/ consumes.
add_subdirectory(pipeline)

# The first consumer of that layer, and the proof of it: a particle renderer that reaches the frame
# through `PassExtension` rather than through a second frame of its own. M8.c task 1b.4.
add_subdirectory(particles)

# IRRADIANCE VOLUMES IN THE FRAME. `gi::IrradianceVolume`'s probes as a texture the forward pass
# samples in place of the flat ambient. It joins cy::rendering-gi and cy::rendering-pipeline, so it
# is read after both.
add_subdirectory(light_probes)

# DECALS IN THE FRAME. `rendering-lighting-and-shadows`' projected box decals as a table the forward
# pass reads, ranked and clustered by the assembly beside the lights, applied to the surface before
# it is lit. It joins cy::rendering-lighting and cy::rendering-pipeline, so it is read after both.
add_subdirectory(decals)

# A GROUND OF MANY LAYERS. `terrain`'s bounded layers as a surface function: the table
# `cy/layered_surface.slang` reads and the processor's reference for it. No device, no pipeline and
# nothing of cy::terrain, so a cook links it as easily as a renderer does.
add_subdirectory(layered_surface)

# AND ITS DEVICE HALF: the opaque pass's variant, the layer table's set and the ground's place a
# frame slot. It draws through the pipeline layer, so it is read after pipeline/.
add_subdirectory(layered_ground)

# PLANTS IN THE FRAME. A cut-out, two-sided surface the wind moves and light comes through, as
# pipelines a draw selects through the recorder: no pass of its own, and nothing a frame without
# plants pays for. It draws through the pipeline layer, so it is read after pipeline/.
add_subdirectory(foliage_surface)

# AN IMPORTED MODEL'S SURFACE, for what the frame's own shaders do not draw: cut out by its alpha,
# seen from both sides, or with textures that do not repeat. Pipelines a draw selects, as plants are.
add_subdirectory(model_surface)

# EXPOSURE AND COLOUR GRADING ON THE DEVICE. `rendering-post-processing`'s steps 6, 10, 11 and 12:
# the luminance histogram and its adaptation as compute dispatches, and the graded resolve — exposure,
# the tone curve and one lookup into a baked grading table — as the frame's post-process callback.
# It names the forward frame's resources and the post chain's arithmetic; its device suite renders
# pipeline/'s scene, so it is read after pipeline/.
add_subdirectory(grading)

# DEPTH OF FIELD ON THE DEVICE. `rendering-post-processing`'s step 7: the physical circle of confusion
# the post chain derives, gathered as separate near and far fields at half resolution and composited
# before bloom, through the forward frame's stage seam. Its device suite renders pipeline/'s scene, so
# it is read after pipeline/.
add_subdirectory(depth_of_field)

# SELECTION OUTLINES AND UNIT HIGHLIGHTS. The engine's half of `editor-viewport-and-gizmos`' "selection
# outlines, highlight rendering, and overlays": a mask of what a game marked and an edge pass over the
# tonemapped colour, declared through the forward frame's stage seam. It draws through the pipeline
# layer's recorder, so it is read after pipeline/.
add_subdirectory(selection)

# THE ARROW FROM A BONE MATRIX TO A MOVED VERTEX. M8.d. Before this module the engine could describe
# a skin, bound it, store its blend shapes and publish its pose, and could not move one vertex:
# there was no skinning shader in the tree and no CPU skinning either. It sits beside gpu_culling/ in
# shape — a compute dispatch checked against a layer-2 CPU reference — and is placed after pipeline/
# because its suite draws the vertices it skins through that layer's conventions.
add_subdirectory(skinning)

# THE LIGHTMAP BAKE. `rendering-global-illumination`'s "Lightmap baking" and "UV2 and chart
# packing": shared atlas pages, a triangle tracer behind gi::SceneTracer so gi::PathTracer bakes
# every texel, the denoiser, dilation, seams, the caches' seeds from the same run and the cooked
# payload. Headless like gi/, which it consumes, so it is read after gi/ and denoise/.
add_subdirectory(lightmap_bake)

# LIGHTMAPS IN THE FRAME. The baked atlas as textures the forward pass samples at its ambient term,
# addressed by each draw's `gi_address`. It joins cy::rendering-lightmap-bake and
# cy::rendering-pipeline, so it is read after both — and after light_probes/, whose volume its
# device suite binds beside it.
add_subdirectory(lightmaps)

# FOG OF WAR, DRAWN. One team's visibility — the grid cy::gameplay-fog keeps in the fixed step, read
# and never written — as a texture faded in time and smoothed at its edges, applied to every
# surface on linear HDR after the temporal resolve through the forward frame's stage seam, and the
# same field as the minimap's overlay. Its device suite renders pipeline/'s scene, so it is read
# after pipeline/.
add_subdirectory(fog_of_war)

# THE TOPOGRAPHIC MINIMAP. The ground baked from above — colours, hillshade, contours, water and
# roads — with fog_of_war's field over it and icons on top, on the host. It reads fog_of_war's
# sampler, so it is read after it.
add_subdirectory(minimap)

# MANY LIGHTS AND AREA LIGHTS ON THE DEVICE. The device half of cy::rendering-lighting: the LTC
# table as a texture of the frame's set 0, the clustered light lists assigned by a compute stage at
# `FramePassKind::ClusterAssignment`, and the stochastic many-light path at
# `FramePassKind::ManyLights` — reservoirs with temporal and spatial reuse, traced visibility and
# the engine's denoiser transcribed. It joins cy::rendering-lighting, cy::rendering-denoise and
# cy::rendering-pipeline, and its device suite renders pipeline/'s scene, so it is read after them.
add_subdirectory(lights_gpu)

# THE FIRST-PERSON WEAPON VIEW. `camera-system`'s "one camera, several views": the arms and the
# weapon through their own field of view and near plane, drawn into the world's frame with a depth
# squeezed against the eye so they never clip into a wall. It joins cy::rendering-assembly and
# cy::rendering-pipeline, and its device suite renders pipeline/'s scene, so it is read after them.
add_subdirectory(viewmodel)
