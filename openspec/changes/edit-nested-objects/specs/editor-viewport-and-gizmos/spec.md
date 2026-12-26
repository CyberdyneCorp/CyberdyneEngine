## ADDED Requirements

### Requirement: Manipulating an object below another
A manipulation SHALL be computed in the world and written to each object's own transform under its parent, so
that an object follows the handle and the pointer whatever its parents' placement is.

World space SHALL be the world's axes, local space the active object's as it stands in the world, and parent
space its parent's. The handles the engine draws SHALL be on the pivot and along the axes that the
manipulation uses. A scale handle SHALL be along the object's own axes, because that is what a scale changes.

An object that is below another selected one SHALL be carried by it and SHALL NOT be moved again. Snapping
SHALL apply in the world.

#### Scenario: Below a turned parent
- **WHEN** a user drags the X arrow of an object whose parent is turned, in world or in local space
- **THEN** the object SHALL move along the arrow that is drawn, by as much as the pointer does

#### Scenario: A parent and its child are selected
- **WHEN** both are dragged
- **THEN** the child SHALL keep its place under the parent, and one undo SHALL put both back exactly
