# material-compiler Spec Delta

## ADDED Requirements

### Requirement: Authoring order does not change a material
A graph SHALL lower to the same representation whatever order its nodes were added in, provided its wires
form no cycle.

#### Scenario: A node added after the one it feeds
- **WHEN** a constant is added after the closure it is wired into
- **THEN** the graph SHALL lower as though it had been added before
