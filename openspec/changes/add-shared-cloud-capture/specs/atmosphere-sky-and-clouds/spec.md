## ADDED Requirements

### Requirement: A shared-field cloud capture reference
An opt-in world capture SHALL use the same weather, cloud field and simulation time as the
ground-shadow producer. The reference SHALL NOT replace the default real-time path or be
counted as real-time GPU performance evidence.

#### Scenario: The capture path is compared against the real-time dome
- **WHEN** the same seeded world take is rendered with and without the shared-field reference
- **THEN** the capture SHALL report which cloud path was used and the authoritative digests SHALL match
- **AND** the stand-in cloud shader SHALL NOT overwrite the reference dome
