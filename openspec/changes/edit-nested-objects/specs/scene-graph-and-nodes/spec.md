## MODIFIED Requirements

### Requirement: Transform model
Transforms SHALL be split into two components:

- `LocalTransform` — authored TRS relative to the parent
- `WorldTransform` — derived, computed by the transform propagation system

Propagation SHALL run as a system in `PostSimulation` and again before rendering, processing the
hierarchy in depth order and skipping subtrees whose `LocalTransform` version has not changed.

A root node's `LocalTransform` SHALL equal its `WorldTransform`.

#### Scenario: Dirty subtree only
- **WHEN** one node in a large hierarchy moves
- **THEN** only that node's subtree SHALL be recomputed

#### Scenario: Writing world transform
- **WHEN** script assigns a world transform directly
- **THEN** the corresponding `LocalTransform` SHALL be derived from the parent's `WorldTransform` and
  written, keeping the local value authoritative

#### Scenario: Writing world transform below a stretched parent
- **WHEN** a world transform is written to a node whose parent is turned and scaled unevenly, by no zero
- **THEN** the next propagation SHALL give the node that world transform

#### Scenario: Interpolated rendering
- **WHEN** a node is marked interpolatable and rendering occurs between simulation ticks
- **THEN** the renderer SHALL use the interpolation of the previous and current `WorldTransform`,
  and a teleport flag SHALL suppress interpolation for that frame
