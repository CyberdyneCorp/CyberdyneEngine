# Update only the terrain tiles an edit changed

## Why

Every move of a terrain brush evaluated the whole terrain, sent all of it to the editor, and uploaded
all of it to the viewport. A 1024 m terrain is 256 tiles and 11.5 MB, and one dab reaches one to four of
those tiles. Sculpting at 1024 m updated three times a second and took over half a second to show.

## What Changes

- `cy::terrain` gives each tile an evaluation key: a hash of what that tile reads and nothing else.
  `update_region()` evaluates the tiles whose key changed. `evaluate_region()` is the same code starting
  from nothing, and the two give the same bytes.
- `terrain.evaluate` gains request format 4, which names the generation the caller holds, and reply
  format 2, which carries the tiles that changed since. Formats 1 to 3 are read and answered as before.
- The editor writes those tiles over the evaluation it holds and redraws only their part of the panel's
  picture.
- The hosted viewport copies the changed tiles into the buffers it draws from, and keeps those buffers in
  device memory where the device offers it.
- Fixed on the way: a brush's spacing was a fraction of the terrain. At 1024 m an 8 m brush left a dab
  every 10 m, a row of dimples. It is now a fraction of the brush's radius.

## Impact

- Specs: `terrain`, `editor-viewport-and-gizmos`.
- Code: `src/terrain`, `src/editor_backend`, `editor/crates` (core, interface, services, shell),
  `samples/05b-editor-window/runtime`.
- Not changed: what a stack evaluates to, how strokes are recorded, and how terrain is shaded.
