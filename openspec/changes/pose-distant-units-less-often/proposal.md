## Why

Every soldier of a battle was posed in every tick, whether he was as tall as the picture, 35 pixels high or hidden by the fog of war.
At 600 units that was over a millisecond of each frame, on the thread that everything else waits for.

## What Changes

- A character that is under 96 pixels tall in the picture is posed in every second tick, under 44 in every fourth and under
  12 in every eighth. Its next pose is worked out ahead, and the picture shows a mix of the last and the next.
- One that the camera comes up to is brought to its exact pose over six ticks. One that a cut shows near is exact at once.
- The units of a crowd are spread over the ticks.
- One that the fog of war hides, or that is absent, is not posed at all until something asks for it. One behind the camera is
  posed as his distance says: his shadow may fall into the picture.
- One that a game gave a tier of its own (`CY_ANIMATION_TIER_SIMPLIFIED`, `CACHED`, `BAKED`) is posed and drawn at that tier's
  rate, or never, as before.
- The poses are worked out on the job workers.
- A game that asks for a joint, and a digest of the poses, are given the exact pose of the tick.
- `--draw-unseen` plays a world without a window and draws every picture on the device, so that a run can be timed and
  photographed while somebody works at the screen. The frame log has the passes' device time.

## Impact

- Affected capability: animation-and-skinning.
- Affected code: `src/animation/system`, `src/game_backend/animation` (`distant_poses`), the callers in
  `samples/05b-editor-window/runtime` and `samples/17-authored-world`, `samples/play`.
- The simulation, root motion, events, saves and replays do not change: only what a picture is skinned from does.
- A world without characters, or with near ones only, draws the bytes it drew. No ABI change.
