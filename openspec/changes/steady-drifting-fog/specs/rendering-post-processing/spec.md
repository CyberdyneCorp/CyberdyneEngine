## ADDED Requirements

### Requirement: The volumetric fog converges over frames without trailing

A frame's volumetric fog SHALL be able to build on the frames before it, through a history that `temporal-rendering`'s
framework declares and invalidates. The history SHALL be reprojected with the camera. It SHALL be ended everywhere by a
camera cut, a resize, a change of quality and a frame without fog, and SHALL be ended or shortened wherever the light or
the medium has changed. A camera that turns, a lamp that moves and an exposure that changes SHALL NOT end it everywhere.
The volume SHALL be the same for the same sequence of frames.

#### Scenario: Nearer to the integral

- **WHEN** a lamp's cone and a shaft of sunlight are marched for 48 frames of a still view, at low, medium or high quality
- **THEN** the picture SHALL be nearer to the single-scattering integral than one frame alone is

#### Scenario: Nothing is left behind

- **WHEN** a lamp or a fog volume moves, goes out or changes, the edge of a shadow moves, or the sun turns or fades
- **THEN** the picture SHALL nowhere be brighter or darker than the new moment's own picture by more than 3 per cent of its brightest

#### Scenario: The camera turns and walks

- **WHEN** the camera turns by one to three degrees a frame, or walks
- **THEN** the fog's history SHALL be kept
- **AND** the picture SHALL nowhere be brighter or darker than the new moment's own picture by more than 3 per cent of its brightest
- **AND** a lamp's cone at its tip SHALL be nearer to the settled picture than one frame alone is

#### Scenario: The exposure changes

- **WHEN** a manual exposure is moved in every frame, or a metered one follows the picture
- **THEN** the fog's history SHALL be kept

#### Scenario: The same picture every time

- **WHEN** the same frames are drawn after a cut, whatever was drawn before it
- **THEN** the volumes SHALL be byte-identical

### Requirement: Fog can be a mist that drifts on the wind

The global fog and each fog volume SHALL have a noise density of an authored strength, scale and speed, carried by the
world's wind. Its mean SHALL be the density of the even fog. The strength SHALL be zero until authored, and at zero the
picture SHALL be byte-identical to the even fog's. Where the mist is SHALL depend on the frame's time alone, which SHALL be
the time the world's grass and plants move by.

#### Scenario: The same moment is the same mist

- **WHEN** the same world is drawn twice at the same times
- **THEN** the two pictures SHALL be byte-identical
- **AND** at another time the banks SHALL have moved with the wind

#### Scenario: The history does not hold the mist back

- **WHEN** mist drifts at three metres a second, and at eighteen
- **THEN** the picture SHALL be nearer to the integral of that moment's medium than one frame alone is

### Requirement: A foggy sky shows no bands

A frame with volumetric fog SHALL be dithered as it is written to an eight-bit target, by a pattern that depends on the
pixel alone, whether its exposure is authored or metered. A frame without fog SHALL be byte-identical to the one drawn without the feature.

#### Scenario: A dark foggy sky

- **WHEN** a dark foggy sky is drawn
- **THEN** less than a tenth of its blocks of 16 by 4 pixels SHALL be of one colour
