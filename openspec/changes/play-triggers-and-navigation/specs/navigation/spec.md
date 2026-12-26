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
An authored navigation bake SHALL be made from the terrain as it is sculpted, from the drawn meshes its
surfaces overlap, except those of bodies the solver moves, and from the trunks of the painted trees that
stand under a surface. Its recorded fingerprint SHALL change when what an author made any of them from does,
SHALL be the same in the editor and in the cook, and SHALL NOT depend on the processor or the compiler.

#### Scenario: A bake shared between machines
- **WHEN** a world is baked on one machine and opened or packaged on another, whose processor or compiler
  rounds computed positions another way
- **THEN** the bake SHALL be current there

#### Scenario: A stroke after a bake
- **WHEN** terrain under a surface is sculpted after a bake
- **THEN** the bake SHALL be reported stale, and SHALL be current again when the stroke is undone

#### Scenario: Opened before the terrain is built
- **WHEN** a world with a recorded bake over terrain is opened
- **THEN** the bake SHALL be restored once the terrain has been evaluated

### Requirement: A bake goes round painted trees
A bake SHALL leave out every place from which an agent of the baked radius and height would touch the trunk of
a painted tree, however thin the trunk is beside a cell. A world whose painted plants have not grown yet SHALL
NOT be baked, and SHALL say why.

#### Scenario: Through a grove
- **WHEN** a behaviour sends an agent to the far side of a grove, in Play mode or in a packaged game
- **THEN** it SHALL arrive without touching a trunk, the same way in every run

#### Scenario: Trees painted after a bake
- **WHEN** trees are painted or erased under a surface after a bake
- **THEN** the bake SHALL be reported stale, packaging SHALL refuse it, and it SHALL be current again when the
  stroke is undone

#### Scenario: Trees painted elsewhere
- **WHEN** trees are painted outside every surface
- **THEN** the bake SHALL stay current

#### Scenario: Opened before the plants have grown
- **WHEN** a world with painted plants and a recorded bake is opened
- **THEN** the bake SHALL be restored once they have grown, and a bake asked for before that SHALL be refused

### Requirement: The tiles of a bake are joined
Neighbouring tiles of a bake SHALL be joined wherever an agent can step from one to the other: for every cell
size an author can set, and where the ground is uneven. They SHALL NOT be joined across a drop higher than the
agent's step.

#### Scenario: The editor's default settings
- **WHEN** a surface of several tiles is baked with cells that do not divide a tile evenly
- **THEN** a path SHALL be found from the first tile to the last

#### Scenario: A seam over a slope
- **WHEN** an agent is sent straight across a seam on uneven terrain
- **THEN** its path SHALL cross there and not at another place along the seam
