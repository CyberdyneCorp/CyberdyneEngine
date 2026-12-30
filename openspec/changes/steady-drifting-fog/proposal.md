## Why

The fog's volume is rebuilt from nothing every frame, with one sample at fixed depths in each part of a froxel. A lamp's
cone is narrower than a froxel near its tip, so the tip is drawn in steps as wide as a column and hangs at a height
that depends on the quality. A dark foggy sky shows every step of the eight-bit picture as a line. And every fog is even,
where real mist gathers in banks that the wind moves.

## What Changes

- The march keeps a history through `temporal-rendering`'s framework: one jittered sample a froxel and frame, joined to the
  mean of the frames before it, reprojected with the camera, and ended where the light or the medium changed. It lives on
  while the camera turns and a lamp moves, which end the anti-aliasing's.
- The frame's resolve can dither its eight-bit output. A frame with fog asks for it; no other does. The
  resolve of a metered exposure can too.
- `VolumetricFog` and `FogVolume` get `noise_strength`, `noise_scale_metres` and `noise_speed`. The strength is zero until
  set. The world's wind, the one that moves its grass and plants, carries the banks.
- `scene.create-fog` on a fog from an older world gives it those three fields.
- The dusk world of `samples/17-authored-world` is a drifting mist.

## Impact

- Affected capabilities: rendering-post-processing, temporal-rendering.
- Affected code: `src/rendering/fog`, `src/rendering/temporal`, `src/rendering/grading`, `cy/fullscreen.slang`, `cy/tonemap.slang`, the authored frame of
  `samples/05b-editor-window/runtime`, `editor/crates/cy-editor-services`.
- A world without fog draws the bytes it drew. A world with fog does not: its fog is smoother and its output is dithered.
- No ABI change, and no change to `cy/frame.slang` or to any stored material shader.
- Not in this change: bounced light in the fog.
