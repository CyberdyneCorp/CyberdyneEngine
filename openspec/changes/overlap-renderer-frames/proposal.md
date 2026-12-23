# Overlap the renderer's frames

## Why

`fix-rts-frame-budget` fixed the slow frames of the 200-unit strategy stress and left one cause
open: the renderer could not start a frame until the device had finished the last one. The skinned
poses, the GI's uploads and its result readbacks were each one copy, written in place while the
device might still read them. So about 8.8 ms of device work and 4.5 ms of the renderer's own
preparing, assembling and recording ran one after the other. The whole frame's 99th percentile
stayed over the 16.7 ms budget.

`rhi-and-render-graph` already requires two concurrent frames. The device layer supports them; the
renderer above it did not.

## What Changes

- The render graph can be told that earlier submissions may still be running
  (`ExecuteOptions::wait_previous_submissions`). Every submit then waits on the device, not on the
  host, for them, and every resource's first barrier chains to that wait.
- What the host writes gets a copy per frame slot, or is staged: the GI scene, surface cache and
  radiance cache (`HostWrites`, `GpuGiSceneDescription::frames_ahead`) and the skinned poses
  (`SkinnedScene`).
- What the host reads back gets one too: the GI's results and the features' timestamps
  (`FrameTimestamps`).
- The GI's schedulers know what a frame still on the device is already updating
  (`ProbeGatherBackend::frames_ahead`, `SurfaceShadingBackend::frames_ahead`), and spend the budget
  on something else first.
- The RTS keeps two frames in flight. It waits only for the frame before last.

Every new option defaults to the old behaviour, so a host that waits for each frame is unchanged.

## Impact

- Affected specs: `rhi-and-render-graph`, `rendering-global-illumination`
- Affected code: `src/rendering/graph`, `gi`, `gi_gpu`, `skinning`, `fog_of_war`, `assembly`,
  `samples/13-rts-api/host`
