## Why

A world made in the editor can have a lake on a hill and an ocean at its foot, and no water between them.

## What Changes

- A world can carry any number of `River` objects, each a line of points with a level, a width, a depth and a speed.
- They are drawn in the viewport on the ground with the terrain panel's Rivers tool: drag, insert, extend and remove points, lay them on the
  ground, fill to depth. They are also made from the Create menu, by `scene.create-river` and over MCP. Each edit is one step to undo.
- `terrain.river.carve` cuts the bed out of the terrain with its lower brush.
- The water runs along the line, faster where it is narrow, shallow or steep, white in rapids and along the banks. It never runs uphill, and
  it joins a lake or the ocean without an edge.
- Lakes and rivers take the sun's shadows.
- A world without one draws the same bytes as before.

## Impact

- Affected capability: water.
- Affected code: `samples/05b-editor-window/runtime` (`authored_rivers`, `water_body`, `water_bodies`, one hook in the authored frame),
  `samples/10-world/shaders/water_body.slang`, the editor's scene commands and terrain panel.
- `cy::water`'s `RiverNetwork` is used as it is. No ABI change, no change to `src/`.
- Not in this change: buoyancy, navigation, forks and waterfalls.
