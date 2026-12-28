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

#### Scenario: Replayed
- **WHEN** a recorded battle is played twice, and in Play
- **THEN** every tick SHALL have the same digest, with everybody's health, stance, target and cooldown in it
