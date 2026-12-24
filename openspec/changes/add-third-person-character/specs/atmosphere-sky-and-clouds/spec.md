## MODIFIED Requirements

### Requirement: Sky irradiance is reused while its inputs hold
The ambient irradiance a frame takes from the sky SHALL be integrated again only when what it
depends on changes — the atmosphere's parameters, the eye's position in the planet's frame or the
sun's direction — and SHALL otherwise be the previous frame's value, exactly. The atmosphere and the
sun SHALL be compared exactly. The eye SHALL be allowed to move a distance over which the irradiance
changes by less than 0.1%, measured from where the irradiance was integrated and not from the last
frame, and the sky's radiance table SHALL be kept over the same distance. A frame SHALL report
whether it reused the irradiance.

#### Scenario: A still sky is not integrated again
- **WHEN** two frames are assembled with the same atmosphere, the same eye height and the same sun
- **THEN** the second SHALL reuse the first's irradiance, bit for bit, and say so

#### Scenario: A camera follows a walker over a hill
- **WHEN** the eye climbs three metres over fifty frames under a still sun
- **THEN** no frame SHALL integrate the irradiance or rebuild the sky's table

#### Scenario: A moving input integrates
- **WHEN** the eye climbs past the allowed distance or the sun moves between two frames
- **THEN** the second SHALL integrate the irradiance again, and its value SHALL be the one a fresh
  frame integrates
