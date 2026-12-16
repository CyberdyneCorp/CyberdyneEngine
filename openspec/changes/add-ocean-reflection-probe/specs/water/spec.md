## ADDED Requirements

### Requirement: Directional fallback for rough planar ocean reflections

The opt-in ocean renderer SHALL retain a valid nearby planar reflection and blend toward scene-linear directional sky radiance where the planar lookup leaves the viewport or represents distant rough water. It SHALL NOT change authoritative displacement or the legacy rendering path.

#### Scenario: A rough reflection leaves the screen

- **GIVEN** an opt-in ocean, a frame sky probe, and a displaced planar read near the edge of the viewport
- **WHEN** the read loses planar coverage or rough distant water requires a low-frequency source
- **THEN** the water SHALL blend in the current sky probe without replacing nearby, reliable planar silhouettes

#### Scenario: The fallback is disabled

- **GIVEN** the compatibility path or a capture with sky probe disabled
- **WHEN** the sample draws water
- **THEN** it SHALL use its existing reflection composition without the new probe
