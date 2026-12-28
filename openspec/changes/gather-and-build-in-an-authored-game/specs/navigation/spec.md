# navigation Spec Delta

## ADDED Requirements

### Requirement: An obstacle comes and goes while a world is played
A `NavObstacle` SHALL be marked on the mesh while its node is alive and enabled, SHALL follow the node when it moves,
and SHALL be taken off when it is not. Agents that are already on their way SHALL be sent round one that appears on
it.

#### Scenario: A building across the way
- **WHEN** an obstacle appears across the way of a group and of an agent on its own
- **THEN** every one of them SHALL arrive without entering it

#### Scenario: The building is removed
- **WHEN** the obstacle is removed
- **THEN** the ground it covered SHALL be walkable, and one that could not get past SHALL go on

#### Scenario: Nothing near it changed
- **WHEN** an obstacle appears where an agent does not go
- **THEN** no path SHALL be searched for again for that agent

### Requirement: An obstacle takes its own ground while a world is played
In a played world an obstacle SHALL mark the ground within its outline and no other, however large the polygons it
stands on are, and the mesh SHALL be as it was baked once it is gone. A path found before SHALL still be given to
whoever asked for it.

#### Scenario: A house on open ground
- **WHEN** an obstacle stands on a polygon larger than itself, whose centre it does not cover
- **THEN** a path across SHALL go round it, and the ground beside it SHALL be walkable

#### Scenario: Over the border of two tiles
- **WHEN** an obstacle covers part of several tiles
- **THEN** the polygons on both sides of each border SHALL still be joined

### Requirement: What may go away is not baked
A mesh SHALL be left out of a bake when its node, or one above it, is disabled or has a `NavObstacle` that blocks.

#### Scenario: A mine that is worked out
- **WHEN** a world is baked with a mine that has a blocking obstacle, and the game then destroys the mine
- **THEN** the ground where it was SHALL be walkable

#### Scenario: What a character wears
- **WHEN** a world is baked with a node below one that has a skeleton or that the solver moves
- **THEN** that node SHALL leave neither a floor nor a hole in the mesh

### Requirement: An agent that yields to nobody
An agent MAY be given a priority at which it steers round nobody and passes through whoever is in its way. The others
SHALL still steer round it, and it SHALL steer round them again once it is given another priority.

#### Scenario: A crowd across the way
- **WHEN** a crowd that stands closes the way, and an agent that yields to nobody is sent past it
- **THEN** it SHALL arrive

### Requirement: One that a standing crowd has stopped passes through it
An agent, alone or in a group, that gets no nearer to its target because others stand in its way SHALL pass through
them, unless one of them stands where it was sent or they are its own group at its target, and SHALL steer round
others again once it is past.

#### Scenario: A recruit behind the army
- **WHEN** an agent is sent to a place beyond a crowd that stands and closes the way
- **THEN** it SHALL arrive, and SHALL steer round one that stands on open ground beyond

#### Scenario: The place is taken
- **WHEN** an agent is sent to where one of that crowd stands
- **THEN** it SHALL not enter the crowd

### Requirement: An agent stands on the floor under it
In a played world, an agent whose node has no body SHALL be taken to stand on the floor under the node, whatever other
floor is nearer to the node's own place.

#### Scenario: Beside a rock
- **WHEN** a node that is the middle of a model stands beside a rock whose top is as high as the node
- **THEN** its paths SHALL begin on the ground, and walking past SHALL not lift it onto the rock
