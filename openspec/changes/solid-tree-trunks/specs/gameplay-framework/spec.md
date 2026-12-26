# gameplay-framework Spec Delta

## ADDED Requirements

### Requirement: Authored trees are solid in play
The editor's Play mode and a packaged world SHALL make the trunks of a terrain's painted trees solid from the
same placements, and SHALL release them when play stops. A camera a behaviour drives SHALL NOT be pulled in
by a trunk.

#### Scenario: Leaving Play
- **WHEN** play stops
- **THEN** no trunk SHALL be left in the physics world

#### Scenario: Play before the plants have grown
- **WHEN** Play is asked for in a world with painted plants before the engine has placed them
- **THEN** it SHALL be refused, naming the terrain and saying to play again when they are drawn
- **AND** the editor SHALL show that reason to the person who asked

#### Scenario: The package plays as Play mode does
- **WHEN** a world with painted trees is run by Play mode and by its package with the same input
- **THEN** every node's placement SHALL be bit for bit the same at every tick
