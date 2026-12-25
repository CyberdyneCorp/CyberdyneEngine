# build-and-packaging Spec Delta

## ADDED Requirements

### Requirement: A world authored in the editor is packaged
A world's authored terrain and painted foliage SHALL be cooked into a package that a game loads without
the editor, its services or a shader compiler. Cooking the same world twice SHALL give the same bytes.
The game SHALL draw the world with the code the editor's viewport draws it with. Content the game cannot
draw SHALL be refused when it is cooked, by name.

#### Scenario: The same plants
- **WHEN** plants are painted in the editor, and the world is packaged and run
- **THEN** the game's plants SHALL be the editor's, placement for placement

#### Scenario: The same sky
- **WHEN** a world with clouds is packaged and run
- **THEN** its nodes SHALL keep the identities they have in the editor, and its clouds at a given time
  SHALL be the ones the editor draws at that time

#### Scenario: Outside the source tree
- **WHEN** the packaged game runs on a machine without the source tree
- **THEN** it SHALL open no file outside its installation and the user's own directories for its content

#### Scenario: The package is missing or altered
- **WHEN** the world's package is missing or altered
- **THEN** the game SHALL NOT start, and SHALL say which file and why

### Requirement: The packaged editor lists the engine's plants
A packaged editor SHALL carry the list of plant species, so that its foliage brush offers the species the
engine ships.

#### Scenario: Painting from a packaged editor
- **WHEN** the foliage brush is chosen in an editor run from its release archive
- **THEN** the species SHALL be listed
