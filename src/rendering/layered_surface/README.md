# `src/rendering/layered_surface/` — layer 4

A ground of many layers, at most four at a pixel: the table `cy/layered_surface.slang` reads a
region's layers from, and the processor's evaluation of the same function.

**Governed by**: `terrain` — "Terrain material layers" (the conventional tiled path it prescribes
where virtual texturing is unavailable) and "Material frequency separation".
OpenSpec change `add-layered-terrain-material`.

**What draws with it**: [`../layered_ground/`](../layered_ground/README.md), the pipeline variant, set
3 and the tiers, which the RTS map and the editor's viewport both use.

## What the surface function does

| Step | What it buys |
|---|---|
| The layer map, read with point fetches and blended per layer | two texels may hold one layer in different channels |
| The four strongest layers, less the fifth's weight | a region's layer count costs a pixel nothing, and the set changes without a line |
| One or two projections, from the normal | a cliff's texture runs up the cliff; flat ground pays for one |
| The tiling break: cells of a triangle lattice, each reading the texture at its own offset and turn | no feature of a texture recurs in a line, for one tap on most of the ground |
| Height blending: `weight * 2^(sharpness * height)` | stones stand through grass, with no threshold to alias |
| Surface-gradient normals | relief on any plane, on a surface with no tangents |
| Macro and meso noise on the colour | variation past the texture's repeat |
| The wet shore: darker, smoother ground up to an uneven edge above `SurfaceReceiver::water` | no hard line between ground and water; one comparison for ground away from it |
| The shallows (`ShoreLook::shallows_metres`): ground just under opaque water turns into its colour | the same from below, for water drawn as an opaque surface that far lower. Zero under water that refracts |
| A mesh that stands on the ground (`meet_ground`): its foot turns into the ground's colour, roughness and facing | no hard line where a rock meets the terrain; no texture is read above the band |

The ground's heights for that last step ride in the table, after its layers (`GroundHeights`): 16 bits each, so
33 KB for the RTS map's 129 x 129. A table without them meets nothing.

It returns a surface and never sees a light. It is named for what it shades and links nothing of
`cy::terrain`, which forbids a terrain-specific renderer.

## What is here

| File | What it owns |
|---|---|
| `include/cy/rendering/layered_surface/layered_surface.h` | the region, its layers, the table, and the reference |
| `src/layer_table.cpp` | the table's words, and the regions it refuses |
| `src/layered_surface.cpp` | the shader's arithmetic, in the shader's order |
| `src/image_textures.cpp` | a texture unit's part on the processor: wrapping, trilinear, isotropic |

**Change the shader and the reference together.** `render.layered_surface` runs both over the same
bytes and fails when they part.

## Textures

Three textures a layer, with mips, laid out for block compression:

| Texture | Holds | Blocks | Without them |
|---|---|---|---|
| colour | base colour | BC7, sRGB | `Rgba8Srgb` |
| normal | x and y: minus the height's slope along u and along v | BC5 | `Rgba8Unorm` |
| data | roughness, occlusion, height | BC7 | `Rgba8Unorm` |

They may differ in size: each covers the repeat once. The layer map is two more, unfiltered and never
compressed: four layer indices, and their weights.

A cell's edge is `tiling_break_repeats` of the layer's own repeat, and neighbours mix over a band by
weight and height. A turned cell turns its normals back, so relief stays lit from the sun's side. A
layer that keeps its pattern is read where it lies.

A texture slot must depend on the loop over the region's layers and never on the pixel's: Slang's
Metal target refuses a non-uniform index.

## Tests

- `unit.rendering_layered_surface` — the table word for word and the regions it refuses; twelve
  layers sampling no more than four; no step where the set of four changes or a normal turns; a layer
  blended whole across channels; height deciding; walls textured up the wall; the repeat broken, and
  kept where a layer asks; no edge where two cells meet, and a turned cell's normals its own; the normal's direction on each plane.
- `render.layered_surface` — the shader on a Vulkan device against the reference, 4096 points at every
  tier's features, to 0.0001. Its SPIR-V is committed; `tests/shaders/layer_probe.slang` says how it
  is made.
- `smoke.material_slang` compiles the module wherever there is a Slang front end.
- `integration.rts_map` packs the RTS map's cooked layers and evaluates its ground with this module.
