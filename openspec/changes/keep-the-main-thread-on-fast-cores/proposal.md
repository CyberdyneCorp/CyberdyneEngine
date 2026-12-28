# Proposal

## Why

A processor with fast and slow cores (Intel's since the twelfth generation, Apple's, most phones')
moves a game's main thread between them. On an i9-12900K samples/12-rts runs a few frames in a
hundred with every stage of the processor's work two to three times slower, and misses 16.7 ms in 25
to 41 frames of 1 250 at 1080p. Kept on the fast cores by hand (`taskset`), in 0 to 2.
`samples/13-rts-api`'s stress test has the same slow frames. Placing the thread was named there as
the platform layer's next step.

## What Changes

- The engine reads which processors are the fast ones, from what the operating system says of them.
- A game that draws keeps its main thread on them: all of them, never one. On Linux by the thread's
  affinity, on Windows by CPU sets, on macOS by quality of service.
- Every other thread keeps the whole machine, although a thread inherits its maker's affinity on
  Linux.
- Nothing is changed where there is one kind of core, where the machine does not say, or where the
  process was restricted already.
- `--any-core`, `fast_cores` in a packaged game's settings, and `"fast_cores": false` in
  `project.json` turn it off. One line of the run's report says what was done.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `core-platform-abstraction`: the main thread's placement, and what it does to the other threads.

## Impact

`src/core/platform` (reading and choosing, pure), `platform/host` (one file per system),
`samples/play` and `samples/13-rts-api` (the two loops that play a game), `tools/ship` (the setting
and one manifest line). The engine's ABI does not change.
