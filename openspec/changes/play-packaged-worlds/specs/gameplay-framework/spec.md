# gameplay-framework Spec Delta

## ADDED Requirements

### Requirement: One runtime plays an authored world
The editor's Play mode and a packaged game SHALL run an authored world's behaviours, bodies, ground, input
and camera with the same code. Within a tick, input SHALL be resolved, then the solver stepped, then
contacts delivered, then behaviours updated in file order, then characters moved.

#### Scenario: The package plays as Play mode does
- **WHEN** a world is run by Play mode and by its package, with the same module and the same input
- **THEN** every node's placement and every exported property SHALL be bit for bit the same at every tick

#### Scenario: The same run twice
- **WHEN** a packaged world is run twice with the same input recording and a fixed clock
- **THEN** the digest of its state over every tick SHALL be the same

#### Scenario: Leaving Play
- **WHEN** Play stops
- **THEN** the authored world SHALL be byte for byte what it was

### Requirement: Authored terrain is solid
Terrain SHALL be a static body in a played world, solid where it is drawn and open where a hole is cut.

#### Scenario: A hole
- **WHEN** one body falls over a hole and another onto the ground beside its rim
- **THEN** the first SHALL fall through and the second SHALL come to rest on the ground

#### Scenario: Play before the terrain is built

- **WHEN** Play is asked for while the world's terrain has not been built yet
- **THEN** it is refused with the terrain's name, and nothing is simulated

#### Scenario: Painted ground in the editor

- **WHEN** a world whose terrain has painted layers is on screen and Play is asked for
- **THEN** Play starts, with the ground drawn and solid

### Requirement: An authored player walks and is followed
A behaviour in an authored world SHALL be able to create a character on its node, move it by named input
actions, and drive the camera. A world in which no behaviour drives the camera SHALL keep the camera its
host provides.

#### Scenario: Walking
- **WHEN** the player holds the forward key
- **THEN** the character SHALL move over the terrain at its authored speed

#### Scenario: Nobody drives the camera
- **WHEN** a packaged world has no behaviour that asks for the camera
- **THEN** the game SHALL be flown through
