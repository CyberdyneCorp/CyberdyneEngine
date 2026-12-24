# editor-viewport-and-gizmos Spec Delta

## ADDED Requirements

### Requirement: The viewport draws shipped grounds
The viewport SHALL draw a layer or an unpainted ground that names a shipped material with that material's
colour, normal, roughness, occlusion and height, averaging to its declared colour at its declared repeat.
The terrain panel SHALL draw flat ground of that material in the same colour.

#### Scenario: Grass
- **WHEN** a layer names the shipped grass
- **THEN** the painted ground SHALL be green in the viewport and in the panel

### Requirement: Painting sends no layer textures
A brush stroke SHALL NOT send the textures of layers the viewport already draws.

#### Scenario: Several strokes
- **WHEN** strokes are painted on a terrain whose layers have been drawn
- **THEN** the number of layer textures sent to the device SHALL not change
