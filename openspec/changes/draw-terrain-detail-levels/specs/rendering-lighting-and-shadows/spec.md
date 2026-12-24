## ADDED Requirements

### Requirement: A caster outside the picture casts into it
A frame given the view its shadow map is drawn from SHALL draw into that map the casters inside the
light's volume that can shadow the picture, including those the camera does not see, and SHALL NOT
draw the unseen ones in any other pass.

#### Scenario: A hill behind the camera
- **WHEN** a low sun stands behind a hill that is outside the picture
- **THEN** the hill's shadow SHALL fall on the ground inside the picture

#### Scenario: No shadow view is given
- **WHEN** a frame does not give the view
- **THEN** its draws SHALL be what they were without this requirement
