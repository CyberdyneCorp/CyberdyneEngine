# Fix the third-person game's 25-35 ms frames

## Why

Played at 1920x1080 without v-sync on the RTX 5060, `samples/14-third-person` averaged 7.7 to
11.6 ms of work a frame against the 16.7 ms budget. Its 99th percentile was 25 to 35 ms: a few
frames in two hundred. `smoke.third_person_play` held only the mean, so it passed, and nobody had
traced the cause.

A per-frame log of the play host's phases and the game's own scopes found the cause. Every slow
frame was the game's frame, not the draw or the present. Each one was a frame where the hero crossed
a GI brick boundary and the distance field's clipmaps scrolled. The field re-solved the slab of
bricks the scroll uncovered, 256 bricks for each level that moved, and each brick sampled about 44
of the courtyard's 53 placements. That is 22 000 to 25 000 placement samplings and 10 to 25 ms of
the frame's thread.

The far-placement cull in `DistanceField::solve_brick` was meant to stop at the first far placement
that could not lower a sample. It compared each placement's lower bound against `largest`, the
brick's largest sample so far. `largest` started at the empty brick's 1e6, was folded with `max`
after every placement, and so never came down. Every far placement passed the test.

## What Changes

- **The cull works.** A brick samples the placements whose grid its box reaches. It then takes the
  far ones nearest first, from a heap ordered by their lower bound, and stops when a bound is at
  least the brick's largest sample as it now stands, or when the brick and every remaining bound
  are past the sparsity threshold. The values are the same as the exhaustive solve's (the existing
  culled-against-exhaustive oracle in `render_gi_pipeline`), from 1.7 placements a brick instead of
  44.
- **A scroll's bricks are solved on the job system.** `DistanceField::set_job_system` hands the
  field a `jobs::JobSystem`. A scroll gathers every level's missing and stale bricks, solves all of
  them in one `parallel_for`, then retires and stores each level's bricks in order. Each solve reads
  only the placements and writes only its own brick's samples. The pool's frees and takes happen in
  the order a level-by-level scroll makes them. So every brick, its slot, the change journal and the
  report are the ones a serial scroll gives. The third-person game passes its process's job system,
  now four workers, the hero rig's.
- **`ScrollReport::placements_sampled`** counts the placement samplings a scroll made.
- **`--frame-log <file>`** on the play host writes one CSV row a frame: the phases (input, simulate,
  update, draw, present, work, whole) and the game's own scopes (`PlayGame::frame_scopes`). The
  third-person game reports its Swift frame, its stages, the GI host update and its field, probe and
  card stages, the bricks solved and placements sampled, audio, and the renderer's placement,
  assembly, recording, device wait, release and the GI's device time.
- **`smoke.third_person_play` holds the tail.** The timed run holds the 99th percentile and the worst
  frame's work, and the 99th percentile and worst of the device wait read from the run's frame log,
  under 16.7 ms, as well as the mean.

## Impact

- `src/rendering/gi/`: `distance_field.{h,cpp}`; the tests `render_gi_pipeline` (`test_field.cpp`),
  which now link `cy::core-jobs`.
- `samples/play/`: `frame_log.{h,cpp}`, the host, its arguments and `hosted_game.h`, and the test
  `unit.play_host` (`test_play_frame_log.cpp`). `smoke.third_person_play`'s timed case.
- `samples/14-third-person/host/`: the GI host's job system, the frame scopes, and four workers in
  the hero rig.
- `samples/13-rts-api` and `samples/15-first-person` use the same field and get the cull fix. They
  pass no job system and are otherwise unchanged.
- No ABI change. No shader, image or golden changes: every brick's samples are the same.
