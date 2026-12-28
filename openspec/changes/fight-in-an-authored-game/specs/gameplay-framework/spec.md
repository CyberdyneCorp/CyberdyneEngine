# gameplay-framework Spec Delta

## ADDED Requirements

### Requirement: One set of combat rules
The engine SHALL decide when a unit acquires, chases, strikes and goes on its way, and what a hit deals, by the same
rules in a lockstep session and in an authored game. Damage SHALL be the attacker's points less the target's armour,
at least one and at most the health that is left.

#### Scenario: The lockstep session is as it was
- **WHEN** the committed lockstep battle is run
- **THEN** its digest SHALL be the committed one

### Requirement: An authored game fights
A game made in the editor SHALL be able to give any entity a side, health, armour, damage, a cooldown, a range and a
sight, at any time, and order those that walk to move, attack-move, attack, stop or hold. A unit that is not on a plain
move SHALL choose the nearest enemy in its sight for itself, one that can strike back before one that cannot. One that
holds SHALL NOT leave its place. One on an attack-move SHALL go on to where it was sent once nobody is left to fight.
What everybody does in a tick SHALL be decided on the battle as that tick began, and the blows SHALL land after that,
in entity order; whose blow takes the last point SHALL have the kill. The dead SHALL be in nobody's way from the tick they fall in. One that chose an enemy for itself and finds no way to it
SHALL go on with what it was at.

#### Scenario: Blow by blow
- **WHEN** two armed units with stated numbers stand in reach of each other
- **THEN** each blow SHALL fall on the tick that the cooldown gives and take the points that the numbers give

#### Scenario: An even fight
- **WHEN** two equal lines fight in reach of each other
- **THEN** both SHALL fall in the same tick, whichever side was made first

#### Scenario: Entities that have nothing to do with it
- **WHEN** the same battle is fought in a world that has made other entities before
- **THEN** its digests SHALL be the same

#### Scenario: Attack-move through an outpost
- **WHEN** a group is sent by an attack-move past a few enemies in its sight
- **THEN** those SHALL fall, and every survivor SHALL arrive where the group was sent

#### Scenario: Hold
- **WHEN** a unit that holds is shot at from beyond its range
- **THEN** it SHALL stay where it is

#### Scenario: A building falls
- **WHEN** a building that closes a passage is destroyed while a group walks round it
- **THEN** the group SHALL use the passage

#### Scenario: The target of an attack falls
- **WHEN** whom a group was ordered to attack falls, and others of its side stand near
- **THEN** the group SHALL fight those too, by itself

#### Scenario: Replayed
- **WHEN** a recorded battle is played twice, and in Play
- **THEN** every tick SHALL have the same digest, with everybody's health, stance, target and cooldown in it

### Requirement: Shots that fly
A unit or a building of an authored game SHALL be able to shoot what takes its time: it follows its target, strikes in
the tick it gets there, and comes to nothing when the target fell before. Nothing between the two SHALL stop it. The
picture SHALL show it on an arc between them, as the model of a node that the game names.

#### Scenario: On its way
- **WHEN** one shoots at another six metres off with an arrow of ten metres a second
- **THEN** the hit SHALL land 36 ticks later, and the arrow SHALL be highest half way

#### Scenario: Too late
- **WHEN** the target falls while an arrow is on its way
- **THEN** nobody SHALL be struck by it

### Requirement: Health over heads
The engine SHALL draw a bar over everybody of a side the game names who is hurt or highlighted, in that side's colour,
under the game's interface, in Play and in the package alike.

#### Scenario: Hurt and whole
- **WHEN** one of two units of a shown side is hurt
- **THEN** that one alone SHALL have a bar, as full as its health

### Requirement: Fog of war over an authored map
A world with a terrain SHALL have a fog of war over all of it. When the game names a team, the picture SHALL have the
ground under that team's fog, and nobody of another team whom it does not see. What a team has seen SHALL be in the
state that a run is compared by, and whom the picture shows SHALL NOT.

#### Scenario: An enemy walks up
- **WHEN** an enemy comes within the sight of the shown team
- **THEN** it SHALL be in the picture from that tick on, and out of it again once it has gone
