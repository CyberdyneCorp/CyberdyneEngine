## Decisions

Each voice stores three snapshots: an audio reader's slot, a game writer's working slot
and an exchanged middle slot. A single lock-free 32-bit atomic carries the middle index
and ready bit. Publishing replaces any unread update; only the reader can release its
current slot, at the next callback. An acquire/release exchange orders payload writes
and reader accesses in both directions without a spin, lock or callback-length copy.
The callback keeps its index even when it renders several internal blocks.

The Play command delivers prepared startup parameters to the callback. The audio thread
initializes playback, owns its own generation, and ignores snapshots from older voices
in a recycled slot. Gameplay can read the last rendered position through an atomic
snapshot instead of reading callback-only playback state.

The extra preallocated mix snapshot per voice is the memory cost of a bounded handoff.
An atomic published index alone provides visibility, not lifetime protection.
