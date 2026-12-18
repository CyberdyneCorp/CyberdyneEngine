# Tasks

## 1. Reproduce and measure

- [x] 1.1 Add `--play --stress`, which enlists 200 blue and 60 red, and `play/stress.input`, which selects the whole army and orders it three times
- [x] 1.2 Add per-frame host and renderer timing (`--frame-log`, `frame_timing.h`) and the whole-frame p99 and worst-frame summary
- [x] 1.3 Add `smoke.rts_api_stress` and prove it red on the code before the fixes (`evidence/frame-times.txt`)

## 2. Fix the causes

- [x] 2.1 Make a GI `MaterialChanged` invalidation leave the distance field; add a regression test and prove it red (`evidence/falsification.txt`)
- [x] 2.2 Grow the render graph's transient pool geometrically; add a regression test and prove it red
- [x] 2.3 Overlap the RTS host frame with the device (`MapRenderer::settle`), with no validation errors under the validation layer
- [x] 2.4 Run the lockstep follower beside the issuer (`LockstepSession::commit`, `LockstepAdapter::run_follower_on`); add an agreement test and prove it red under a late-receive mutation
- [x] 2.5 Prune dominated crowd candidates and cache the lattice directions, with the stress and battle digests unchanged
- [x] 2.6 Fence the host frame before the GI update (`RtsHost::set_device_fence`), which writes the device caches the frame before reads; prove the race red with `smoke.rts_api_map`'s golden image

## 3. Close

- [x] 3.1 Record before and after timings (`evidence/frame-times.txt`) and update the sample README
- [x] 3.2 Record what still keeps the stress check red (the renderer's CPU work cannot overlap the device without frames in flight) as a gap in `design.md`
