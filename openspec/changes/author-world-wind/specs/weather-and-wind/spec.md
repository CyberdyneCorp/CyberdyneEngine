## ADDED Requirements

### Requirement: A world sets its own wind

A world made in the editor SHALL be able to carry one wind, with a direction, a speed and a gustiness, that its painted trees and grass, its
mist, its clouds, its ocean and its materials with a wind input all follow, in the viewport, in Play and in a packaged game. It SHALL
be created, edited, undone and saved as an object of the world, from the editor and over MCP, and a number outside a field's range SHALL
be refused with the range. A world without one, or with one that is off, SHALL be drawn byte for byte as without the feature.

#### Scenario: Still air

- **WHEN** the wind's speed is zero
- **THEN** trees, grass, mist and clouds SHALL NOT move with time

#### Scenario: A stronger wind

- **WHEN** the wind's speed is raised
- **THEN** trees and grass SHALL bend further, mist and clouds SHALL go faster, and the ocean's waves SHALL be higher

#### Scenario: The ocean had this wind already

- **WHEN** a world's wind has the speed and direction its ocean was authored with
- **THEN** the ocean SHALL be drawn byte for byte as without the wind

#### Scenario: A game changes the weather

- **WHEN** a playing world hides the wind it shows and shows another
- **THEN** the world SHALL follow the other

### Requirement: A change of wind is not a jump

When the wind of a running world changes, nothing that it moves SHALL jump: mist and clouds SHALL go on from where they are, plants SHALL
bend to the new wind within seconds, and the ocean's waves SHALL pass from the old to the new over seconds. That holds for a change of its
gustiness alone, and for a world that gets its first wind or loses the one it had, which SHALL come to what a world without one has. While
the wind has not changed, what it moves SHALL depend on the time of the frame alone. An edit of an ocean's own wind in a world without one
SHALL be there in the next frame.

#### Scenario: From a gale to none

- **WHEN** the wind drops from a gale to nothing between two frames
- **THEN** no frame after it SHALL differ from the one before by more than frames of the gale differ from each other

#### Scenario: Gusts alone

- **WHEN** only the wind's gustiness changes
- **THEN** its strength SHALL come to the new gusts over seconds

#### Scenario: The wind is taken away

- **WHEN** a running world's only wind is hidden, turned off, deleted or undone
- **THEN** its plants, its materials and its ocean SHALL come over seconds to the winds that a world without one has, and its mist and
  clouds SHALL go on from where they are

#### Scenario: One moment drawn twice

- **WHEN** a moment of a world is drawn after other moments of it, and again by itself, with one unchanged wind
- **THEN** the wind SHALL have carried everything to the same place in both
