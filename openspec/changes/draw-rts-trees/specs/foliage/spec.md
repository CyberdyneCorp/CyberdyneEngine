## ADDED Requirements

### Requirement: A detailed plant can stand in for a map's simple one
A renderer SHALL be able to draw a map's plants as more detailed ones without the map being cooked again. A plant
that stands in SHALL have the height of the mesh it replaces and cover the ground that mesh's bounds covered, so it
hides no more of what is behind it. The game's result SHALL NOT change with which of the two is drawn.

A renderer SHALL draw the map's own meshes on a device that cannot draw the detailed plants, and say so.

#### Scenario: Taking up detailed trees
- **WHEN** a map is drawn with its own trees and then with detailed ones
- **THEN** each plant's height and covered ground SHALL be what they were, and the game's report SHALL be the same

#### Scenario: A species with no detailed plant
- **WHEN** a map's species has no detailed plant
- **THEN** it SHALL be drawn as the map's own mesh

### Requirement: A camera above a plant is not shown its cards
A renderer SHALL be able to name the coarsest level a plant is shown at, whatever its distance. A plant's shadow
SHALL still be able to use a coarser one.

#### Scenario: A distant tree from overhead
- **WHEN** a plant is far enough for its last level and the renderer stops at the one before
- **THEN** the picture SHALL show the level before the last, and the shadow MAY be cast by the last
