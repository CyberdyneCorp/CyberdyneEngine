# editor-viewport-and-gizmos Spec Delta

## ADDED Requirements

### Requirement: Foliage is painted in the viewport
The viewport SHALL let an author paint and erase a chosen plant species, or grass, by dragging on the
terrain, with the terrain brush's ring, radius and falloff. The plants SHALL appear while the stroke is
being made. A drag SHALL record one undoable transaction, and cancelling it SHALL restore the foliage and
record nothing.

#### Scenario: Painting fir trees on a hill
- **WHEN** an author picks a species, drags across a hill and releases
- **THEN** plants SHALL stand under the stroke, and exactly one transaction SHALL be recorded

#### Scenario: Cancelling
- **WHEN** a foliage stroke is cancelled before its release
- **THEN** the viewport SHALL show the foliage as it was, and no transaction SHALL be recorded

### Requirement: The viewport draws painted foliage
The viewport SHALL draw painted plants with the forward foliage path, cut-out leaves, shadows and levels
of detail included, and painted grass as blades. Painted foliage SHALL NOT be selectable as entities.
When more plants are in view than the viewport can hold it SHALL draw the nearest and report how many it
left out.

#### Scenario: Clicking on a painted tree
- **WHEN** an author with no brush armed clicks on a painted tree
- **THEN** the selection SHALL be what it would be without the tree
