## Why

A world made in the editor can have one ocean at one height. It can have no mountain lake, no pond, no pool in a courtyard, and nothing
wet above the sea.

## What Changes

- A world can carry any number of `Lake` objects, each an ellipse or a box of water at its own height, turned and sized by its transform.
  They are made from the Create menu (Lake, Pool), by `scene.create-lake` and over MCP, edited in the inspector with ranges, and undone and
  saved like any object. The viewport outlines them.
- They are drawn with the ocean's water shading: colour by depth, the bed seen through, caustics, the sun's glitter and a foam edge where
  the ground meets the water. Their ripples are the world's wind's, and there are none in still air.
- What they reflect is traced through the picture, so a lake shows the mountain above it at any height.
- They stand with an ocean, in the volumetric fog, in the viewport, in Play and in packaged games.
- A world without one draws the same bytes as before.

## Impact

- Affected capability: water.
- Affected code: `samples/05b-editor-window/runtime` (`authored_lakes`, `water_body`, `water_bodies`, hooks in the authored frame),
  `samples/10-world/shaders` (`water.slang` split into what it shares, `water_body.slang`), the editor's scene commands.
- `water.slang` compiles to the same SPIR-V as before the split.
- No ABI change, no change to `src/`.
- Not in this change: buoyancy and navigation. An authored world's ocean has neither, and a lake is the same.
