## ADDED Requirements

### Requirement: An instance's motion is its own

A frame that names its instances SHALL take the last placement and the last pose of each from the same instance of the frame
before, wherever either was in its list, and also when the room for them was made again. An instance that was not there, that
was put more than four metres away, or that wears another mesh SHALL have the motion of the camera alone. A frame in which the
camera turned too fast for the picture's history SHALL still have the instances' motion.

#### Scenario: One falls

- **WHEN** an instance is gone from the list and the ones after it move up, while they and the camera move
- **THEN** the motion vectors of each SHALL be within 0.12 pixels of the reprojection of its surface

#### Scenario: More than there is room for

- **WHEN** posed characters arrive for whom the skinning has no room
- **THEN** those that were there SHALL have the motion of their last pose in that same frame

#### Scenario: Put elsewhere

- **WHEN** an object is put six metres away between two frames
- **THEN** its motion SHALL be the camera's alone

### Requirement: What is seen through does not smear

Temporal smoothing SHALL take from its history no more than the share of a pixel that see-through sprites leave uncovered. A
temporal upscaler SHALL be told where they are in every frame that it rebuilds. A frame without them SHALL be drawn as before,
byte for byte.

#### Scenario: Smoke drifts

- **WHEN** a dark puff moves over a still wall under temporal smoothing
- **THEN** the picture SHALL be within a tenth of the puff's own darkness of a frame without history
- **AND** where the puff was SHALL be within a fiftieth of it of the wall
