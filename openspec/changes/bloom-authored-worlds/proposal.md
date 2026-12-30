## Why

A lamp, a flame or a polished edge in a world made in the editor is a flat white shape, however bright it is. The engine has a
bloom chain, and nothing an author can set turns it on.

## What Changes

- A world can carry a `Bloom`: `intensity`, `threshold_stops`, `scatter` and `enabled`. It is created from the Create menu, by
  `scene.create-bloom` and over MCP, is edited in the inspector, and is undone and saved like any object.
- The viewport, Play and packaged games draw with it, by the engine's own chain at the engine's own place in the frame. A
  world without one, or with one that is off, draws the same bytes as before.
- The threshold is in stops above the picture's white, so it follows a manual and an automatic exposure.
- The glow has a history of its own along the motion vectors, so that it does not pulse as a small light covers a texel more or a
  texel less. Only a caller that asks the renderer for one has it.
- The inspector shows a field's range and explains it, and `scene.set-field` refuses a number outside it. `Bloom`'s fields are the
  first with one.
- Fixed: one infinite texel in the scene's colour turned the whole picture into no number when bloom was on.

## Impact

- Affected capability: rendering-post-processing.
- Affected code: `samples/05b-editor-window/runtime` (`authored_bloom`, the authored frame, `authored_exposure`), `src/rendering/forward`
  (`bloom_chain`), `src/rendering/pipeline` (`bloom_renderer`, `cy/bloom.slang`), `src/rendering/assembly` (`set_bloom`), the editor's
  scene commands and inspector.
- No ABI change and no change of a stored material shader. `cy/bloom.slang` is one of the sources a package is stamped with, so
  a world has to be packaged again with this engine, as after any change of a shader.
- Not in this change: lens dirt and the anamorphic streak for authored worlds; ranges for the fields of other components.
