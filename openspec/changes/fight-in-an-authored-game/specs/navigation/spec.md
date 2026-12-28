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
An agent that is on the mesh and walks a path of its own SHALL NOT be pushed off it by others.

#### Scenario: Pushed at a wall
- **WHEN** others press an agent that walks along a wall
- **THEN** it SHALL be on the mesh in every tick
