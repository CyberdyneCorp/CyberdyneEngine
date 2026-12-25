# navigation Spec Delta

## ADDED Requirements

### Requirement: Navigation in a played world
The editor's Play mode and a packaged game SHALL load the mesh each authored navigation world recorded,
with that world's obstacles, links and area costs, and SHALL move the agents behaviours send along it: a
character through its controller, a body by its velocity, any other node by its transform. Navigation
world 0 SHALL mean the first authored one where none is numbered 0.

#### Scenario: Round a wall
- **WHEN** a behaviour sends an agent to a point behind a wall
- **THEN** the agent SHALL go round the wall, arrive, and be told so once

#### Scenario: The same way twice
- **WHEN** a world is played twice with the same input
- **THEN** every agent SHALL be in the same place at every tick, bit for bit

#### Scenario: A bake that is not there
- **WHEN** a recorded mesh is missing, damaged or another bake's
- **THEN** Play SHALL be refused, naming the navigation world

### Requirement: A crowd's paths are spread over steps
Where many paths are asked for at once, a played world SHALL limit the searching each fixed step does by a
count of searches and polygons, never by time. The oldest request SHALL be answered first and at least one
SHALL be answered in every step that has one due. An agent waiting for its path SHALL stand still, and one
sent elsewhere while it waits SHALL keep its turn.

#### Scenario: A hundred orders in one tick
- **WHEN** 100 agents are sent past the same corner in one tick
- **THEN** all of them SHALL set off within 22 ticks, in the order they asked, and on the same ticks in every
  run

#### Scenario: One order
- **WHEN** one path is asked for and none is waiting
- **THEN** it SHALL be answered in the next step

### Requirement: A bake covers the ground it stands on
An authored navigation bake SHALL be made from the terrain as it is sculpted and from the drawn meshes its
surfaces overlap, except those of bodies the solver moves. Its recorded fingerprint SHALL change when any
of them does.

#### Scenario: A stroke after a bake
- **WHEN** terrain under a surface is sculpted after a bake
- **THEN** the bake SHALL be reported stale, and SHALL be current again when the stroke is undone

#### Scenario: Opened before the terrain is built
- **WHEN** a world with a recorded bake over terrain is opened
- **THEN** the bake SHALL be restored once the terrain has been evaluated
