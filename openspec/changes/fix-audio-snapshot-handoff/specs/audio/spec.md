## MODIFIED Requirements

### Requirement: Thread-safe state handoff
Gameplay and audio threads SHALL exchange state without locks in the mixer. The mixer SHALL
consume a lock-free command queue at the start of each callback. It SHALL hold
a coherent preallocated mix snapshot that gameplay cannot overwrite until the callback releases it.
Only the callback SHALL initialize or modify playback state, using parameters carried by the Play
command. Stopping or destroying a voice SHALL use a short fade-out. The main thread SHALL reclaim
memory only after the callback releases it, and a host SHALL stop the audio device before it
frees memory the mixer borrows.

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

#### Scenario: Host shutdown while a device thread is mixing
- **WHEN** a host shuts down while a device thread is pulling the mix, with clips or streams that
  borrow the host's memory still playing
- **THEN** the host SHALL stop and join the device before releasing that memory, so no callback
  reads freed samples or rings
