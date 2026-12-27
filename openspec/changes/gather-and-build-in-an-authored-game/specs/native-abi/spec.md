# native-abi Spec Delta

## ADDED Requirements

### Requirement: ABI 1.24 names the prefab of a node
The C ABI SHALL append `spawn_prefab_of` at minor version 24. It gives the prefab that a live node is an instance of,
or, in an authored world, the node itself as one. A module built against an earlier minor SHALL load as before.

#### Scenario: An entity that is no node
- **WHEN** a module names an entity that is no node of the world
- **THEN** it SHALL be refused with the not-found result

### Requirement: Behaviours may be made and destroyed inside a callback
A module SHALL be able to make and destroy entities with behaviours from inside any callback of a behaviour in which
spawning is allowed. A behaviour made there SHALL NOT take part in the round that made it, and one destroyed there SHALL
NOT be called again.

#### Scenario: A round that makes a hundred
- **WHEN** a behaviour makes a hundred others in its fixed update
- **THEN** none of them SHALL have a fixed update in that round, and each SHALL have one in the next
