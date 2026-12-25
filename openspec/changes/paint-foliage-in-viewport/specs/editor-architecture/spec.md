# editor-architecture Spec Delta

## ADDED Requirements

### Requirement: Foliage strokes are document state
Foliage strokes SHALL be stored in the document under their terrain, with the seed they are placed from,
and SHALL survive save and reload. Painting and erasing SHALL be registered commands that a person's
drag, a script and an agent use alike. A command SHALL refuse a species the engine does not list, a
density outside zero to one, and limits whose minimum is above their maximum, naming the problem.

#### Scenario: Save and reload
- **WHEN** a document with foliage strokes is saved and opened again
- **THEN** the strokes and the seed SHALL be unchanged, and so SHALL the plants placed from them

#### Scenario: An unknown species
- **WHEN** a command names a species that is not listed
- **THEN** it SHALL be refused with the species it does know, and the document SHALL be unchanged
