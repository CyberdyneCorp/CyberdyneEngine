# navigation Spec Delta

## ADDED Requirements

### Requirement: A group is sent along one field
A game SHALL be able to send a number of agents to one place with one order. They SHALL follow one flow field
between them, with no path search for each, and SHALL each be given a place of its own near the target. The
order SHALL go to all of them or, when one is not an agent, to none.

#### Scenario: Round a wall
- **WHEN** two hundred agents are sent to the far side of a wall
- **THEN** every one SHALL arrive without entering the wall
- **AND** one field SHALL have been built and no path searched for

#### Scenario: The same order twice
- **WHEN** the same agents are given the same order in two runs
- **THEN** every agent SHALL be at the same place, bit for bit, at every tick

#### Scenario: Somebody stands there already
- **WHEN** an agent is sent to where another of its size stands
- **THEN** it SHALL stand at a free place beside it, never having walked into it

#### Scenario: The group fills a doorway
- **WHEN** a group is sent to the far side of a doorway and those who stand fill it
- **THEN** every member SHALL end its walk, also one that cannot get through

#### Scenario: One is not an agent
- **WHEN** an order names an entity that is not an agent
- **THEN** it SHALL be refused and nobody SHALL move

### Requirement: A baked mesh keeps clear of steps
The walkable surface SHALL be shrunk by the agent's radius from both sides of a step higher than the agent
climbs, as it is from a hole, whichever back end builds it.

#### Scenario: A wall with a flat top
- **WHEN** a wall 0.9 m wide and higher than an agent of 0.4 m radius stands on flat ground
- **THEN** no ground within 0.2 m of the wall SHALL be walkable, and nor SHALL its top

### Requirement: Finding the nearest polygon costs what is near
A lookup of the nearest polygon SHALL measure the distance only to polygons whose bounds are within the
extents it is given.

#### Scenario: Two hundred agents standing on a large tile
- **WHEN** twenty thousand lookups are made on a tile of 4,096 polygons
- **THEN** they SHALL be made within the integration suite's budget for one case

### Requirement: Who walks away is not baked
A mesh SHALL be left out of a bake when it is posed by a skeleton, as it is when the solver moves it.

#### Scenario: Soldiers in rows
- **WHEN** a world with rows of soldiers is baked
- **THEN** the mesh SHALL be the one it would be without them
