## ADDED Requirements

### Requirement: The forward path shades with a standard material's maps
The forward path SHALL sample the standard material's normal, occlusion-roughness-metalness and
emission textures where a material binds them, for rigid and skinned geometry, without requiring the
mesh to carry tangents. A material that binds none SHALL shade as its factors alone say.

#### Scenario: A normal map turns the surface
- **WHEN** a flat surface binds a normal map that leans along +U and is lit from that side
- **THEN** it SHALL be brighter than when lit from the opposite side

#### Scenario: Roughness, metalness and occlusion
- **WHEN** a surface binds an occlusion-roughness-metalness map
- **THEN** each channel SHALL change the shading as the matching factor would

#### Scenario: No maps
- **WHEN** a material binds no normal map
- **THEN** the shading normal SHALL be the interpolated vertex normal
