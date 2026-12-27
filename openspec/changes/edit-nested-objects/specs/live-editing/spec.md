## ADDED Requirements

### Requirement: Rebuilding an object keeps what is below it
When an edit during play builds an object's entity again, the entities below it SHALL survive: the same
entities, in the same order, below the new one, with their components, behaviours and bodies as they were.
They SHALL keep their placement under the object, and their bodies SHALL be taken along when it is edited to
another place.

#### Scenario: A parent is edited
- **WHEN** a `Transform` edit during play builds an object again that has a moving body below it
- **THEN** that body SHALL stay below it and SHALL keep its velocity
