## ADDED Requirements

### Requirement: Marks and decals keep the fog of war's secret
A decal that a node of an authored world carries SHALL not be drawn while the node is hidden from the shown side. A mark that a game places
SHALL be drawn once the shown side has seen its place since it was made, and from then on. Marks that are not drawn SHALL NOT take
the place of any that is.

#### Scenario: A mark made in the fog
- **WHEN** a game places a mark where the shown side does not see, and the side sees the place later and then loses it
- **THEN** the mark SHALL not be in the picture at first, and SHALL be in it from the moment its place is seen

#### Scenario: Many marks made in the fog
- **WHEN** a game places more marks than there may be where the shown side does not see
- **THEN** every mark that was in the picture SHALL still be in it

#### Scenario: The view goes over to another side
- **WHEN** a mark has been seen by one side and not by the other, and the shown side changes
- **THEN** the picture SHALL have the marks that its own side has seen
