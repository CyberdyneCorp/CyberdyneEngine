## ADDED Requirements

### Requirement: A road follows a smooth curve and is level across
A road modifier with a stated shoulder SHALL shape the terrain along a smooth curve through its points.
It SHALL be level across its width at the curve's height and SHALL return to the ground below it over the
shoulder. Without a stated height, the curve SHALL stand on the ground beneath each point, as evaluated
below the road in the stack. Its material layer SHALL be whole along the middle and worn away irregularly at the edges.

A road recorded without a shoulder SHALL evaluate as it did before this requirement.

#### Scenario: A road up a hill
- **WHEN** a road's points climb a hill and it states no height
- **THEN** the road SHALL pass through the ground at each point, and SHALL NOT rise above the highest or fall below the lowest of them

#### Scenario: A road from an earlier document
- **WHEN** a document holds a road that records no shoulder
- **THEN** its heights and layers SHALL be identical to what they were

### Requirement: Moving a road's point changes only the ground near it
An edit of one point of a road SHALL evaluate again only the tiles that the changed parts of its curve
can reach, and the result SHALL equal an evaluation of the whole terrain.

#### Scenario: One end of a long road
- **WHEN** the last point of a road across the terrain is moved
- **THEN** tiles that only the first part of the road reaches SHALL NOT be evaluated again

### Requirement: A road being moved is evaluated and not recorded
The engine SHALL evaluate a road that is being moved in its place in the stack, with the result the
recorded road will have, and SHALL NOT mark navigation stale for it.

#### Scenario: The road is let go
- **WHEN** a road being moved is evaluated and then recorded unchanged
- **THEN** both evaluations SHALL return identical heights, and only the second SHALL mark navigation stale
