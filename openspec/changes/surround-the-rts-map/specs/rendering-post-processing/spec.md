## ADDED Requirements

### Requirement: Unexplored land may show its shape
The fog of war's style SHALL have a tint for never-explored surfaces: the surface's luminance times the tint SHALL be
added to the unexplored colour. A tint of zero SHALL be the default and SHALL give the unexplored colour alone. A tint
outside 0 to 1 SHALL be refused. The host's reference shading SHALL agree with the device's.

#### Scenario: A tint
- **WHEN** a never-explored surface is shaded with a tint
- **THEN** it SHALL be the unexplored colour plus the surface's luminance times the tint, whatever its hue

#### Scenario: None
- **WHEN** the style is the default one
- **THEN** a never-explored surface SHALL be the unexplored colour

### Requirement: A resting cell is not packed again
The visibility field SHALL pack again only the cells whose levels change in a frame, and a cell that changes after a rest
SHALL be packed.

#### Scenario: Back from a rest
- **WHEN** a cell has reached its state, frames pass, and its state changes
- **THEN** its texel SHALL follow the new state
