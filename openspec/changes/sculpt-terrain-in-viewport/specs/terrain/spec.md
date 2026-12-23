# terrain Spec Delta

## ADDED Requirements

### Requirement: A stroke in progress is evaluated and not recorded
The engine SHALL evaluate a brush stroke that is still being drawn on top of the terrain's stack, with
the result the finished stroke will have. It SHALL NOT mark navigation stale for a stroke in
progress, and SHALL refuse any other kind of modifier in that state.

#### Scenario: The finished stroke shows the same ground
- **WHEN** a stroke in progress is evaluated and then recorded unchanged
- **THEN** both evaluations SHALL return identical heights and holes, and only the second SHALL mark navigation stale

#### Scenario: An abandoned stroke
- **WHEN** a stroke in progress is abandoned and the stack is evaluated again
- **THEN** no navigation region SHALL be marked stale
