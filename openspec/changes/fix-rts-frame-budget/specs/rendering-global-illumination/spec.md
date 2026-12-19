# Spec Delta

## ADDED Requirements

### Requirement: A material change leaves the distance field
A change to a material's emission or reflectance that moves no surface SHALL invalidate the
surface cache pages and probes it lights. It SHALL NOT invalidate or re-solve any distance-field
brick, because the field records where surfaces are and the change moved none of them.

#### Scenario: A beacon is put out
- **WHEN** an emissive material in the level changes its emission in place
- **THEN** the invalidation SHALL re-gather the surface pages it lights, and SHALL report zero distance-field bricks invalidated or solved
