## ADDED Requirements

### Requirement: Bounded shore spray
The detailed swash fixture SHALL emit at most 384 short-lived droplets when spray is enabled.

#### Scenario: Weak or expired break
- **WHEN** the crest falls below the emission threshold and existing bursts expire
- **THEN** no droplet remains and the authoritative water query is unchanged
