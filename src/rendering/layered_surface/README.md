# `src/rendering/layered_surface/` — layer 4

A ground of many layers, at most four at a pixel: the table `cy/layered_surface.slang` reads a
region's layers from, and the processor's evaluation of the same function.

**Governed by**: `terrain` — "Terrain material layers" (the conventional tiled path it prescribes
where virtual texturing is unavailable) and "Material frequency separation".
OpenSpec change `add-layered-terrain-material`.

**Nothing draws with it yet.** The shader, the reference and the RTS map's cooked layers are here;
the pipeline variant, the uploads and the tiers are section 4 of that change's `tasks.md`.

## What the surface function does

| Step | What it buys |
|---|---|
| The layer map, read with point fetches and blended per layer | two texels may hold one layer in different channels |
| The four strongest layers, less the fifth's weight | a region's layer count costs a pixel nothing, and the set changes without a line |
| One or two projections, from the normal | a cliff's texture runs up the cliff; flat ground pays for one |
| The tiling break: patches of ground read the texture at their own offset | no lattice of repeats, for one tap on most of the ground |
| Height blending: `weight * 2^(sharpness * height)` | stones stand through grass, with no threshold to alias |
| Surface-gradient normals | relief on any plane, on a surface with no tangents |
| Macro and meso noise on the colour | variation past the texture's repeat |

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

Two `Rgba8Unorm` textures a layer, with mips: sRGB colour with a linear height in alpha, and linear
normal x and y, roughness, occlusion. The normal's x and y are minus the height's slope along u and
along v. The layer map is two more, unfiltered: four layer indices, and their weights.

A texture slot must depend on the loop over the region's layers and never on the pixel's: Slang's
Metal target refuses a non-uniform index.

## Tests

- `unit.rendering_layered_surface` — the table word for word and the regions it refuses; twelve
  layers sampling no more than four; no step where the set of four changes or a normal turns; a layer
  blended whole across channels; height deciding; walls textured up the wall; the repeat broken, and
  kept where a layer asks; the normal's direction on each plane.
- `render.layered_surface` — the shader on a Vulkan device against the reference, 4096 points at every
  tier's features, to 0.0001. Its SPIR-V is committed; `tests/shaders/layer_probe.slang` says how it
  is made.
- `smoke.material_slang` compiles the module wherever there is a Slang front end.
- `integration.rts_map` packs the RTS map's cooked layers and evaluates its ground with this module.
