# navigation Spec Delta

## ADDED Requirements

### Requirement: Agents of different sides block each other
An agent SHALL be able to have a side. No step SHALL bring two agents of different sides nearer to each other than
their two radii, whatever their priorities, however many push and however long one has waited. Agents of one side, and
agents without a side, SHALL pass each other as before.

#### Scenario: A line across a passage
- **WHEN** a passage is filled by agents of one side that stand, and a group of another is sent through it
- **THEN** none of the group SHALL get through, and nobody SHALL ever be in an enemy

#### Scenario: The same line of friends
- **WHEN** those who stand are of the group's own side
- **THEN** all of the group SHALL get through

### Requirement: An agent that walks alone stays on the mesh
An agent that is on the mesh and walks a path of its own SHALL NOT be pushed off it by others. It is on the mesh when it
is over or under it, seen from above, however far it is from the ground's height within the reach that it is looked for.

#### Scenario: Pushed at a wall
- **WHEN** others press an agent that walks along a wall
- **THEN** it SHALL be on the mesh in every tick

#### Scenario: Over a slope
- **WHEN** an agent whose place is a metre over a slope, or under it, comes to the edge between two polygons
- **THEN** it SHALL walk on

### Requirement: Obstacles that come or go are settled a few in a step
An authored game SHALL settle at most a fixed number of its obstacles in one step, and every other in turn in the steps
after, the same in every run.

#### Scenario: Buildings that fall together
- **WHEN** nine buildings that close a passage are destroyed in one step
- **THEN** those on the way SHALL get through the passage

#### Scenario: One that never stands still
- **WHEN** other obstacles move in every step
- **THEN** one that is destroyed SHALL still open its way
