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
