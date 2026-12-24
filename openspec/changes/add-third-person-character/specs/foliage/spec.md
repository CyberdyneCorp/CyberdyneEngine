# foliage — delta

## ADDED Requirements

### Requirement: A camera down in the grass sees over it
A grass blade beside the eye SHALL be held below the eye's height, and SHALL grow back to its own
height within a few metres, without a step. A blade the eye already sees over SHALL NOT change.

#### Scenario: Orbiting low over a meadow
- **WHEN** a camera forty centimetres up looks across grass as tall
- **THEN** no blade within 75 cm of it SHALL reach its height

### Requirement: Grass can be planned while the device draws
Planning a view's grass SHALL write nothing the device reads, so that a host can plan the next frame
while the last is drawn. The blades SHALL be those of a plan made inside the frame.

#### Scenario: Planned ahead
- **WHEN** a view is planned before its frame begins and uploaded in it
- **THEN** the device SHALL expand the same blades, bit for bit, as when both are done in the frame
