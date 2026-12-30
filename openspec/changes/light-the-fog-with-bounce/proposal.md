## Why

The fog's march can take its indirect light from the radiance cache, and no frame the engine assembles gives it any. In a
world with Global Illumination a red wall reddens the floor and not the fog before it, and the fog in a dark room glows
with the sky's light, which its walls keep out of everything else there.

## What Changes

- A grid of the radiance cache's light over what the world's GI holds, kept from frame to frame, takes the place of the
  flat ambient light in the fog wherever the GI lights the frame's surfaces.
- A packaged game lights its frame with the world's GI. Until now only the editor did: a packaged world with the "Global
  Illumination" node was drawn without it, surfaces and all.
- The part of the editor's GI preview that turns a world into a `gi::IlluminationSystem` moves to a module of its own,
  `cy::rendering-gi-world`, for the game to link.
- A grid that comes or goes ends the fog's history. One that changes does not.

## Impact

- Affected capabilities: rendering-post-processing.
- Affected code: `src/rendering/gi`, `src/rendering/gi_world` (new), `src/rendering/fog`, `src/editor_backend`,
  `samples/05b-editor-window/runtime`, `samples/17-authored-world`.
- A world without the node, or in a mode that lights no surface as it runs, draws the bytes it drew. No world this
  repository ships has the node.
- A packaged world with the node is drawn otherwise than before: as the viewport draws it. It pays for the GI.
- No ABI change, no shader change, and no change to a stored material shader.
