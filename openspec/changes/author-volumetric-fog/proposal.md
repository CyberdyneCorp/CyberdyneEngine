## Why

The engine marches volumetric fog on the device, and only its samples can use it: they fill `FogPass` in code. A
designer cannot put haze or a bank of mist in a world, and no packaged game made in the editor can have one.

## What Changes

- Two components, `VolumetricFog` (one to a world: visibility, base and falloff height, colour, anisotropy, distance,
  quality, on or off) and `FogVolume` (a box, sphere, cylinder or cone of fog placed, turned and sized by its
  `Transform`).
- The renderer that the viewport, Play and packaged games share reads them every frame and hands the frame its fog
  stage. A world without them, or with the fog off, draws the frame it always drew, byte for byte.
- Fog volumes can be turned, and sixteen of them fit a frame instead of eight. The nearest in view are taken.
- The fog is drawn over the sky as well as over surfaces, so a hazy horizon is one colour.
- Quality tiers, low to ultra, for the volume's resolution and sub-steps.
- `scene.create-fog` and `scene.create-fog-volume` in the editor, over MCP and in the Create menu, undoable; the
  volumes' outlines in the viewport.
- A light haze on `samples/12-rts`'s map.

## Impact

- Affected capability: rendering-post-processing.
- Affected code: `src/rendering/fog`, the authored frame of `samples/05b-editor-window/runtime`, the editor's scene
  commands, `samples/12-rts`.
- No ABI change, and no change to `cy/frame.slang` or to any stored material shader.
- Not in this change: point and spot lights in the fog, temporal reprojection, bounced light. The authored ocean and
  particles are drawn without it.
