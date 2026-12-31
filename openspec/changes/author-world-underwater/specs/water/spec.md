## ADDED Requirements

### Requirement: An authored world from under its water

A camera in an ocean, a lake or a river of a world made in the editor SHALL see the world from in that water, alike in the viewport, in Play
and in a packaged game: the light and the colour lost by the water's own extinction over the distance and the depth, caustics on what is
sunk, and the surface from below as a mirror with a window to what is above it. An ocean SHALL have this only where its `underwater_view`
is on, and an ocean made in the editor SHALL have it on. A camera out of the water, and an ocean without the field, SHALL be drawn byte for
byte as without the feature.

Particles seen through the water SHALL lose light and colour in it, and SHALL be as in air where the waves leave the camera dry, whatever the
ocean's level is.

#### Scenario: A trough

- **WHEN** the camera is under the ocean's level and over its waves
- **THEN** the picture, particles and all, SHALL be byte for byte the one of an ocean whose `underwater_view` is off

#### Scenario: Deeper water

- **WHEN** the same pillar is seen from the same distance under three metres of an ocean and under thirteen
- **THEN** it SHALL be darker under thirteen, and in either it SHALL have lost more of its red than of its blue

#### Scenario: An older world

- **WHEN** the camera is under an ocean that has no `underwater_view`
- **THEN** the picture SHALL be byte for byte the one of an ocean whose `underwater_view` is off

#### Scenario: A lake over an ocean

- **WHEN** the camera is under the surface of a lake and of an ocean below it
- **THEN** the picture SHALL be from in the lake

#### Scenario: Where a river ends

- **WHEN** the camera goes along a river from the land into the lake or the ocean that it ends in
- **THEN** the water's clearness and colour SHALL go little by little from the river's to the other's, and where the river has faded away
  the picture SHALL be the one without it

### Requirement: A camera half in the water

Where the surface crosses the camera's near plane the picture SHALL have one line along the surface. Over it the picture SHALL be the one
from the air, and under it the one from in the water.

#### Scenario: Level with a lake

- **WHEN** a level camera is at a still lake's surface
- **THEN** every pixel over the line SHALL be that of the world without the lake, and every pixel under it SHALL be water
