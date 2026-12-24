# Design

## Context

The RHI has always had two frame slots. `begin_frame` waits for the frame that last used the slot.
Everything above it assumed the last frame had finished. `fix-rts-frame-budget` moved the wait
later, to the GI's update, which let the simulation overlap the device but not the renderer.

## Decisions

**Order the device's frames on the device.** The histories, the frame's output, the skinning
output and the transient heap stay one copy each. A second copy of every image would double the
frame's memory to gain device-side overlap that a single graphics queue cannot use. Instead each
submit waits on the timeline values reached before the graph's first submit. The host doesn't
wait.

**A first barrier must chain to that wait.** A resource's first use had a source stage of `None`:
nothing in the graph came before it. A barrier with no source stage does not chain to a semaphore
wait, so its layout transition may run before the wait is over. That is the hazard
`import_swapchain_texture` already handles for the presentation engine. A graph that follows other
submissions therefore starts every resource with a prior read at every stage. This adds an
execution dependency and no memory one, because the semaphore already makes the earlier writes
visible.

**Stage what the host writes into the GI.** The caches' buffers are large and change a little each
frame, so a copy per slot would mean tracking what each copy lacks for twenty-five buffers.
`HostWrites` keeps one shadow instead. It notes the ranges written, merges them, and copies them
in a pass before the first one that reads them. With `frames_ahead` zero there is no shadow and no
pass: the pointer the host writes is the mapped buffer, as before.

**Copy the poses per slot.** The pose buffer is small and most of it changes every frame, so each
slot has its own. A slot remembers the range published since it was last used, not only the last
upload's.

**Retire what has completed.** With the host one frame ahead, the update for frame N+1 retires
frame N-1. The RTS waits for that frame just before the update. `begin_frame` would have waited
for the same frame moments later, so the wait costs nothing more.

**Rank work in flight last, and do not skip it.** By age and error alone, a probe submitted last
frame would be chosen again, and half the budget would repeat work. Skipping it outright would
halve the update rate of a scene smaller than its budget. It ranks last, so it is chosen again
only when nothing else is waiting. The device blends into the probe in place, so gathering it
again is correct.

**An acquire semaphore per frame in flight.** A window may reuse one only after the present pass
that waited on it has run.

## Risks / Trade-offs

- **One more frame of latency** between a probe's gather and the host seeing its result, and
  between input and the picture when the device is the bottleneck. The GI's change is at most 4/255
  on any pixel of the RTS's four battle stills (`evidence/frame-times.txt`).
- **The hardware tier is refused** with a host running ahead: `DeviceStructures` writes its vertex
  pool and instance table in place. The RTS declares no geometry to it, so it loses nothing.
- **Only the RTS overlaps its frames.** The first-person and third-person games still wait for
  each frame; they hold their budgets. Moving them over is a small change now, because the pieces
  they share are ready.
  The third-person game has since put its step beside the device, with one frame on the device rather
  than two (`add-third-person-character`, "The game runs beside the device").
- **The stress check's worst frame depends on where the scheduler puts the game's thread.** On the
  i9-12900K the 99th percentile now holds the budget in every run. The worst frame holds it when
  the process is kept on the performance cores. Left to the scheduler, one or a few frames in a
  thousand run with every host stage two to three times slower and reach 17 to 23 ms, with the
  device wait near zero. The answer is for the engine to place its main thread, which is a
  platform-layer change and is left for its own. The check is unchanged.
