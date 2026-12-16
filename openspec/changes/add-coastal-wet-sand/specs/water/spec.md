## ADDED Requirements
### Requirement: Coastal fixture wet sand
The detailed coastal fixture SHALL optionally darken contacted sand with bounded visual history independent of gameplay.
#### Scenario: Retreat
- **WHEN** a displaced wave clears previously covered terrain
- **THEN** residual darkening fades in presentation time without new per-frame allocations
#### Scenario: Disabled
- **WHEN** wet sand is disabled
- **THEN** terrain retains its existing shading

#### Scenario: Between displaced ring segments
- **WHEN** visual runup deforms a fine ring at a coarse junction
- **THEN** the shared edge SHALL remain watertight without adding geometry
#### Scenario: At the waterline
- **WHEN** the detailed wet-sand fixture is viewed downward through the surface toward the bed
- **THEN** the shallow water film SHALL fade into the lit beach while retaining foam coverage
