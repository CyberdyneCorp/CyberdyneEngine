# editor-viewport-and-gizmos Spec Delta

## ADDED Requirements

### Requirement: A terrain edit redraws what it changed
The viewport and the terrain panel SHALL replace only the tiles an evaluation changed, and the picture
SHALL be the one drawn from the whole terrain.

#### Scenario: A hole is cut, moved and filled in
- **WHEN** a hole is cut, moved to another tile and removed
- **THEN** each picture SHALL equal the picture of the same terrain drawn from scratch

### Requirement: Brush spacing follows the brush
The least distance between a stroke's samples SHALL be a fraction of the brush's radius, and SHALL NOT
depend on the size of the terrain.

#### Scenario: The same drag on two terrains
- **WHEN** the same ten metres are dragged on a 128 m terrain and on a 1024 m terrain
- **THEN** both strokes SHALL have the same number of samples
