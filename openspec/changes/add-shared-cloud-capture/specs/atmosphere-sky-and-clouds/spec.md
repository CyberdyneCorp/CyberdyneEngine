## ADDED Requirements

### Requirement: A shared-field cloud capture reference
An opt-in world capture SHALL use the same weather, cloud field and simulation time as the
ground-shadow producer. The reference SHALL NOT replace the default real-time path or be
counted as real-time GPU performance evidence.

#### Scenario: The capture path is compared against the real-time dome
- **WHEN** the same seeded world take is rendered with and without the shared-field reference
- **THEN** the capture SHALL report which cloud path was used and the authoritative digests SHALL match
- **AND** the stand-in cloud shader SHALL NOT overwrite the reference dome

### Requirement: An experimental per-pixel GPU cloud capture
The world sample SHALL allow opting into a per-pixel GPU integration of density sampled
from the same CloudField and simulation time as the ground-shadow producer. The experimental
capture SHALL NOT change the default dome path or count as a budget result.

#### Scenario: The GPU capture is compared with both existing modes
- **WHEN** the same seeded take runs with the default dome, the CPU reference and the per-pixel GPU experiment
- **THEN** each mode SHALL be reported and render matching frame counts with no RHI validation errors
- **AND** the authoritative simulation digest SHALL stay unchanged
- **AND** the experimental draw SHALL NOT be overwritten by the default dome's cloud compute pass
