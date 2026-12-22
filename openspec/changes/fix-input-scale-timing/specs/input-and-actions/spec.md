# input-and-actions Spec Delta

## MODIFIED Requirements

### Requirement: Input performance
Input evaluation SHALL support at minimum: 8 local users, 64 connected devices, a thousand declared
actions, and hundreds of active bindings per user, without becoming a measurable frame cost.

Evaluation SHALL: allocate nothing per frame, take no global lock, and process only controls that
changed or bindings that are active.

#### Scenario: Scale is not a special case
- **WHEN** eight users with full binding sets are active
- **THEN** input evaluation SHALL remain a negligible fraction of frame time

#### Scenario: The frame cost is measured in a shipping-optimised build
- **WHEN** eight users, each moving both sticks and a button of one pad every tick, are resolved
  over the full population in a `profile` or `release` build
- **THEN** the median tick SHALL cost under 2% of a 60 Hz frame, 333 us, and no tick SHALL allocate
- **AND** in `debug` and `dev` the same population SHALL still allocate nothing, and the tick's cost
  SHALL be reported rather than held to that figure
