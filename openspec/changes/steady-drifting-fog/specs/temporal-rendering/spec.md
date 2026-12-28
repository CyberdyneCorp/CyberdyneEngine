## ADDED Requirements

### Requirement: A history may have an extent of its own

A consumer SHALL be able to declare a history whose extent is not the view's, and to release a history it no longer
writes. A change of the view's extent SHALL invalidate such a history and SHALL NOT resize it. The bytes reported SHALL
count what is declared and not released.

#### Scenario: A froxel volume through a resize

- **WHEN** the view is resized
- **THEN** a history with an extent of its own SHALL keep that extent and SHALL be invalid

#### Scenario: A released history

- **WHEN** a history is released
- **THEN** its handle SHALL name nothing, and no history declared later SHALL answer to it
