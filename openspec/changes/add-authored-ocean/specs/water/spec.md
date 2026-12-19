## ADDED Requirements

### Requirement: Authored ocean settings

The editor SHALL save one global Ocean per world. A game SHALL be able to read those authored sea parameters without depending on editor or sample code. An absent Ocean SHALL preserve the consumer's default behavior.

#### Scenario: A game uses the designer's sea

- **WHEN** a designer creates and saves an Ocean with a sea level and sea state
- **THEN** a game reading the world can use those same values with the existing spectral model

### Requirement: Optional short-wave detail

The world renderer SHALL filter opt-in surface ripples by pixel footprint. The additional detail SHALL affect surface shading only.

#### Scenario: Surface detail does not change gameplay

- **WHEN** a developer changes only the visual ripple amount
- **THEN** the simulation and the results of authoritative water queries are unchanged

#### Scenario: The fine ocean ring meets the coarse ring

- **WHEN** the opt-in ocean mesh changes resolution
- **THEN** the fine boundary vertices SHALL lie on the displaced coarse boundary
- **AND** the authoritative water model SHALL not depend on the choice of visual resolution

### Requirement: Authored ocean material

An Ocean SHALL support visual-only material settings with backward-compatible defaults.

#### Scenario: Material controls affect rendering without changing the ocean simulation

- **WHEN** an enabled Ocean specifies absorption, scattering, clarity, roughness bias or caustic strength
- **THEN** CyberWater SHALL reject an authored value outside its finite range
- **AND** the world sample SHALL resolve those settings into its water material without changing waves, weather or buoyancy
- **AND** an Ocean that omits all five settings SHALL retain the existing clear-water appearance
