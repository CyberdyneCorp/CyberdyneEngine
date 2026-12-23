# Design

## Context

Before this change the play host ran each frame strictly in series:

1. the host frame: fixed ticks (the Swift game, the lockstep issuer, then the follower, physics,
   fog), the Swift frame update, and the GI's host half;
2. the renderer: prepare, record, submit, `wait_idle`, then the present pass and `wait_idle`.

With 200 units the frame log showed four separate kinds of slow frame:

- GI spikes at frames 151 and 251, from the beacon;
- order ticks with 200 A* searches, run twice (issuer and follower);
- device-idle reallocations of the transient pool;
- a steady device wait of about 9 ms, during which the CPU did nothing.

## Decisions

**The whole frame is the measure.** A player pays for the host frame and the renderer's frame in
the same 16.7 ms. The stress therefore budgets their sum per frame (`frame_timing.h`), by p99 and
by worst frame, not by mean. The existing renderer-only `frame_ms` was not enough. Presenting,
which waits on the display, is excluded, as `smoke.rts_api_play` always did.

**Overlap, not frames in flight.** Allowing more frames in flight would need per-slot copies of
every resource the frame writes: the output, the skinned poses, the GI and fog state, and the UI
atlas. Instead, the renderer submits and returns. The wait (`settle`) happens at the top of the
next `frame` and before a window acquires an image, so nothing the GPU reads is written while it
runs. Only the host frame overlaps the device. A frame that is read back still waits at once.
Device timestamps are read when the frame settles.

**The host frame waits at the GI.** One part of the host frame does touch device memory: the GI's
update. With the device caches on, it retires the probes and cards the last frame gathered and
writes the next gather into the caches' mirrors, and `gi::ProbeGatherBackend` requires the frame
that ran the previous submission to have completed by then. The host therefore calls a device fence
(`RtsHost::set_device_fence`, which `MapRenderer` sets to `settle`) just before the GI update, and
the GI update moves to the end of the host frame, after the interface's layout, the effects' step
and the sound, which are CPU-only. The fence's wait is timed apart from the host frame and counted
as the renderer's wait, so the whole frame counts it once. The first version of the overlap had no
fence, and `smoke.rts_api_map`'s golden image caught the race (`evidence/falsification.txt`,
Mutation 5).

**The follower runs as a job.** The follower stands in for another machine. The issuer commits the
tick's commands into its log first (`LockstepSession::commit`). The follower receives them, then
the two sessions advance concurrently. They share nothing but that log. The RTS uses the job
system the process already starts (`WorkerRig::workers`).

**Geometric pool growth lives in the executor.** The executor implements it once, through
`transient_reservation`, for every backend. A pool's first reservation is still exactly the plan's
peak, so the existing accounting tests still hold.

**Crowd candidate pruning is exact.** The collision penalty is never negative and the comparison is
strict. A candidate whose deviation alone does not beat the best score can therefore never be
chosen. The stress digest (`e9a1ab840f9e8821`) and the committed battle digest are unchanged.

## Risks / Trade-offs

- The stress check is a timing test on a shared machine. Other processes' CPU or GPU load shows up
  in its tail (see `evidence/frame-times.txt`). Like `smoke.rts_api_play`, it is `RUN_SERIAL`,
  and it skips where there is no display or device, which covers every CI runner.
- The order tick still plans 200 A* paths on the issuer. That is 4 to 8 ms, mostly hidden behind
  the device's wait. Flow fields for group orders (M12 task 1.2) are the structural answer and are
  recorded as a gap.
- **The stress check is not yet green on the RTX 5060.** After the fixes the whole frame's mean is
  about 13 ms, but its p99 (15.8 to 18.9 ms) and its worst frame (20.7 to 23.4 ms) are still over
  16.7 ms (`evidence/frame-times.txt`). The frame log shows why: about 8.8 ms of device work (the
  GI is 4 ms of it) plus 4 to 4.6 ms of the renderer's preparing, assembling and recording, which
  runs while the device is idle because of the single copies listed above. Bursts in which every
  CPU stage takes two to three times as long, from other processes on a shared machine, make the
  tail. The structural answer is frames in flight: a per-slot copy of the poses, the interface's
  atlas staging and the GI's mirrors, with each frame's first submission waiting on the previous
  frame's timeline on the device. That is a renderer-wide change and is left for its own change;
  the check stays as it is and holds the budget until then.
  **Done since** in `overlap-renderer-frames`, which holds the 99th percentile to the budget.
