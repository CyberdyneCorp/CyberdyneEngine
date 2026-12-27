# editor-documents-and-transactions Spec Delta

## ADDED Requirements

### Requirement: An entity is duplicated in a grid
The editor SHALL copy an entity, with everything below it, into the cells of a grid of the columns, rows and
step it is given, as one undoable transaction. The original SHALL be the grid's first cell, and each copy SHALL
have a name of its own.

#### Scenario: An army from one soldier
- **WHEN** an entity named Soldier is duplicated in a grid of 20 by 10
- **THEN** there SHALL be 200, the copies named "Soldier 2" to "Soldier 200"
- **AND** one undo SHALL leave the first alone

#### Scenario: A prefab's instance
- **WHEN** the entity is an instance of a prefab
- **THEN** the command SHALL be refused with the reason, and nothing SHALL change
