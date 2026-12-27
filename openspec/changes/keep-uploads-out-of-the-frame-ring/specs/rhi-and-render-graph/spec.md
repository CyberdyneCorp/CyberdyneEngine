## ADDED Requirements

### Requirement: Work between frames leaves the frame ring to the host
A module that has the device do work between two of the host's frames — copy a table in, build an
acceleration structure — SHALL submit it without beginning a device frame. The host's frame n SHALL run
in slot n modulo `frames_in_flight` whatever was submitted between its frames, and a resource retired in
one of its frames SHALL be freed when `frames_in_flight` more of the host's frames have begun, not
sooner.

#### Scenario: A table uploaded between frames
- **WHEN** a module uploads a table between two of the host's frames
- **THEN** the device SHALL have taken a submission for it and begun no frame, and the host's next frame
  SHALL run in the slot after its last

#### Scenario: Retirements keep their age
- **WHEN** a host's frame retires a resource and work is submitted before its next frame
- **THEN** the resource SHALL be freed at the same one of the host's frames as without that work
