## Why

The engine draws shadow maps for spot lights, and only the volumetric fog reads them. Under a floodlight over a slatted roof
the fog falls in shafts and the ground below is lit as if there were no roof; without fog the maps are not drawn at all.
The specification asks for spot shadows on surfaces.

## What Changes

- The forward pass takes less of a spot light by what its map says, on every surface it lights: the ground, terrain, plants,
  grass, objects, skinned meshes and compiled materials.
- The authored frame draws the maps whenever a casting spot is in the picture, with fog or without: the viewport, Play and
  packaged games. A world without a casting spot draws the same bytes as before and gains no pass.
- The maps hold the faces the lamp lights and no longer the ones turned from it, so a shadow begins where the object stands.
- A casting spot that a frame has no map for is named on the error output, once.

## Impact

- **Package worlds again after this.** `cy/frame.slang` and every material shader compiled from it change. A game built
  after this refuses a world that was packaged before it, by name: `its stored shaders were compiled from other shader
  sources than this game's; package the world again`. A package already shipped carries its own game and is not affected;
  an editor project stores no shader and needs nothing. A world without a compiled material stores none either and still
  loads.
- **Worlds with a casting spot look different**, which is the point: what stood in the light and let it through now does not.
- A world's materials have 122 texture slots where it has a casting spot. The most that a world of this repository uses is
  28.
- Affected capability: rendering-lighting-and-shadows.
- Affected code: `cy/frame.slang` and the headers generated from it, `src/rendering/pipeline`, the authored frame of
  `samples/05b-editor-window/runtime`, `samples/17-authored-world`.
- The frame's view block grows from 832 to 1360 bytes, appended. No ABI change.
- On Metal, many lights, light assignment, particles, strips and selection read their lights, cluster elements or cluster
  grid with 16-byte vectors where the CPU writes 12, and strips and selection the rest of the view block with them. Their
  embed steps pack them now. `just quality-shader-headers` compares every Metal view block with the SPIR-V's offsets.
- Not in this change: point light shadows, tiles of several sizes, maps kept from frame to frame, hardware comparison, a
  penumbra that widens with distance.
