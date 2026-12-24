## ADDED Requirements

### Requirement: A mesh can meet layered terrain softly
A mesh standing on layered terrain SHALL be able to opt in to meeting it. Near its foot such a mesh SHALL
take on the colour, roughness and facing of the ground under it, fully where the two touch and not at all
above a set height. The upper edge SHALL be uneven and SHALL NOT follow a contour or show a line.

A mesh that does not opt in SHALL be drawn exactly as it was. So SHALL every mesh at a tier without the
effect, and on a device that draws the terrain from its bake.

The effect SHALL NOT change a mesh, a height, a collision or anything else a game decides by.

#### Scenario: Going up a rock from the ground
- **WHEN** a rock that opted in rises from the terrain
- **THEN** its surface SHALL turn from the ground's into its own without a step, and SHALL be its own above the band

#### Scenario: Under an overhang
- **WHEN** a face of the mesh looks down at the ground from within the band
- **THEN** it SHALL keep its own facing until it all but touches, and SHALL NOT be lit as ground open to the sky

#### Scenario: A tier without it
- **WHEN** the ground is drawn at the Low tier or from the bake
- **THEN** a mesh that opted in SHALL be drawn as one that did not
