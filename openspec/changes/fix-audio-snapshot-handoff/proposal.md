# Keep audio mix snapshots immutable while the callback reads

## Why

The Linux ThreadSanitizer nightly found the game thread overwriting voice-mix state while
the callback was reading it, and initializing playback while the callback checked for
stopped slots. Both the RTS API and first-person integration tests failed. Alternating
published indices does not protect the retained snapshot across two gameplay updates.

## What Changes

- Retain a coherent, preallocated mix snapshot throughout the callback.
- Carry prepared Play parameters through the SPSC queue; only the callback writes playback state.
- Keep the callback free of locks, waits, retries, and allocations.
- Stop the device before the sample hosts release clip samples or stream rings the mixer borrows;
  the third-person host freed its stream rings while a device thread was still mixing them.

## Impact

- Affected specs: audio.
- Affected code: the audio server, command payload, mixer tests, and the first-person,
  third-person and RTS hosts' shutdown order.
