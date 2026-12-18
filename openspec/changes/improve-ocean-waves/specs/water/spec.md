## ADDED Requirements

### Requirement: Spectrum energy on the surface
The spectral surface SHALL carry the variance its spectrum reports, so that the significant
height measured from the displacement trains matches the reported significant height.

#### Scenario: Reported and drawn sea agree
- **WHEN** an ocean is built for winds of 6, 10 and 16 m/s
- **THEN** four times the root of the trains' summed variance is within 20% of the reported significant height

### Requirement: Authored swell
An Ocean SHALL accept an optional swell of height, period and direction that adds one
authoritative band to the wind sea, and SHALL refuse a swell outside its documented ranges.

#### Scenario: Swell reaches the model
- **WHEN** an Ocean document sets a 1.5 m, 12 s swell
- **THEN** the model reports the swell's deep-water wavelength and a larger significant height than the wind sea alone

### Requirement: Per-pixel detail spectrum
Detailed water SHALL add a seeded spectrum of short waves per pixel whose slopes follow the wind
sea's spectrum, whose wavelengths stand in no small rational ratio along a shared direction, and
whose trains finer than the pixel or the mesh become roughness instead of aliasing.

#### Scenario: Deterministic, spread and windward
- **WHEN** the detail trains are built twice from the same parameters and seed
- **THEN** they are identical, increase in wavelength from 0.1 m past the peak, and travel downwind on average

### Requirement: Shore surf
Detailed shaded water over a resolved bed SHALL, by default, let waves shoal, break at the
breaker index, run as a bore and run up the beach as a swash sheet, presentation only.

#### Scenario: Shoaling then breaking
- **WHEN** a crest crosses a planar beach from one and a half breaking depths to the break
- **THEN** each crest stands taller than the one offshore of it and carries no whitewater
- **AND** past the break it is no taller than the breaker index allows and is white

#### Scenario: Crests follow the bed, not its triangles
- **WHEN** the bed creases where two terrain triangles meet
- **THEN** no 10 cm of a crest turns by more than a third of the crease's turn

#### Scenario: Swash
- **WHEN** a wave reaches the beach
- **THEN** a sheet runs up no higher than the run-up and drains, and dry sand it does not reach carries no foam

#### Scenario: Coarse rings keep the spectral sea
- **WHEN** a mesh cell is too coarse to draw the breaker
- **THEN** its vertex keeps the spectral sea, with no surf foam
