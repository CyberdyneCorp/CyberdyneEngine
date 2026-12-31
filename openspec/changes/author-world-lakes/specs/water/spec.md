## ADDED Requirements

### Requirement: Lakes and pools of an authored world

A world made in the editor SHALL be able to carry any number of lakes, each an ellipse or a box of water at the height, turn and size of
its object, together with an ocean or without one, drawn alike in the viewport, in Play and in a packaged game. Ground above a lake's level
SHALL hide it. A lake SHALL be drawn with the ocean's water shading, SHALL reflect what the picture has above it, and SHALL be seen through
the world's volumetric fog. It SHALL be created, edited, undone and saved as an object of the world, from the editor and over MCP, and a
number outside a field's range SHALL be refused with the range. A world without one, or with none in the picture, SHALL be drawn byte for
byte as without the feature.

#### Scenario: A lake under the ground

- **WHEN** a lake's level is below the ground everywhere
- **THEN** the picture SHALL be byte for byte the one without the lake

#### Scenario: Something stands in it

- **WHEN** a pillar rises out of a lake
- **THEN** the part above the level SHALL be drawn as without the lake and the part below it SHALL be seen through the water

#### Scenario: A lake above the sea

- **WHEN** a world has an ocean and a lake at a higher level
- **THEN** both SHALL be drawn, each at its own level

### Requirement: A lake has the world's wind

A lake's ripples SHALL be those the world's wind raises on water of its size, scaled by its `ripples`. In still air it SHALL be a mirror.

#### Scenario: Still air

- **WHEN** the wind's speed is zero
- **THEN** the lake SHALL NOT change with time

#### Scenario: A stronger wind

- **WHEN** the wind's speed is raised
- **THEN** the lake's ripples SHALL be steeper
