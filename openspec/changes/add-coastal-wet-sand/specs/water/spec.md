## ADDED Requirements
### Requirement: Coastal fixture wet sand
The detailed coastal fixture SHALL optionally darken contacted sand with bounded visual history independent of gameplay.
#### Scenario: Retreat
- **WHEN** a displaced wave clears previously covered terrain
- **THEN** residual darkening fades in presentation time without new per-frame allocations
#### Scenario: Disabled
- **WHEN** wet sand is disabled
- **THEN** terrain retains its existing shading
