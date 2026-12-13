## 1. Preserve audio-thread ownership

- [x] 1.1 Exchange preallocated mix snapshots while protecting the callback's slot.
- [x] 1.2 Initialize audio-thread playback state from the Play command.
- [x] 1.3 Publish playback position without sharing realtime playback state.

## 2. Verify

- [x] 2.1 Add a deterministic snapshot-ownership check and a threaded null-backend mixer case.
- [ ] 2.2 Verify RTS API and first-person through the scheduled ThreadSanitizer configuration.
