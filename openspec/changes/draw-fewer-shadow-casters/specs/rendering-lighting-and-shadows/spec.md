## ADDED Requirements

### Requirement: Shadow work that nobody sees
A shadow map of an authored world SHALL NOT be drawn with casters whose shadow nobody reads from that map, nor with casters
whose shadow is smaller than one of its texels. A sun's map SHALL also leave out casters whose shadow is smaller than a pixel
wherever it may fall. Leaving a caster out because nobody reads its shadow SHALL NOT change the picture.

What a lamp's or a spot's map leaves out SHALL NOT depend on the camera, since the map is kept while the camera moves.

A mesh of many triangles SHALL be drawn into a map with fewer of them where the difference is no more than a texel of the map. A
caster that is cut out by a texture SHALL keep its own triangles.

Opaque casters SHALL be drawn with no fragment stage, and the maps SHALL have no colour attachment.

#### Scenario: A caster near the camera and the map of the whole world
- **WHEN** every place a caster's shadow can reach reads a finer map
- **THEN** the caster SHALL be left out of the coarser one, and the picture SHALL be byte for byte what it is with it

#### Scenario: Pebbles from high above
- **WHEN** a caster is smaller than a pixel wherever its shadow may lie
- **THEN** no map of the sun SHALL be drawn with it

#### Scenario: The camera moves and the lamps stand
- **WHEN** the camera moves and neither a lamp nor anything about it does
- **THEN** the lamp's maps SHALL hold the same casters, and SHALL NOT be drawn again

#### Scenario: Distant characters
- **WHEN** a character of thousands of triangles casts into a map whose texels are wider than its details
- **THEN** it SHALL be drawn there with fewer triangles, from the vertices it was posed to for the picture
- **AND** parts that different joints move SHALL NOT be joined
