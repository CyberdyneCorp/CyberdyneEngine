# Tasks

## 1. Order the frames on the device

- [x] 1.1 Add `ExecuteOptions::wait_previous_submissions` and `CompileOptions::follows_previous_submissions`; add tests for the wait and for the first barriers' source stage
- [x] 1.2 Let `FrameAssembly::execute` pass the caller's `ExecuteOptions`

## 2. Copy or stage what the host writes and reads

- [x] 2.1 Add `HostWrites` and use it in the GI scene, surface cache and radiance cache; add tests
- [x] 2.2 Ring the GI's result readbacks and submissions by `frames_ahead`
- [x] 2.3 Give `SkinnedScene` a pose copy and a descriptor set per frame slot; add a test
- [x] 2.4 Add `FrameTimestamps` and use it for the GI's and the fog's timings; add a test
- [x] 2.5 Refuse the hardware tier with a host running ahead

## 3. Schedule around what is in flight

- [x] 3.1 Add `frames_ahead` to the gather and shading backends, and rank work in flight last; add tests

## 4. Overlap the RTS

- [x] 4.1 Keep two frames in flight in `MapRenderer`, waiting only for the frame before last
- [x] 4.2 Keep an acquire semaphore per frame in flight in the window

## 5. Close

- [x] 5.1 Prove each regression test red against the defect it guards (`evidence/falsification.txt`)
- [x] 5.2 Record before and after timings and the image comparison (`evidence/frame-times.txt`)
- [x] 5.3 Update the sample, GI and skinning documentation
