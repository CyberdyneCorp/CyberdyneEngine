## ADDED Requirements

### Requirement: Drawing a see-through imported material

The authored frame SHALL draw a cooked material that asks to be seen through after the solid surfaces, each object after
those that are farther, whatever its material and however the world lists it. A blended material SHALL cover what is behind
it by its alpha. A transmitting one SHALL multiply what is behind it by its colour, for each channel, and add what it
reflects of the lights and the sky. Fog SHALL be added for the part before the surface alone. What is not behind the
surface SHALL NOT change.

A transmitting material SHALL throw no shadow, and a blended one SHALL throw that of the part whose alpha is at least a
half. The global illumination SHALL leave out a material that lets more than half of the light through.

A world without such a material SHALL be drawn byte-identical to the frame without the feature, and pay for no pass of it.
On a device these pipelines are not built for, the material SHALL be drawn solid.

#### Scenario: Two panes of different materials

- **WHEN** one pane stands before another
- **THEN** the nearer SHALL be over the farther, in either order of the world's list

#### Scenario: Nothing and everything

- **WHEN** a blended material has an alpha of 0 or of 1, in fog or without it
- **THEN** it SHALL be drawn as if it were not there, or as the solid material

#### Scenario: Glass before a coloured thing

- **WHEN** green glass stands between a ball before it and a ball behind it
- **THEN** the ball before SHALL be unchanged, and of the ball behind the red and the blue SHALL be taken away and the green
  kept

#### Scenario: A pane is selected

- **WHEN** a see-through object is selected
- **THEN** it SHALL have the outline that a solid one has

#### Scenario: The packaged game

- **WHEN** a world with such a model is packaged
- **THEN** the game's picture SHALL be the viewport's, texel for texel
