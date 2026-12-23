# editor-viewport-and-gizmos Spec Delta

## ADDED Requirements

### Requirement: Terrain is brushed in the viewport
The viewport SHALL let an author apply every terrain brush tool by dragging on the terrain. Each
sample SHALL lie where the pointer's ray meets the surface the engine evaluated, on slopes and at
edges alike. A drag SHALL record the same command as the terrain panel's own field, as one undoable
transaction. A stroke SHALL NOT begin where the ray meets no ground, including through a hole.

#### Scenario: A drag over a hill
- **WHEN** an author drags the raise tool across a slope and releases
- **THEN** the stroke's samples SHALL lie on the slope under the pointer, and exactly one transaction SHALL be recorded

#### Scenario: A press on nothing
- **WHEN** the press misses the terrain or passes through a hole to nothing
- **THEN** no stroke SHALL begin, and no transaction SHALL be recorded

### Requirement: The terrain brush shows its reach
While the brush is armed and the pointer is over the terrain, the viewport SHALL draw the brush's
radius and the start of its falloff on the ground, following its shape, and SHALL omit the parts that
are past the edge or behind nearer ground.

#### Scenario: Hovering a slope
- **WHEN** the pointer rests on sloping ground with the brush armed
- **THEN** the ring SHALL follow the slope rather than lie flat

### Requirement: The terrain brush yields to other viewport input
An armed brush SHALL take only a plain primary drag. Gizmo handles, an armed one-shot pick,
modified selection clicks, and camera navigation on any other button or with a modifier SHALL keep
their meaning, and disarming the brush SHALL restore selection. A press on a control drawn over the viewport SHALL NOT reach the viewport.

#### Scenario: Dragging a gizmo handle
- **WHEN** the brush is armed and the author drags a gizmo handle
- **THEN** the handle SHALL move the selection, and no stroke SHALL begin

### Requirement: An interrupted terrain stroke ends
When a terrain stroke's release cannot arrive, because the window lost the focus or the button came up
unseen, the viewport SHALL end the stroke at once and record it once.
Cancelling a stroke SHALL restore the ground and record nothing.

#### Scenario: The window loses the focus
- **WHEN** the window loses the focus during a stroke
- **THEN** the stroke SHALL be recorded as one transaction, and later pointer movement SHALL NOT extend it
