## Why

The engine has ambient occlusion, contact shadows, decals, colour grading, upscaling, depth of field and motion blur. Only
samples written by hand draw with them: nothing that an author can set in the editor turns one on.

## What Changes

- A world can carry an `AmbientOcclusion` (`radius`, `strength`) and a `ContactShadows` (`length`, `strength`), each with
  `enabled`. They are created from the Create menu, by `scene.create-ambient-occlusion` and `scene.create-contact-shadows` and
  over MCP, edited in the inspector with a range and an explanation, undone and saved like any object.
- The viewport, Play and packaged games draw with them through one library, `samples/effects`. A world without them, or with them
  off, draws the same bytes as before.
- A contact shadow can be weaker than the light it takes and can fade out with the distance from the camera. A caller that asks
  for neither has the trace it had. It can also spare a leaf that is lit from behind, which stood in its own light.
- The packaged game's tool takes `--cost` and `--moving`: how long its frames take, and a picture taken in motion.

## Impact

- Affected capabilities: rendering-post-processing, rendering-lighting-and-shadows.
- Affected code: `samples/effects` (new), hooks in `samples/05b-editor-window/runtime/authored_frame`, `src/rendering/assembly`
  (`set_ambient_occlusion`, `set_contact_shadows`), `src/rendering/contact_shadows`, the editor's scene commands and inspector.
- No ABI change. The shaders that changed are among the sources a package is stamped with, so a world has to be packaged again.
