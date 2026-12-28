## ADDED Requirements

### Requirement: Point and spot lights scatter in the volumetric fog

Every point, spot and emitter light that reaches a froxel SHALL scatter in it, with the range, the cone, the colour and the
intensity that its surfaces are lit with. The lights SHALL be taken from the frame's own cluster lists, and the walk
SHALL have a constant bound that no value read from a buffer can raise. A frame without fog SHALL be byte-identical to
the one drawn without the feature.

#### Scenario: The clusters lose no lamp

- **WHEN** a fog is lit by a point and a spot light
- **THEN** every froxel SHALL hold what a march over all the lights gives it, within 0.2 per cent of the brightest froxel

#### Scenario: A lamp glows in the air

- **WHEN** a point lamp stands in a fog with nothing behind it
- **THEN** the picture SHALL be brighter at the lamp than without it, and less so away from it

### Requirement: Spot lights are shadowed in the volumetric fog

The frame SHALL draw a shadow map for each of the casting spot lights in the picture that matter most, up to eight, and
the fog in such a light's cone SHALL be lit only where the light reaches it. An object SHALL cast in the map whether or
not the camera sees it. Drawing the maps SHALL NOT change what the directional light's shadow map holds.

#### Scenario: A shadowed spot shines through fog

- **WHEN** an object stands in the cone of a casting spot light in fog
- **THEN** at least 95 per cent of the froxels wholly behind it SHALL hold less than a tenth of the light's scattering
- **AND** at least 95 per cent of the cone's froxels in the open SHALL hold more than nine tenths of it

#### Scenario: More spots than maps

- **WHEN** more than eight casting spots are in the picture
- **THEN** the eight most important SHALL have maps, and the rest SHALL light the fog without a shadow
