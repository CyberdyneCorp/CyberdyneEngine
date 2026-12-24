# foliage Spec Delta

## ADDED Requirements

### Requirement: Painted foliage is stored as it was placed
The engine SHALL store painted foliage as its placed clusters: compact instances, grass patches and the
species they use. Reading it back SHALL give the same instances and patches in the same order without
evaluating a stroke. Species that nothing uses SHALL be left out. The stored bytes SHALL be a function of
the foliage alone.

#### Scenario: Stored and read back
- **WHEN** painted foliage is stored and read back
- **THEN** every plant and every patch of grass SHALL be where it was

#### Scenario: An unused species
- **WHEN** a species is listed and nothing of it grew
- **THEN** the stored form SHALL NOT name it

#### Scenario: Stored foliage that is damaged
- **WHEN** the stored form is truncated, is of another version, or names a species it does not list
- **THEN** it SHALL be refused with the reason, and no plant SHALL be drawn from it
