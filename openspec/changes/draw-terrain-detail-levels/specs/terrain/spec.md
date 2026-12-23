## ADDED Requirements

### Requirement: Terrain tiles are drawn at the level their error allows
A view of terrain SHALL be drawn from the coarsest tiles whose distance from the full-detail surface
is within a stated number of pixels for that camera, and SHALL draw only the tiles each of its views
can see. The error of a coarse tile SHALL be measured against the full-detail samples and SHALL NOT
be estimated from its level.

Neighbouring tiles of different levels SHALL draw identical vertices along the edge they share.

Collision, navigation, queries and brush picking SHALL read full detail whatever is drawn.

#### Scenario: Tiles of different levels meet
- **WHEN** a drawn tile meets a coarser one
- **THEN** no edge of the drawn surface SHALL be left open between them

#### Scenario: A level changes while the camera moves
- **WHEN** a moving camera changes the level a tile is drawn at
- **THEN** the drawn surface SHALL move by no more than twice the stated error

#### Scenario: A camera rests where a level changes
- **WHEN** a camera moves back and forth by less than the hysteresis around such a place
- **THEN** the tile SHALL keep its level

#### Scenario: A hole in a coarse tile
- **WHEN** the surface is cut away inside a tile
- **THEN** the tile SHALL be drawn coarser only while the hole's edge stays within the stated error

#### Scenario: An edit
- **WHEN** a brush changes some full-detail tiles
- **THEN** only the coarser tiles above them SHALL be written again, and the result SHALL equal
  building the hierarchy anew
