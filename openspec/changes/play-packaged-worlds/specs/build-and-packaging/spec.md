# build-and-packaging Spec Delta

## ADDED Requirements

### Requirement: A packaged world carries its behaviours
Packaging a world whose nodes have behaviours SHALL compile the project's Swift for shipping and carry the
result with the runtime it needs. The package SHALL contain no project source and no compiler.

#### Scenario: Played from a clean folder
- **WHEN** the package is unpacked away from the source tree and played
- **THEN** its behaviours, bodies and contacts SHALL run, and it SHALL open no file of the project

#### Scenario: A class the module lacks
- **WHEN** a node names a behaviour the project's module does not have
- **THEN** packaging SHALL fail, naming the class and the node

### Requirement: A world that cannot be played is refused before play
A packaged world whose module is missing, altered, built for a newer ABI, or cannot take an authored export
SHALL be refused before the first tick, by name.

#### Scenario: The module is missing or altered
- **WHEN** the packaged module is missing or altered
- **THEN** the game SHALL NOT start, and SHALL name the file
