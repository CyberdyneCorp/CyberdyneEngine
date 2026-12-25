# input-and-actions Spec Delta

## ADDED Requirements

### Requirement: A project's own actions
A project SHALL be able to declare its input actions and their bindings in one versioned text file, and a
behaviour SHALL read them by name. A project that declares none SHALL have the engine's default actions, and
one that declares its own SHALL have those and no others.

#### Scenario: The same in Play and in the package
- **WHEN** a world is played in the editor and as a package with the same recorded input
- **THEN** the project's own actions SHALL give the same state at every tick

#### Scenario: A project without a file
- **WHEN** a project has no input file
- **THEN** its behaviours SHALL read the engine's default actions, unchanged

### Requirement: An unreadable input file is refused by name
A project's input file that cannot be read SHALL stop Play and packaging, naming the file and the line, and
SHALL NOT be replaced by the default actions.

#### Scenario: A control there is not
- **WHEN** a binding names a control the engine does not have
- **THEN** Play and packaging SHALL each refuse, naming the file and that line

### Requirement: Key codes are permanent
Naming a control that had no name SHALL NOT change the code of any control, so that recordings and cooked
input keep their meaning.

#### Scenario: Digits and function keys
- **WHEN** a binding names a digit or a function key
- **THEN** it SHALL resolve to the code the platform already sent for that key
