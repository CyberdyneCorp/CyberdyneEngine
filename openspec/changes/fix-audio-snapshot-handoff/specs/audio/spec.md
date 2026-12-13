## MODIFIED Requirements

### Requirement: Thread-safe state handoff
Gameplay and audio threads SHALL exchange state without locks in the mixer: commands SHALL be
enqueued to a lock-free queue consumed at the start of each callback. Voice mix state SHALL be
published as coherent snapshots in preallocated storage. The callback SHALL retain the acquired
snapshot throughout the callback, and updates SHALL NOT overwrite it while it can be read.
A new voice's prepared parameters SHALL travel through the command handoff, and playback state
SHALL be initialized and mutated only by the callback.

Stopping or destroying a voice SHALL apply a short **fade-out** rather than cutting, and memory
SHALL be reclaimed on the main thread after the audio thread has released it.

#### Scenario: Stop during a callback
- **WHEN** gameplay stops a sound while it is being mixed
- **THEN** the mixer SHALL fade it out over the remainder of the block and mark it for
  reclamation, avoiding a click

#### Scenario: No allocation in the callback
- **WHEN** a new voice starts
- **THEN** its resources SHALL have been prepared on the game thread, with the callback only
  activating a pre-allocated slot

#### Scenario: Gameplay publishes repeatedly during one callback
- **WHEN** gameplay publishes multiple updates while the callback holds a mix snapshot
- **THEN** the held snapshot SHALL remain unchanged, and the next callback SHALL be able to
  acquire the latest completed update without waiting for gameplay
