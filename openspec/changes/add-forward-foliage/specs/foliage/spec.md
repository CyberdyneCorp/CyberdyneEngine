## ADDED Requirements

### Requirement: Foliage surfaces are cut out alike in every pass
A foliage surface with an alpha cutoff SHALL be cut out in the depth, shadow and opaque passes from
the same alpha, so what is seen, what is occluded and what is shadowed agree. The cut-out SHALL NOT
add cost to a surface that has none. The share of a cut-out that is solid SHALL be kept as it is
drawn smaller, through its mips and where its detail is thinner than a pixel.

#### Scenario: A leaf and its shadow
- **WHEN** a card with a hole in its alpha is drawn between a light and a floor
- **THEN** the hole SHALL be the same share of the card on screen and in the shadow map

#### Scenario: Needles thinner than a pixel
- **WHEN** a card a quarter covered by needles is drawn so that several fall in one pixel
- **THEN** about a quarter of the card SHALL remain once jittered frames are averaged

### Requirement: Leaves have two sides and light comes through them
A leaf SHALL be drawn from behind as well as in front, shaded with the normal of the side that is
seen. Light arriving on the far side SHALL come through in proportion to the material's
transmission, and SHALL NOT come through a surface that declares none.

#### Scenario: A leaf seen from behind
- **WHEN** a leaf is seen from behind and then turned round
- **THEN** both SHALL be shaded alike

#### Scenario: The sun behind a leaf
- **WHEN** the sun is behind a leaf that transmits and one that does not
- **THEN** only the first SHALL be brighter for it, in its transmission's colour

### Requirement: A plant's levels cross-fade without a gap
While a plant passes from one level to another both SHALL be drawn with complementary masks in the
depth and shadow passes, so together they cover each pixel once. Motion vectors SHALL include the
wind's displacement at both frames, and still air SHALL displace nothing.

#### Scenario: Half way between two levels
- **WHEN** a plant is part way through a cross-fade
- **THEN** no pixel both levels cover SHALL be drawn by both or by neither

#### Scenario: A plant in the wind
- **WHEN** the wind moves a plant between two frames
- **THEN** its motion vectors SHALL be the difference of the two displacements
