# gameplay-framework Spec Delta

## ADDED Requirements

### Requirement: An authored game makes and removes objects
A behaviour of an authored world SHALL be able to make a copy of any node of that world, with everything below it,
and to destroy a copy or an authored node, in Play and in the package. A copy SHALL have what the node was authored
with: its behaviours and their exports, its model, its body, its rig and its navigation. What Play makes SHALL NOT
be in the authored world when it stops.

#### Scenario: A soldier is trained
- **WHEN** a behaviour copies an authored soldier in a fixed step
- **THEN** the copy SHALL be drawn, run its behaviours from the next step and take orders like the first

#### Scenario: Somebody is destroyed
- **WHEN** a behaviour destroys an authored node
- **THEN** neither it nor anything below it SHALL be drawn, simulated or in anybody's way

#### Scenario: The same calls twice
- **WHEN** a recording that makes and destroys objects is played twice
- **THEN** every tick SHALL have the same digest

### Requirement: A disabled node is a pattern
A node that its author disabled SHALL run no behaviour, have no body and be no obstacle until the game enables it.
One that its author hid SHALL NOT be drawn until the game shows it.

#### Scenario: A building to copy
- **WHEN** a hidden and disabled building is copied, and the copy enabled and shown
- **THEN** the copy SHALL be drawn, solid and an obstacle
- **AND** the pattern SHALL still be none of these

### Requirement: A strategy game has an economy
The strategy game SHALL let a player gather two kinds of goods with workers, pay for buildings and units with them, and
train units in the buildings.

#### Scenario: From a worker to a soldier
- **WHEN** a recorded hand sends workers to gold and to wood, has a barracks built and soldiers trained in it, and sends
  the new soldiers away
- **THEN** the stock SHALL be exactly what was there and was banked, less every price paid
- **AND** the new soldiers SHALL arrive, and nobody SHALL ever stand inside a building
- **AND** a second run and Play mode SHALL give the same digest over every tick

#### Scenario: Too little in stock
- **WHEN** the player asks for what the stock cannot pay
- **THEN** nothing SHALL be taken or made, and the player SHALL be told what is lacking
