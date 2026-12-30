## Why

The engine has ambient occlusion, contact shadows, decals, colour grading, upscaling, depth of field and motion blur. Only
samples written by hand draw with them: nothing that an author can set in the editor turns one on.

## What Changes

- A world can carry an `AmbientOcclusion` (`radius`, `strength`) and a `ContactShadows` (`length`, `strength`), each with
  `enabled`. They are created from the Create menu, by `scene.create-ambient-occlusion` and `scene.create-contact-shadows` and
  over MCP, edited in the inspector with a range and an explanation, undone and saved like any object.
- A world can carry `Decal` objects: a texture of the project, or a plain patch, painted on the terrain and the meshes inside the
  object's box. They are created by `scene.create-decal`, moved, turned and sized with the gizmo, and take an image dropped on
  them (`asset.assign`). A playing game places more with the interface it already had, in the looks of the world's own.
- A world can carry `ColourGrading`: warmth, tint, contrast, saturation, lift, gamma, gain and a look file, and two effects the
  engine did not have, a vignette and film grain.
- A world can carry `Upscaling`: the scene is drawn smaller and the picture rebuilt from several frames. A packaged world's player can
  choose the scale and the sharpness too.
- A `Camera` of the world can have a `DepthOfField` (`focus_distance`, `blur`) and a `MotionBlur` (`amount`, `camera`). They are
  drawn in the Game view, in Play and in packaged games, never in the view the world is edited in.
- A near thing thinner than its own blur is no longer sharp in the middle of it, and the Metal modules of both effects read their
  textures and constants from where the backend binds them.
- The viewport, Play and packaged games draw with them through one library, `samples/effects`. A world without them, or with them
  off, draws the same bytes as before.
- A contact shadow can be weaker than the light it takes and can fade out with the distance from the camera. A caller that asks
  for neither has the trace it had. It can also spare a leaf that is lit from behind, which stood in its own light.
- A decal's texture can be a picture and not only a mask.
- Finding the lights and decals of each cluster on the processor takes a small part of the time it took, with the same result.
- The packaged game's tool takes `--cost` and `--moving`: how long its frames take, and a picture taken in motion.

## Impact

- Affected capabilities: rendering-post-processing, rendering-lighting-and-shadows.
- Affected code: `samples/effects` (new), `src/game_backend/play`, `src/rendering/decals`, `src/rendering/forward`, `cy.decal` and
  `cy.frame`, hooks in `samples/05b-editor-window/runtime/authored_frame`, `src/rendering/assembly`
  (`set_ambient_occlusion`, `set_contact_shadows`, `set_depth_of_field`, `set_motion_blur`), `src/rendering/contact_shadows`,
  `src/rendering/depth_of_field`, `src/rendering/motion_blur`, the editor's scene commands and inspector.
- No ABI change. The shaders that changed are among the sources a package is stamped with, so a world has to be packaged again.
