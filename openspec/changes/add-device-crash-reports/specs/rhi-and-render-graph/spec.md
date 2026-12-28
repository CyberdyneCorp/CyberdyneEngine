## ADDED Requirements

### Requirement: Device loss is bounded and terminal
A lost graphics device SHALL NOT hold the program that was using it.

- A wait on the device with no limit of its own SHALL end when the device has made no progress for a
  stated time. That SHALL be treated as a device loss, and the time SHALL be configurable.
- After a loss, every submission, wait, acquire and present SHALL fail at once with an error that
  says the device was lost.
- One loss SHALL write one crash artefact, whichever call saw it first.
- The markers that name the running pass SHALL stay valid with several frames on the device and
  several queues. A marker that cannot be read SHALL be reported as unreadable, never as a state.
- A loss SHALL be producible on a healthy device, at the API and without harming it, and the artefact
  of such a loss SHALL say that it was simulated.

#### Scenario: A hung device does not hang the game
- **WHEN** the device stops making progress during a frame
- **THEN** the wait SHALL end with the device-lost error and a crash artefact SHALL be written

#### Scenario: The first caller to see the loss reports it
- **WHEN** a submission fails with the device lost, and a wait and a present follow it
- **THEN** one artefact SHALL be written, and the later calls SHALL fail without waiting

#### Scenario: Two frames on the device
- **WHEN** the device is lost while a second frame is recorded and submitted
- **THEN** the artefact SHALL name the pass that was running in the older frame, and SHALL list the
  newer frame's passes as not begun
