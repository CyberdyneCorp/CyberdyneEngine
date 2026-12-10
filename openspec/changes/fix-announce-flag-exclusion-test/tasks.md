# Tasks

## 1. Diagnose

- [x] 1.1 Read the failing logs: nightly 48237702211 (#170) and #171's `editor linux` job
  148332530277. Both fail at `announce.rs:420`, which asserts that each side once proceeded
  unopposed.
- [x] 1.2 Show that the old case does not test exclusion. With the flags relaxed to
  release/acquire it passed 20 of 20 runs.

## 2. Fix

- [x] 2.1 `runtime_may_write` and `editor_may_read` on `AnnouncementPage`, called by the publisher
  and the session.
- [x] 2.2 The exclusion property over all 20 interleavings of the two sides' steps, with
  deterministic liveness in the sequential schedules and on different slots.
- [x] 2.3 The same property between two threads started together at a spin barrier, with each flag
  held until both sides have looked.

## 3. Prove it

- [x] 3.1 Each mutation that breaks exclusion turns a case red (`evidence/mutations.txt`).
- [x] 3.2 200 runs each: one after another, eight at a time, and with both threads pinned to one
  core. No failure.
- [x] 3.3 `just build-editor-check`, `just quality-specs`, `just quality-docs` and
  `just quality-spelling`.
- [ ] 3.4 The `editor linux` job green in CI.

