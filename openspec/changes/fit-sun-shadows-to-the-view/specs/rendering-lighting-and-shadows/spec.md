## ADDED Requirements

### Requirement: The sun's shadows are fitted to the view

A frame drawn from an authored world SHALL give its casting directional light one shadow map of the whole world and up to four
finer ones about the camera. How large a texel is where a shadow falls SHALL depend on its distance from the camera and SHALL
NOT depend on the world's size, as far as those maps reach. No place SHALL get a coarser shadow than the world's map alone
gives it.

Terrain, objects, skinned meshes, compiled materials, plants, grass and volumetric fog SHALL all choose their map by the same
rule. It SHALL be the same in the editor's viewport, in Play and in a packaged game.

#### Scenario: A large world is as sharp as a small one

- **WHEN** a slat 12 cm wide throws its shadow four metres from the camera, in a world of 24 metres and in one of a kilometre
- **THEN** the shadow's edges SHALL lie within 2 cm of each other, and its middle SHALL get less than a twentieth of the sun

#### Scenario: A shadow stands still

- **WHEN** the camera pans by millimetres and turns by fractions of a degree from frame to frame
- **THEN** the edge of a shadow at rest SHALL stay within 4 mm, with no temporal accumulation

#### Scenario: No seam

- **WHEN** a shadow runs along the ground from the camera's feet to 150 metres
- **THEN** no place within it SHALL get more than a fiftieth of the sun, and none beside it less than 98 per cent

#### Scenario: What stands outside the picture

- **WHEN** a tower stands forty metres behind the camera and the sun is low behind it
- **THEN** its shadow SHALL lie across the ground in view

#### Scenario: A surface does not shade itself

- **WHEN** a board with nothing before it is lit at any slope from facing the sun to within seven degrees of its light
- **THEN** every pixel of it SHALL get at least 95 per cent of the sun

#### Scenario: A small world

- **WHEN** one map of a world is as fine as a cascade would be
- **THEN** the frame SHALL draw that map alone and allocate no texture for more

#### Scenario: The camera rises

- **WHEN** the camera's height makes the nearest map useless and a farther one is used in its place
- **THEN** the farther one SHALL come in gradually, and no shadow SHALL change at once
