## ADDED Requirements

### Requirement: Authored volumetric fog

A world SHALL be able to hold one global volumetric fog, with a visibility in metres, a base height, a falloff height,
an albedo, an anisotropy, a maximum distance, a quality tier and a switch, and any number of local fog volumes. Each
SHALL be a scene object that is created, edited and removed undoably and saved with the world. The editor's viewport,
its Play mode and a packaged game SHALL draw the same fog from the same world, and a packaged game SHALL need no
shader compiler for it. A change to an object SHALL show in the next frame.

#### Scenario: A world without fog is the frame before

- **WHEN** a world has no fog object, or its fog is off
- **THEN** no fog pass SHALL be declared
- **AND** the frame SHALL be byte-identical to the one drawn without the feature, local volumes included

#### Scenario: A packaged game draws the viewport's fog

- **WHEN** a world with a global fog and a turned local volume is packaged and drawn by the game
- **THEN** every pixel SHALL be the one that the viewport's frame draws

### Requirement: Local fog volumes are placed by their transform

A local fog volume SHALL be a box, a sphere, a cylinder or a cone that fills the box of its object's scale, at its
object's position and rotation. It SHALL need no global fog. Where a frame has room for fewer volumes than are in view,
the nearest SHALL be drawn, in an order that does not depend on the order of the objects.

#### Scenario: A volume is moved

- **WHEN** a local volume is moved from the left half of the picture to the right half
- **THEN** the pixels of the right half SHALL change, and those of the left half SHALL be the frame without the volume

### Requirement: The fog stands in front of the sky

Pixels that no surface covers SHALL be seen through the whole fog volume, whatever drew them.

#### Scenario: A distant object meets the horizon

- **WHEN** an object stands far beyond the fog's visibility, in front of the sky
- **THEN** its contrast against the sky beside it SHALL fall below 15 per cent of what it is without the fog
- **AND** an object a few metres away SHALL keep more than half of its own
