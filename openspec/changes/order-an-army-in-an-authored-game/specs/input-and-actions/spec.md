# input-and-actions Spec Delta

## ADDED Requirements

### Requirement: A context says who has the cursor
An input context SHALL declare whether the cursor is held by the game or free. A game's cursor SHALL be free
while any context pushed for its player asks for that, and held otherwise.

#### Scenario: A game played with the pointer
- **WHEN** a project's first context is declared `cursor free`
- **THEN** neither Play mode nor the package SHALL take the cursor

#### Scenario: A project that says nothing
- **WHEN** a project's contexts do not mention the cursor
- **THEN** the cursor SHALL be held, as it was

#### Scenario: A menu over a game that holds the mouse
- **WHEN** a context declared `cursor free` is pushed over one that is not
- **THEN** the cursor SHALL be free until it is popped
