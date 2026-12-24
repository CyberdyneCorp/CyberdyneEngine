## ADDED Requirements

### Requirement: Roads are drawn in the viewport
With the road tool chosen, a press in the viewport SHALL take hold of the nearest of a road's point, the
line of the road being edited, and the ground, in that order. It SHALL respectively move the point, put a
point in the line, and carry the road on or begin another. A press on another road's line SHALL only
choose it.

Every gesture that changes a road SHALL be one undoable transaction, made when the button comes up. The
terrain SHALL follow a point while it is dragged.

#### Scenario: Dragging a point
- **WHEN** an author drags a point of a road and releases it
- **THEN** exactly one transaction SHALL be recorded, and undoing it SHALL restore the road

#### Scenario: Cancelling a drag
- **WHEN** Escape is pressed while a point is dragged
- **THEN** the road SHALL return to where it was, and nothing SHALL be recorded

#### Scenario: Removing a point
- **WHEN** Delete is pressed over the viewport with a point of a longer road chosen
- **THEN** the road SHALL lose that point and no scene entity SHALL be deleted

#### Scenario: A road of two points
- **WHEN** an author removes a point from a road that has two
- **THEN** the road SHALL be left as it is, and the author SHALL be told why
