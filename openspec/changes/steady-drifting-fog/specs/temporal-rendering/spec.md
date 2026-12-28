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

### Requirement: A history of the world outlives a change of the surfaces

A consumer SHALL be able to declare that its history is of places in the world. The framework SHALL have an invalidation
cause for a host whose surfaces' histories no longer hold, which SHALL invalidate every history but those. Every other
cause SHALL invalidate those too, whichever of two causes in one frame was given first.

#### Scenario: A quick turn

- **WHEN** a host invalidates the surfaces because the camera turned quickly
- **THEN** the anti-aliasing's history SHALL be invalid, and a history of the world SHALL be valid

#### Scenario: A cut in the same frame

- **WHEN** the host also announces a cut
- **THEN** both histories SHALL be invalid
