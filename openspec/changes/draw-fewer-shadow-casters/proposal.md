## Why

A battle spends more on the sun's shadow maps than on anything but the picture itself: 0.64 ms of the device at 240 units
and 1.18 ms at 600. Most of that work is seen by nobody. Every caster was drawn into the map of the whole world, though what
is near the camera reads a finer map; a soldier 60 metres away was drawn with all of his 4000 triangles into a map where he is
fifteen texels tall; and every map was drawn twice over, once as a depth and once as a colour that held the same number.

## What Changes

- **Maps are depth alone.** The shadow maps of an authored world, sun, spots and lamps, are one sampled depth texture each.
  An opaque caster has no fragment stage; only what is cut out by a texture has one. The maps take half the memory.
- **A caster is left out of a map that nobody reads its shadow from.** Where every place its shadow can reach is so near that it
  reads a finer map, or so far that it reads a coarser one, the map does not need it. The picture is the same, byte for byte.
- **A caster whose shadow would be smaller than a texel or than a pixel is left out.** A lamp's and a spot's map leave out what
  is smaller than their own texel.
- **A mesh throws a small shadow with fewer triangles.** Each mesh of 256 triangles or more gets up to five coarser lists of
  its own triangles when it is loaded. A map is drawn with the coarsest that is off by no more than a texel of it, half a
  texel for a lamp's. Nothing is authored or baked, and a skinned mesh is posed once for all.

## Impact

- Affected capability: rendering-lighting-and-shadows.
- Affected code: `src/rendering/culling` (`ShadowCullView`), `src/rendering/assembly` (`sun_world_casts`),
  `src/rendering/pipeline` (`coarse_casters`, `sun_shadows`, `spot_shadows`, `lamp_shadows`, `frame_pipelines`),
  `samples/05b-editor-window/runtime/authored_frame`.
- `cy/fullscreen.slang` loses the entry point that emptied a tile's colour. Packaged worlds have to be packaged again.
- A frame that does not ask is what it was: `PipelineSetup::shadow_depth_only` and the new fields of `ShadowCullView` are off.
- What changes in a picture: shadows under a texel or a pixel are gone, and an edge thrown by a coarser mesh may be off by up
  to a texel of its map. The scenes of `smoke.editor_sun_shadows` have no pixel that differs by more than 24 levels of 255.
