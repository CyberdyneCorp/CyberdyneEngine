# animation-and-skinning Spec Delta

## ADDED Requirements

### Requirement: Play mode draws the characters it animates
A node, or a node below it, that shows the skinned mesh of the rig attached to it SHALL be drawn in the pose of the
last tick, any number of them at once, in every pass that draws its unanimated mesh. A character that no rig
animates SHALL be drawn as it was.

#### Scenario: Two guards, one attached
- **WHEN** two nodes show one skinned mesh and a behaviour attached a rig to one of them
- **THEN** that one SHALL be drawn in the rig's pose and the other in its bind pose

### Requirement: An animated character does not shake the picture
A frame SHALL keep the history of the frames before it while its characters change their pose, and SHALL drop it
when a character starts or stops being drawn posed.

#### Scenario: A still camera over a playing character
- **WHEN** the camera is still and an animated character plays
- **THEN** no frame after the first SHALL drop its history

#### Scenario: A character is attached
- **WHEN** a behaviour attaches a rig to a second character
- **THEN** the first frame that draws it posed SHALL drop its history, and the frame after SHALL NOT

### Requirement: Every animation event is delivered once
A behaviour's frame SHALL be given the events of every fixed tick since the frame before it, in order, whether
that is no tick, one or several.

#### Scenario: A slow frame
- **WHEN** a frame runs three ticks and a clip's event falls in the first
- **THEN** the behaviour's frame SHALL be given that event, and the frame after SHALL NOT
