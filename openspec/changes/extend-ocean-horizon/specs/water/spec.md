## ADDED Requirements

### Requirement: Detailed ocean horizon

The world sample SHALL extend detailed shaded water to the camera view limit within its existing mesh budget, with terrain occlusion and continuous wave phase across recentering. Compatibility rendering and authoritative queries SHALL retain their previous behavior.

#### Scenario: Elevated camera sees beyond the original patch

- **WHEN** a detailed view sees across the last displaced ring
- **THEN** the outer surface shares its edge vertices and reaches the view limit without a gap
- **AND** the sky and stars remain behind the landscape in both direct and mirrored views

#### Scenario: Camera crosses the storage grid

- **WHEN** the camera crosses a coarse cell boundary at fixed wave time
- **THEN** world positions and normals vary continuously and unresolved displacement fades to zero before the distant surface

#### Scenario: Detail disabled

- **WHEN** the sample uses default water or disables water shading
- **THEN** its previous mesh and sky projection are retained
