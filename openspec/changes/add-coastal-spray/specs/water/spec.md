## ADDED Requirements

### Requirement: Bounded shore spray
The detailed swash fixture SHALL emit at most 384 short-lived droplets when spray is enabled.

#### Scenario: Droplet near the camera
- **WHEN** a droplet is emitted close to the eye
- **THEN** it subtends at most 0.004 radians and is lit from above like the foam it left

#### Scenario: Weak or expired break
- **WHEN** the crest falls below the emission threshold and existing bursts expire
- **THEN** no droplet remains and the authoritative water query is unchanged
