# swift-scripting Spec Delta

## ADDED Requirements

### Requirement: Swift copies, hides and disables nodes
`Spawn.copy(of:)` SHALL give a `Prefab` for a node of the running world. `SceneTree.setVisible(_:_:)` and
`setEnabled(_:_:)` SHALL change a node's own flags, which hold for everything below it.

#### Scenario: More of what the world has
- **WHEN** a behaviour calls `Spawn.copy(of: soldier).instantiate(at:)` in a fixed step
- **THEN** it SHALL have the entity of the copy, standing at the pose it gave
