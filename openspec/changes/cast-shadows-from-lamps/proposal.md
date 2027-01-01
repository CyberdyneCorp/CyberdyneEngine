## Why

A point light shines through every wall, table and person there is. The engine has shadow maps for the sun and for eight
spot lights and none for the light that a torch, a lamp or a lantern is, so a room or a village at night is lit as if
nothing stood in it.

## What Changes

- Point lamps cast shadows, up to 32 at once: objects, terrain, plants, skinned characters and imported models, on every
  surface that receives a shadow and in the beams of the volumetric fog.
- A lamp keeps its map for as long as it casts. With more lamps than maps the ones that matter most in the picture have
  them, and a shadow that goes or comes fades.
- A map that nothing has moved in is kept and not drawn again, a spot's too in a world that has shadowed lamps.
- A point lamp casts when `casts_shadow` is on AND it has a size, `source_width`: its diameter in metres. Every world made
  before this has `casts_shadow` on every point light and a size on none, so it draws the bytes it drew. A lamp added from
  the editor's menus has a size and casts, one a script adds has the `size` it asks `scene.create-light` for, and
  `scene.set-light-size` gives an older one its size.
- A world may have 256 lights. With more than 16 its frame was refused, "more lights than the ring was sized for", and
  nothing was drawn.
- A casting lamp that a frame has no map for is named on the error output, once, as a spot is.

## Impact

- **Package worlds again after this.** `cy/frame.slang` changes, and with it every material shader compiled from it; a
  game refuses the older package by name, as after `shadow-surfaces-from-spots`.
- Affected capability: rendering-lighting-and-shadows.
- Affected code: `src/rendering/pipeline` (`lamp_shadows`), `src/rendering/assembly`, `src/rendering/fog`,
  `cy/frame.slang` and the headers generated from it, the authored frame of `samples/05b-editor-window/runtime`, the
  editor's light fields.
- The frame's view block grows from 1472 to 2000 bytes, appended. No ABI change.
- Device memory only in a world with a shadowed lamp: 67 MB for up to 4 lamps, 134 MB up to 12, 201 MB up to 32.
- Not in this change: a penumbra from the lamp's size (`soften-shadows-with-distance`), lamps of area kinds.
