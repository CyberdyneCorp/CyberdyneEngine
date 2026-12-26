# native-abi Spec Delta

## ADDED Requirements

### Requirement: ABI 1.23 orders a group of agents
The C ABI SHALL append `nav_group_move_to` at minor version 23, callable in a fixed update only. A module built
against an earlier minor SHALL load as before.

#### Scenario: Called outside a fixed update
- **WHEN** a module calls it from a frame's update
- **THEN** it SHALL be refused with the wrong-phase result and nobody SHALL be ordered
