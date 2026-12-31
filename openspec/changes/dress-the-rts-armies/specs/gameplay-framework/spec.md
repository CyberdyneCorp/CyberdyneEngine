## ADDED Requirements

### Requirement: The strategy game's units are seen to do what they do
Each kind of unit of the strategy game SHALL have a model of its own and a motion for each thing it does: standing, running, its
blows or shots or work, and falling. The motion SHALL follow from the state of the game, and the state of the game SHALL
NOT follow from the motion. A blow, a shot and a stroke of work SHALL be seen to begin in the step after the one in which the game has
it.

#### Scenario: A fight
- **WHEN** swordsmen or archers of two sides fight
- **THEN** in every step as many SHALL begin a stroke as struck or shot in the step before, and nobody else

#### Scenario: On the way
- **WHEN** a unit has gone faster than a metre a second for a while
- **THEN** it SHALL be seen to run, and when it has stood for a while it SHALL NOT

#### Scenario: Work
- **WHEN** a worker stands at gold, at timber or at a building that goes up, and works
- **THEN** it SHALL be seen to dig, to chop or to hammer, and a load SHALL be taken as a stroke ends

### Requirement: Whoever falls leaves a body for a while
A unit of the strategy game that falls SHALL be out of the rules in the step in which it was before, and a body SHALL go down
in its place, lie there and be gone within 300 steps. The body SHALL be in nobody's way, SHALL be nobody's target, SHALL give no sight, and
SHALL be hidden by the fog of war as a unit is.

#### Scenario: One falls
- **WHEN** a swordsman, an archer or a worker falls
- **THEN** there SHALL be one body of their kind and side where they stood, seen to fall, and none 302 steps later

### Requirement: A match can be saved in any step
A match of the strategy game that is saved in the step in which somebody falls, a body is gone, a source is spent or somebody is
trained, or in any step after it, SHALL be gone on with as the match that was never left.

#### Scenario: Somebody falls in the step
- **WHEN** the window is closed in the step in which a unit falls, and the match is gone on with
- **THEN** it SHALL be the match that was never left

#### Scenario: Nothing is left of a source
- **WHEN** a match is saved in the step in which a source is spent, or while a worker carries the last of it
- **THEN** it SHALL be gone on with as the match that was never left

#### Scenario: Somebody the save does not know
- **WHEN** a save says nothing of somebody who is still there after the saved step
- **THEN** it SHALL be refused as damaged

### Requirement: The two sides are told apart by their colours
The strategy game's units and buildings SHALL carry their side's colour, and none of the other's. Every model that a world of it
shows SHALL be in its package, with its pictures.

#### Scenario: Both worlds
- **WHEN** the nodes of both worlds are gone through
- **THEN** each with a side's material SHALL have that of its own side

#### Scenario: Packaged
- **WHEN** either world is packaged
- **THEN** every mesh and picture that it shows SHALL be among the packaged assets

### Requirement: The strategy game's buildings keep their ground
The models of the strategy game's keep, tower, barracks and storehouse SHALL stand on the footprints that the rules give those
buildings, and their doors SHALL face where units come out.

Nothing that is not seen SHALL be baked into its navigation.

#### Scenario: The middle of the map
- **WHEN** the navigation of either world is baked
- **THEN** the bare ground in the middle, where the patterns of what may be built are, SHALL be walkable

#### Scenario: Nobody inside
- **WHEN** units gather, build, are trained and walk about a base
- **THEN** none SHALL be inside a building's footprint
