# Shade terrain from textured layers

## Why

`terrain` requires a bounded set of layers a texel, frequency separation, and — where virtual
texturing is unavailable — conventional tiled textures. What draws a terrain today is one baked
albedo: the RTS map's is 2048 texels over 128 m, 6.25 cm a texel, with no normal map, one roughness
for the whole ground and no detail nearer than a texel. Layers painted in the editor do not reach
the viewport at all. `virtual-texturing` is deferred to M14, so the tiled path is the one a terrain
can have now, and nothing implements it.

## What changes

- `cy/layered_surface.slang`, a new standard-library module: a region's layer map reduced to at most
  four layers a pixel, height-weighted blending, projection from the side on steep ground, a tiling
  break, tangent normals on any plane, and macro and meso variation. It returns a surface; the frame
  lights it. It is a surface function and not a terrain renderer.
- `cy::rendering-layered-surface` (`src/rendering/layered_surface/`), a new module: the table the
  shader reads, and the processor's evaluation of the same function, which the device is checked
  against and a cook or a test can call.
- The RTS map's cook writes the ground's layers beside the baked albedo: a layer map and two
  textures a layer. The baked path, its bytes and the picture are unchanged.
- `.cymap` gains `surface <layer> <normal> <data>`, and the cook reports where content blends more
  than four layers.

- The RTS map's ground is drawn with it (`src/rendering/layered_ground/`), at a tier
  chosen by `--ground`, with the baked albedo as the fallback. `high` is the default.
- The editor's viewport draws the edited terrain's painted layers with the same module.

Left for later: textures for the layers that have none (4.9).

## Impact

- Specs: `terrain` (five added requirements).
- Code: `src/rendering/layered_surface/`, `src/rendering/layered_ground/`,
  `samples/05b-editor-window/runtime/terrain_ground.*`, `src/rendering/shaders/cy/layered_surface.slang`,
  `samples/13-rts-api/map/`, `content/rts/frontier.cymap`.
- The cooked map grows from 7.2 to 12.8 MB, and loading it reads 17.5 MB more.
