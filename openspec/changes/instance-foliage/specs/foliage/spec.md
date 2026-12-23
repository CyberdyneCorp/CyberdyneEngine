## ADDED Requirements

### Requirement: Plants that share a part are drawn instanced
The depth, shadow and opaque passes SHALL draw neighbouring plants that share a part's vertices,
material and pipeline with one call. Drawing them so SHALL NOT change the picture: each plant SHALL
keep its own placement, tint, wind phase, cross-fade and motion.

#### Scenario: A crowd of unlike plants
- **WHEN** plants with different places, tints, phases and fades are drawn in wind, once instanced
  and once one call a plant
- **THEN** the colour, the motion vectors and the shadow map SHALL be the same to the bit
- **AND** the instanced frame SHALL record fewer calls and as many plants

#### Scenario: A mesh deformed for one instance
- **WHEN** one instance among several of a mesh is drawn from vertices of its own
- **THEN** it SHALL NOT be merged with the others
