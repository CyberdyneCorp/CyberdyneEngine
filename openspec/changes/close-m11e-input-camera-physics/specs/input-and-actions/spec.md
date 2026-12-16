## MODIFIED Requirements

### Requirement: Input performance
Input evaluation SHALL support at minimum: 8 local users, 64 connected devices, a thousand declared
actions, and hundreds of active bindings per user, without becoming a measurable frame cost.

Evaluation SHALL: allocate nothing per frame, take no global lock, and process only controls that
changed or bindings that are active.

#### Scenario: Scale is not a special case
- **WHEN** eight users with full binding sets are active
- **THEN** input evaluation SHALL remain a negligible fraction of frame time

#### Scenario: A quiet tick costs nothing
- **WHEN** a tick arrives with no device event and no binding mid-phase
- **THEN** no binding SHALL be evaluated
