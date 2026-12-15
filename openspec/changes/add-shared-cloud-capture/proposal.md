## Why

The world demo's visible GPU dome and the CPU field casting shadows reconstruct different clouds.
Establish a capture reference before tuning a real-time GPU pass against Unreal Engine 5.

## What Changes

- Add an opt-in world capture that reuses CyberSky's CPU density and lighting march at the camera.
- Keep the default GPU path and simulation unchanged; compare both images and gameplay digests.
- Define, but do not claim, the desktop GPU visual acceptance gate.

## Impact

- Affected specification: atmosphere-sky-and-clouds.
- Affected code: world sample capture and smoke check. No imported Unreal source or assets.
