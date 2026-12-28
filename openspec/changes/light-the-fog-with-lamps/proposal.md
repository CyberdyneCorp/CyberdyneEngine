## Why

Volumetric fog is lit by the sun and the sky only. A street lamp or a torch in a misty world lights the ground and leaves
the air dark, and the light shaft that "Volumetric fog" asks for, a shadowed spot light's, cannot be drawn.

## What Changes

- Point, spot and emitter lights scatter in the fog, each froxel taking those of its cluster in the frame's own lists.
- The engine draws spot shadow maps on the device, for the first time: an atlas of eight tiles for the eight casting spots
  in the picture that matter most. The fog reads them, so what stands in a spot's cone cuts a gap in it.
- The authored frame does both for a world that has fog and lamps: the viewport, Play and packaged games. A world without
  fog declares no new pass.
- A second world in `samples/17-authored-world`, dusk under lamps, which `smoke.packaged_world` holds to its script.

## Impact

- Affected capability: rendering-post-processing.
- Affected code: `src/rendering/fog`, `src/rendering/pipeline`, `src/rendering/assembly`, the authored frame of
  `samples/05b-editor-window/runtime`, `samples/17-authored-world/project`.
- No ABI change. No compiled shader of a material changed, but a comment in `cy/light.slang` did, and the digest that stored
  material shaders are checked by covers the text of the sources: a world packaged before this change is refused by a game
  built after it. Package it again.
- Not in this change: spot shadows on surfaces, point light shadows, area lights in the fog, temporal reprojection,
  bounced light.
