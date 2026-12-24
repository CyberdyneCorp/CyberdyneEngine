# terrain Spec Delta

## ADDED Requirements

### Requirement: An authored region is stored evaluated
The engine SHALL store an authored terrain region as its evaluated heights, material texels and holes.
Reading it back SHALL give the surface, the layers and the holes the evaluation gave, without the
modifiers it was evaluated from.

#### Scenario: Stored and read back
- **WHEN** a sculpted, painted region with a hole is stored and read back
- **THEN** its vertices, normals, triangles and texels SHALL equal the evaluated region's

#### Scenario: A stored region that is damaged
- **WHEN** the stored form is truncated, or its size does not match its samples
- **THEN** it SHALL be refused with the reason
