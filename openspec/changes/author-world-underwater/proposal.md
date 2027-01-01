## Why

A camera that goes under the ocean of a world made in the editor sees the surface's upper side from below and no water about it. In a lake
or a river it sees nothing at all. The sample's dive (`add-underwater-view`) is one fixture for that sample.

## What Changes

- A camera in an ocean, a lake or a river sees the light and the colour that the water takes, the caustics on what is sunk, and the surface
  from below: a mirror but for a window with the world above it.
- Half in, the picture has one line where the surface crosses the glass.
- Particles lose their colour with the water before them. Fog stays above the water; exposure and bloom work on what is seen.
- An `Ocean` says so with `underwater_view`, which a new one has on. Lakes and rivers always have it.
- A world whose ocean does not say so, and any camera out of the water, draws the same bytes as before.

## Impact

- Affected capability: water.
- Affected code: `samples/05b-editor-window/runtime` (`under_water`, `under_water_pass`, `water_passes`, hooks in the authored frame and the
  ocean's preview), `samples/10-world/shaders/water_under.slang`, the editor's `scene.create-ocean`.
- No ABI change, no change to `src/`.
- Not in this change: shafts of light, bubbles, drops on the glass, muffled sound, other see-through models in the water.
