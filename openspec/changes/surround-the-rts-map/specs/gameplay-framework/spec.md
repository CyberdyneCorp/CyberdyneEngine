## ADDED Requirements

### Requirement: The strategy map has no visible end
The strategy game's ground SHALL go on past the played ground on every side, so far that no corner of the picture shows
the end of it from any place, heading and distance the player's camera can take, in any shape of window. The played ground
SHALL keep its size, and units, buildings, orders and the minimap SHALL stay inside it.

#### Scenario: All round, from every corner
- **WHEN** the camera is as far away as it goes over each corner of the map and turns all the way round, in a window of
  16:9, of 21:9 and of 32:9
- **THEN** the ray through every corner of the picture SHALL meet the ground in every frame

#### Scenario: An order on the hills
- **WHEN** the player gives an order on the ground outside the played ground
- **THEN** it SHALL go to the nearest place inside

#### Scenario: Unexplored
- **WHEN** land that no unit of the player's side has seen is in the picture
- **THEN** its relief SHALL be visible and darker than explored land
- **AND** no unit and no building of the enemy on it SHALL be drawn
