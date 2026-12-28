## Why

An authored world is drawn at one exposure, set for daylight. A lamp that shows at dusk then needs 9 to 36 million candela,
where a real street lamp has a few thousand, and every world after dark has to be authored in numbers of its own.

## What Changes

- A world can carry an `Exposure`: manual, by EV100, or automatic, metered from the picture. It is created from the Create menu,
  by `scene.create-exposure` and over MCP, is edited in the inspector, and is undone and saved like any object.
- The viewport, Play and packaged games draw with it. A world without one, or with one that is off, draws the same bytes as before.
- `sky_stops` darkens the sky's own light, which is a clear noon's whatever the lights are.
- In a world with an exposure and a light, the Editor view's flat fill is off.
- Automatic exposure follows the world's clock, so captures repeat.
- The dusk world of `samples/17-authored-world` has real lamps: 2200 candela in a post, 9000 in the floodlight, at EV 3.7.

## Impact

- Affected capability: rendering-post-processing.
- Affected code: `samples/05b-editor-window/runtime` (`authored_exposure`, the authored frame, the cloud shader),
  `src/rendering/grading` (`adjust_automatic`), `src/rendering/pipeline` (`set_black_background`), the editor's scene commands.
- No ABI change, no new field in the frame's view block, and no stored material shader changes: packaged worlds stay valid.
- Not in this change: exposure by aperture, shutter and ISO; a metering mask; exposure published to materials.
