## ADDED Requirements

### Requirement: Optional underwater view in the world sample

The world sample SHALL opt into a diving presentation with depth-dependent water absorption and
in-scattering derived from the water body. It SHALL keep dive rendering separate from authoritative
water displacement and foam simulation.

#### Scenario: Cross the water surface in one take

- **WHEN** the world sample captures a shoreline dive
- **THEN** the rendered camera SHALL move above and below the water and report an intermediate submerged fraction
- **AND** submerged eye rays SHALL integrate extinction and in-scattering over their path in water
- **AND** a submerged view of the surface SHALL use refraction and angle-dependent reflection
- **AND** the authoritative digest SHALL equal the digest of the same simulation without the dive.
