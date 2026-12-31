# `src/rendering/gi_world/` — a world of placed meshes as the GI holds it

`cy::rendering-gi-world`, layer 4. Issue #35.

`IlluminationWorld` takes an `IlluminationScene` (meshes, materials, objects, lights, volumes, settings)
and keeps a `gi::IlluminationSystem` in step with it. A change of geometry builds the system again.
Everything else is applied in place, through the calls that a game makes.

A world that runs is followed (`follow`): what comes, goes and moves is added, removed and moved, what the
game tuned stays, and the system is built again only when the world has outgrown the reach of its light.

| Who | What it adds |
|---|---|
| `editor::IlluminationPreview` (`src/editor_backend/`) | the debug views, the pick and the report |
| a packaged game (`samples/17-authored-world/`) | nothing: the world is lit as the viewport lights it |

It links neither the editor nor a device. The device half is `gi_gpu/`.

`integration.editor_backend_illumination` tests it through the preview, and
`integration.editor_window_illumination` through the reader of `.cyworld` files that both use
(`samples/05b-editor-window/runtime/authored_gi_world.h`).
