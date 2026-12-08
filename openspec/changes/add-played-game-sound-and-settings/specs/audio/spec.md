## ADDED Requirements

### Requirement: Bus volumes change on the audio thread
A bus's volume changed while a device's thread mixes SHALL reach the mix through the command queue
and be applied by the audio thread at the top of a block, never written by the game thread under it.

#### Scenario: A queued bus volume applies at the next block
- **WHEN** the game thread sets a bus's volume through the server
- **THEN** the graph SHALL be unchanged until the audio thread's next block, which SHALL mix at it
