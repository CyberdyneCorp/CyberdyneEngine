# Sharpen terrain ground

## Why

Seen from near, the ground was soft: a layer's texture was 512 texels over 2.5 to 4 m, so a texel was 5 to
8 mm wide. Seen at a slant it was softer than its texture. The RTS map asked for anisotropic filtering, but
on its texture table, whose sampler the frame replaces with its own, so it never had any; the editor did
not ask. And a texture's features recurred in lines, plainest on the rock.

## What Changes

- A layer's colour and normal are 1024 texels. Colour is kept as BC7, normals as BC5, and roughness,
  occlusion and height as a 512-texel BC7. A device that does not sample those formats gets RGBA8.
- The RTS map's package holds the blocks. The editor compresses a layer's images when it first draws them.
- A cooked layer texture is the same bytes whatever compiler or C library cooked it.
- `PipelineSetup::material_anisotropy` sets the frame's material sampler. Ground at the High tier asks for
  eight samples.
- The repeat is broken by cells of a triangle lattice, each reading the texture at its own offset and turn,
  in place of patches at their own offset.
- A test holds that the editor's viewport is darker than its panel because of its light alone.

## Impact

- Specs: `terrain`.
- Code: `src/rendering/layered_surface`, `layered_ground`, `pipeline`; `tools/import` (a block decoder, and
  encoding on the job system); `samples/13-rts-api`; `samples/05b-editor-window/runtime`;
  `content/terrain/textures`.
- The layer table is version 2 and the map package version 2. An older package is refused and re-cooked by
  the build.
- Not changed: the simulation, the baked ground, and any frame that does not set the new option.
