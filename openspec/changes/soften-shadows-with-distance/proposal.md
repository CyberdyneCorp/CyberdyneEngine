## Why

Every shadow the engine draws has the same narrow edge, whether what throws it touches the ground or hangs ten metres over
it. In the open the edge of a shadow is the first thing that says how far away its caster is and how large the light.

## What Changes

- A light that has a size, `source_width`, throws shadows that are sharp where they begin and the softer the farther they
  fall. A point or a spot light's size is in metres across. A sun's is in degrees across the sky; the real one's is 0.5.
- The edge is worked out from the map without noise: a still picture is the same picture in every frame, with temporal
  smoothing and without it, and an edge stands still while the camera moves.
- A sun or a spot without a size draws the bytes it drew. No world made before this has one.
- `scene.set-light-size` and the Inspector's "Light size" take a sun too. The editor's menus give a
  new one 0.5 degrees. `scene.create-light` gives the `size` it is asked for, and none when not asked, so a script that
  adds lights makes the world it made.
- Shadowed point lamps, which have a size to cast at all, get their soft edges with it.

## Impact

- **Package worlds again after this**, as after `cast-shadows-from-lamps`: `cy/frame.slang` changes.
- Affected capability: rendering-lighting-and-shadows.
- Affected code: `cy/frame.slang` and the headers generated from it, `cy/shadow_blocks.slang`, `src/rendering/pipeline`
  (`soft_shadows.h`, `shadow_blocks`), `src/rendering/lighting/cascades`, a hook after the shadow pass in
  `src/rendering/forward`, the authored frame, the editor's light size.
- The frame's view block grows from 2000 to 2032 bytes, appended. No ABI change.
- Two slots of the texture table that nothing else has in the frame are taken in a world with such lights.
- A graphics pipeline of the RHI can have a second program with other constants. Every program that lights a surface is made
  with and without the code for lights with a size, and a world without one draws at the cost it had.
