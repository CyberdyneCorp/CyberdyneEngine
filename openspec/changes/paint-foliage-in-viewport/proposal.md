# Paint foliage in the viewport

## Why

An author can shape a terrain in the editor and paint its ground, but every plant in the project comes
from a demo's own scatter. `foliage` requires the editor to support painting and erasing instances, and
`docs/roadmap/deferrals.toml` records that the editor has only the name of the domain. The parts it
needs now exist: a brush that lies on the ground, four plant species drawn through the forward foliage
path, and grass laid as patches.

## What Changes

- The Terrain panel gains a Foliage mode: a list of the plants the engine ships and grass, with paint and
  erase, density, and slope and height limits. It uses the terrain brush's radius, falloff and ring, in
  the 3D viewport and on the panel's own field.
- One drag is one `foliage.stroke.commit`, one transaction and one undo step. Strokes are document nodes
  under the terrain, so save, reload, duplicate and undo are the document's.
- `cy::foliage` evaluates the strokes: a pure function of the strokes, a recorded seed and the ground.
  The editor sends strokes and receives counts; it never places a plant.
- Plants are placed on the current ground, so sculpting under them moves them, a hole removes them, and
  a slope made too steep for them sheds them.
- The viewport draws the result with the forward foliage path the third-person demo uses, with shadows,
  levels of detail and a light breeze, and grass with `cy::foliage-grass`.
- When a stroke grows nothing, the panel says what refused it: slope, height, or no ground.
- The cooked-plant library and its tool move out of the third-person sample to `samples/plants/`, which
  the sample and the editor's viewport share.

No C ABI entry is added: the strokes travel as the service message `foliage.evaluate`.

## Capabilities

### Modified Capabilities

- `foliage`: painted strokes, their evaluation and their diagnostics.
- `editor-viewport-and-gizmos`: the viewport brush paints foliage, and the viewport draws it.
- `editor-architecture`: strokes are document state with registered commands.

## Impact

- `src/foliage`, `src/editor_backend`, `samples/plants`, `samples/14-third-person`,
  `samples/05b-editor-window/runtime`, and the editor crates `cy-editor-services`, `cy-editor-shell`
  and `cy-editor-mcp`.
- `docs/roadmap/deferrals.toml` keeps the `foliage` deferral for what is still unmet: placement rules,
  exclusion zones and species definition in the editor.
