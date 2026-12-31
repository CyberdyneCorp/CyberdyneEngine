## Why

Trees, grass and mist in a world made in the editor all follow one constant, a light breeze. The clouds have winds of their own and the
ocean another. An author can make no storm, no still morning, and nothing that agrees with the rest.

## What Changes

- A world can carry a `Wind`: `direction_degrees`, `speed_mps`, `gustiness` and `enabled`. It is created from the Create menu, by
  `scene.create-wind` and over MCP, is edited in the inspector with its ranges, and is undone and saved like any object.
- Painted trees and grass, mist, clouds, the ocean, and material graphs with a wind input follow it, in the viewport, in Play and in
  packaged games. At a speed of 0 nothing moves.
- A new wind comes up over a few seconds. What was carried by the old one goes on from where it is, and the sea that was goes down as
  the new one rises.
- A game changes the weather by showing one `Wind` and hiding another.
- A world without one draws the same bytes as before.

## Impact

- Affected capability: weather-and-wind.
- Affected code: `samples/05b-editor-window/runtime` (`authored_wind`, `sea_change`, the authored frame, the ocean preview, painted
  plants, fog, the wind field preview) and the editor's scene commands.
- No ABI change, no shader change, no change to `src/`.
- An `Ocean`'s own wind counts only in a world without a `Wind`.
- Not in this change: particles, whose effects have no wind input in an authored world, and a wind that differs from place to place.
