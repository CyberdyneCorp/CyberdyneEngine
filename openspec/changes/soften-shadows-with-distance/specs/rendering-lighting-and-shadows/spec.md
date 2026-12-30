## ADDED Requirements

### Requirement: Shadows are as soft as their light is wide

The shadow of a sun, a spot or a point light that has a size SHALL have an edge as wide as that size and the distance
between the caster and what is shadowed make it, up to a bound given in texels of its map: sharp where the caster touches,
wider farther off. The edge SHALL follow from the map alone, with nothing that varies from pixel to pixel or from frame to
frame. A sun or a spot without a size SHALL be drawn byte-identical to the frame without the feature, with no pass,
texture or texture slot for it, and with programs that do not have its code where the backend can make two.

#### Scenario: Against rays

- **WHEN** a box on the ground and a slab over it are lit by a sun six degrees wide
- **THEN** the light in the edges of their shadows SHALL be on average within 3 per cent of what rays to every part of
  that sun give, and within 7.5 per cent for a spot and a point light 0.3 m wide

#### Scenario: The camera moves

- **WHEN** the camera moves by a part of a pixel, by centimetres or by a metre
- **THEN** no place in a soft edge SHALL change by more than 4 per cent of the light

#### Scenario: Two maps of the sun

- **WHEN** a soft edge crosses from one of the sun's maps to the next
- **THEN** it SHALL be as wide in the one as in the other

#### Scenario: A light without a size

- **WHEN** a sun or a spot has no size
- **THEN** its shadows SHALL be the bytes they were, also after a frame in which it had one
