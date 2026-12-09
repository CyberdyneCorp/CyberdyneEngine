# Tasks

## 1. Find the cost

- [x] 1.1 `--frame-log` on the play host: a CSV row a frame, with the phases and the game's own
  scopes. The third-person host reports its systems, the GI's stages and the field's scroll
  (bricks solved, placements sampled). The renderer reports placement, assembly, recording, device
  wait, release and the GI's device time.
- [x] 1.2 Correlate the slow frames. Every frame over 20 ms was the game's update, specifically
  the GI host's field stage, on a frame where the field solved 256 or 512 bricks. The draw, the
  device wait, the present, Swift, the stages and audio were flat on those frames.
- [x] 1.3 Count the work: 22 000 to 25 000 placement samplings per scroll, about 44 of 53
  placements a brick. The far-placement cull never stopped, because `largest` was folded with
  `max` from 1e6.

## 2. Fix

- [x] 2.1 The cull: far placements nearest first from a heap, stopping on the brick's current
  largest sample or when everything left is past the sparsity threshold.
- [x] 2.2 The scroll gathers every level's bricks, solves them in one `parallel_for` on the field's
  job system (`set_job_system`), and stores them level by level in the window's order.
- [x] 2.3 The third-person game passes its process's job system (the hero rig's, now four workers).

## 3. Tests that fail without the fix

- [x] 3.1 `render_gi_pipeline`: a scroll across one brick of a scattered courtyard samples at most
  three placements a brick. It fails under the old cull (9152 samplings for 256 bricks).
- [x] 3.2 `render_gi_pipeline`: the same route with and without a job system gives equal reports,
  journals, slots and distances.
- [x] 3.3 `smoke.third_person_play`: the 99th percentile and the worst frame's work, and the device
  wait's, are under 16.7 ms. It fails under the old cull.
- [x] 3.4 `unit.play_host`: the frame log's CSV and `--frame-log`.
- [x] 3.5 Mutations, each seen red and restored (`evidence/falsification.txt`).

## 4. Records

- [x] 4.1 Before and after distributions on the RTX 5060 (`evidence/frame-times.txt`).
- [x] 4.2 The TPS README, the third-person guide, the play host README and guide, and the GI README.
