## Why

One shadow map covers the whole of an authored world, so its texels grow with the world. In the strategy sample's map of
96 metres a texel is 7 centimetres and a soldier's shadow a smudge. Ground of a kilometre would have texels of 70, and
nobody on it a shadow at all, which is why that map ends where the played ground does, with sky behind it. The
specification asks for cascades; the engine has had their arithmetic, and the authored frame has not used it.

## What Changes

- The authored frame gives the sun up to four finer maps about the camera beside the one of the whole world. How fine a
  shadow is depends on how far from the camera it falls, and no longer on how large the world is: 7 mm a texel within 8 metres,
  and twice that for each doubling of the distance.
- That holds in the editor's viewport, in Play and in a packaged game, and for everything that reads the sun's map: terrain,
  objects, skinned meshes, compiled materials, plants, grass and volumetric fog.
- Shadows stand still while the camera moves, turns and goes nearer or farther, and where one map ends the next takes over
  gradually. A zoom by the lens changes the maps' size in steps, and an edge moves by about a texel at each.
- What comes into the picture changes no shadow that was there: the maps are placed by the camera and the world's box.
- What stands outside the picture still casts into it.
- The sun's map is read with a tent of 4 x 4 comparisons at the map's own texels, as a spot's is, in place of nine
  comparisons of one weight.
- A world small enough for one map to be as fine keeps one map, and its memory.
- A packaged game says on leaving how its sun was fitted and what the maps cost: a line `world sun`.

## Impact

- **Package worlds again after this.** `cy/frame.slang` and every material shader compiled from it change; a game built after
  this refuses a world packaged before it, by name. An editor project needs nothing.
- **Pictures change**: shadows near the camera are finer everywhere, and lie closer to what throws them.
- `smoke.gltf_textures` and `smoke.gltf_editor` compare a textured wall with one of plain quads. The textured one's two-sided
  banner throws a shadow on the board 30 cm behind it, which a map of 7 cm a texel did not show. The plain wall's banner has two
  sides now as well.
- Device memory of the sun's maps goes from 32 to 126 MiB in a world that needs cascades.
- Affected capability: rendering-lighting-and-shadows.
- Affected code: `src/rendering/lighting` (the fit), `src/rendering/pipeline` (the atlas and the block), `src/rendering/assembly`
  (which draws a cascade takes), `src/rendering/fog`, `cy/frame.slang` with the foliage's and grass' shaders and every header
  generated from them, `samples/05b-editor-window/runtime`, `samples/17-authored-world`.
- The frame's view block grows from 1360 to 1472 bytes, appended, and the fog's constants by ten vectors. No ABI change.
- Frames that do not use the atlas (samples 09b, 13, 14, 15) say nothing of cascades in their block, and are drawn as before.
- Not in this change: maps kept from frame to frame, a penumbra that widens with distance, cascades for those other samples.
