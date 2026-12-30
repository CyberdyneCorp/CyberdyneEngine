# `src/rendering/shaders/` — layer 4

The engine's own Slang source: the **shader standard library** and the shaders the frame is built
from.

**Governed by**: `shader-system`, which requires the engine to provide "a shader standard library of
Slang modules: BRDF functions, light evaluation, cluster lookup, shadow sampling, GI sampling,
tonemapping, colour space conversion, packing and encoding helpers, noise, and sampling patterns".

This directory compiles no C++. `cy::shaders` is an INTERFACE target whose build step stages the
tree into `${CMAKE_BINARY_DIR}/shaders/`, so a test, a tool or the sample mounts that directory
through `cy::assets::VirtualFileSystem` and reaches the modules by the same virtual paths a shipped
build will. The compiler that consumes them is `src/backends/shader/` at layer 3 — a SPIR-V header
may not appear above the backends.

## The modules

| Module | What it holds |
|---|---|
| `cy/brdf.slang` | GGX, Smith height-correlated visibility, Schlick Fresnel, Lambert |
| `cy/light.slang` | punctual light evaluation in physical units, camera-relative |
| `cy/cluster.slang` | the cluster grid and its exponential depth slicing |
| `cy/decal.slang` | projected box decals applied to a surface BEFORE it is lit — the angle and distance fades, the authored shapes, the surface-gradient normal tilt — over any `ICyDecalSource`, from the table `decals::pack_decal_table` writes |
| `cy/layered_surface.slang` | a ground of many layers as a surface: at most four at a pixel, height blending, side projection, a tiling break and normals, over any `ICyLayerSource`, from the table `layered::pack_layer_table` writes |
| `cy/shadow.slang` | shadow sampling, with the sample count as a specialization constant, and percentage-closer soft shadows — blocker search, directional penumbra, variable filter — over any `IShadowDepthSource` |
| `cy/material.slang` | the material interface: one method, returning a `Surface` |
| `cy/tonemap.slang` | Reinhard and the ACES filmic approximation, with exposure separated |
| `cy/color.slang` | the exact sRGB transfer function, and Rec. 709 luminance |
| `cy/packing.slang` | octahedral normal encoding, and the unorm inverses Slang does not ship |
| `cy/sampling.slang` | Hammersley, cosine hemisphere, GGX importance sampling, a branchless basis |
| `cy/noise.slang` | integer hashes and value noise — never a `sin`-based hash |
| `cy/globals.slang` | the global parameter block at set 0, binding 0 |
| `cy/view.slang` | the per-view constants at set 1, in camera-relative space |
| `cy/fullscreen.slang` | the full-screen triangle and a tonemapping resolve over it |
| `cy/bloom.slang` | bloom's prefilter (soft knee, Karis average), 13-tap downsample, tent upsample and energy-redistributing composite, and the step that steadies its first level by the last frame's |
| `cy/field.slang` | an environment field, sampled from the buffer layout `cy/environment/gpu.h` fixes, through the GPU scene's bindless table at set 0, binding 3 |
| `cy/terrain_shade.slang` | the four substrate samples a terrain vertex takes, and the colour they produce |
| `cy/cloud_shadow.slang` | the cloud shadow field read as an attenuation of direct sunlight |
| `cy/aerial_perspective.slang` | the atmosphere's aerial perspective table (`sky::pack_aerial_perspective()`'s words) sampled for a surface: transmittance and in-scattering, interpolated in depth from the eye |
| `cy/volumetric_fog.slang` | `fog::FogPass`'s froxel volume read for a surface through any texture source: transmittance and in-scattering, interpolated in depth from the eye, exactly the identity over an empty volume |

**The last three are M11.a's, and they are why `m10:fields-sampled-on-a-device` is closed.** That
criterion measured the number of modules in this directory that sampled an environment field at
ZERO, which is also why `samples/10-world` re-sampled the substrate at 152 000 terrain vertices on
the processor every frame. `cy/field.slang` is written against `sample_field_image()` expression for
expression — the comparison between them is bit-exact and `render.environment_field` runs it on a
device — and the two consumers below it are the shapes the requirement names: a terrain material and
a reader of the sky's cloud shadow. `cy/cloud_shadow.slang` is imported by `samples/10-world`'s
lit fragment path, through the image-bound `cyCloudShadowAtImage` that the bindless
`cyCloudShadowAt` is built on; `render.world_cloud_shadow` runs that shader on a device.

**`cy/aerial_perspective.slang` is `add-aerial-perspective`'s.** It carries no fog colour and no
density: what it reads is `sky::AerialPerspectiveTable`, integrated on the processor from the same
atmosphere and tables as the sky, and `sky::AerialPerspectiveTable::sample_at()` is the same
sampler on the processor. `samples/10-world`'s lit fragment path imports it, and
`render.world_aerial_perspective` compares what that path draws with `sample_at()` texel for texel.

**`cy/volumetric_fog.slang` is `add-volumetric-fog`'s.** The same shape as the aerial perspective
sampler — the fog's froxel geometry is that table's — over a texture rather than a buffer, and
written against `ICyFogVolumeSource` so each consumer supplies its own texel fetch: `cy/frame.slang`
through a slot of the global table, `samples/12-beauty` through a binding of its own. Its
interpolation is `a + (b - a) t` rather than the intrinsic, so an empty volume returns a surface's
radiance bit for bit; `render.volumetric_fog` requires that frame byte-identical to the frame with
fog off, and `fog_at` in `src/rendering/fog/` is the same lookup on the processor.

**Every module here is compiled by something.** `smoke.material_slang`'s last case compiles
`cy.field`, `cy.terrain_shade` and `cy.cloud_shadow` through the engine's own Slang front end against
the staged tree, because a module nothing compiles is a file rather than a shader — which is exactly
what the grep-shaped half of `m10:fields-sampled-on-a-device` would have accepted.

## Three conventions these files keep

**A module, never a textual include.** `shader-system`: shared shader code "SHALL live in a Slang
module imported by each, with no textual preprocessor inclusion". Every file above is a `module` and
every dependency is an `import`.

**Camera-relative, from the first draw** (design.md §3). `cy/view.slang` has no world-to-clip matrix
and `cy/light.slang`'s `Light` has no world-space position. Retrofitting this when world partition
puts real content at real distances means revisiting every shader and every transform path that
assumed world space.

**Reversed-Z is a number.** The depth buffer is `[0,1]`, cleared to 0, compared `GreaterEqual`.
`cy/fullscreen.slang` writes 1 for a pass that must survive the test, and `cy/shadow.slang` compares
in the same direction. Neither is a comment about the convention; both are the convention.

## The material interface

A material implements one method and returns a `Surface`. It cannot see a light, a cluster, a shadow
atlas or a render target, so the engine keeps control of the light loop and the pass structure —
which is what lets the pipeline change without every material changing with it. `IMaterial` is a
Slang *interface* rather than a preprocessor hook, so two materials become two specialisations of
one shading function rather than two textual copies of it.

M7's material compiler generates a `struct` implementing that interface and hands it to
`cy::shader::SourceRegistry::add_generated()`. That is the extension point, and it is deliberately
this small.
