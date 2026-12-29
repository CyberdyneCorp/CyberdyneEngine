# gameplay-framework Spec Delta

## ADDED Requirements

### Requirement: An authored game starts over
A game made in the editor SHALL be able to ask for its world to start over while it runs. The host SHALL do so between
two fixed steps, and what begins SHALL be what a new start gives: every node, body, agent, behaviour and export as authored,
and the clock at zero. Nothing of the play before SHALL be left. The editor's Play and the packaged game SHALL do the
same.

#### Scenario: The second match is a new one
- **WHEN** a game is played, starts over and is played again with the same input
- **THEN** the state after each tick of the second play SHALL be that of the first

#### Scenario: Many times
- **WHEN** a game starts over many times
- **THEN** the numbers of nodes, bodies and behaviours SHALL be those of the first start each time

### Requirement: The strategy game has an opponent
The strategy game SHALL have a side that plays by itself, with the orders, prices, times and limit of units that the
player has. It SHALL keep its workers at work and replace them, build a storehouse and a barracks when it can pay for
them, train more than one kind of unit, scout, defend its base, attack with an army and turn back from a fight that it
is losing. It SHALL NOT wait for an army without end: after a stated time it SHALL attack with whom it has. What it does SHALL be decided by the state, the tick and an authored seed, and SHALL be in the state that a
run is compared by. Its difficulty SHALL be authored numbers.

#### Scenario: Against nobody
- **WHEN** the player does nothing
- **THEN** the opponent SHALL win within a stated number of ticks

#### Scenario: Against itself
- **WHEN** an opponent plays each side, with several seeds
- **THEN** every match SHALL end within a stated number of ticks

#### Scenario: Fewer than it wants
- **WHEN** an opponent has a few soldiers and will never have the army that it wants
- **THEN** they SHALL attack after the stated time, and when all of them fall it SHALL gather the next

#### Scenario: Nothing for free
- **WHEN** a match is looked at at any moment
- **THEN** each side's stock SHALL be what it began with and what was brought home, less what it has paid

### Requirement: The opponent does not cheat
The opponent SHALL know of its enemy only what its own side sees, or has seen.

#### Scenario: Hidden units elsewhere
- **WHEN** a match is played again with the player's units in other places that the opponent does not see
- **THEN** every decision of the opponent SHALL be the same until it first sees one of them

### Requirement: Nobody walks at one enemy for ever
A unit that chose somebody for itself who cannot strike back, and has not reached them, SHALL fight another enemy that is
in its range already. One that was ordered to attack somebody SHALL stay at that one.

#### Scenario: A worker in the way
- **WHEN** a soldier goes after a worker, and another worker stands before it within its range
- **THEN** it SHALL fight the one before it, and go on to the first after that

### Requirement: A match ends
A match SHALL end when a side has neither a keep nor a finished barracks, and as a draw when neither side has anybody
who fights nor can ever pay for one with all that is left to gather. The player SHALL be told of victory or defeat
on a screen from which the match can be played again or left.

#### Scenario: Nobody can win
- **WHEN** both sides have a keep, nobody who fights, and not the gold for one, and there is none left in the ground
- **THEN** the match SHALL end as a draw

#### Scenario: Played again
- **WHEN** the player asks to play again from the screen of a match that is over
- **THEN** a new match SHALL begin, with the same result as the first for the same input
