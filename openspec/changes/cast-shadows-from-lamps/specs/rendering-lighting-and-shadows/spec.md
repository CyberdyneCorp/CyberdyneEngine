## ADDED Requirements

### Requirement: Point lamps are shadowed on surfaces

The frame SHALL draw shadow maps for the point lights that cast and have a size, up to 32 of them, and every surface that
receives shadows SHALL be lit by such a light only where the light reaches it: objects, terrain, plants, grass, skinned
meshes and compiled materials alike. The volumetric fog SHALL be lit by the same maps. A frame with no such light SHALL be
byte-identical to the one drawn without the feature, and SHALL have no pass, texture or texture slot for it.

Every index and count that a shader takes from a buffer SHALL be checked against a constant bound, and a lookup SHALL NOT
leave its face's tile.

#### Scenario: What stands round a lamp throws shadows all round

- **WHEN** columns stand about a casting lamp on every side
- **THEN** the ground behind each SHALL get none of its light, and the ground between them all of it

#### Scenario: No seam between two faces

- **WHEN** a lamp lights a floor, walls and a ceiling with nothing before them
- **THEN** every pixel of them further than 5 cm from where two of them meet SHALL get at least 95 per cent of its light,
  along the edges between two faces of the lamp's maps as elsewhere, and every other pixel at least 60 per cent

#### Scenario: A wall holds

- **WHEN** a wall 5 cm thick stands between a casting lamp and a room
- **THEN** the room SHALL get none of the lamp's light

### Requirement: A lamp's maps are kept while nothing moves in them

A shadow map of a lamp, and of a spot in a frame that has shadowed lamps, SHALL be drawn again only when the light, or
something that casts in the map's view, has changed, or in its turn when something in it moves by itself. A kept map SHALL
give the picture that one drawn afresh gives.

#### Scenario: A still room

- **WHEN** a second frame is drawn of a world in which nothing has changed, from the same place or another
- **THEN** no shadow map SHALL be drawn that the first frame drew

#### Scenario: Something moves

- **WHEN** an object moves from one side of a lamp to the other
- **THEN** the maps it left and the maps it came into SHALL be drawn again in that frame, and no others

#### Scenario: What casts is edited in place

- **WHEN** the terrain is sculpted, or a mesh or a material is imported again, beside a lamp that stands still
- **THEN** the next frame SHALL have the shadow of the new one, as a frame with every map drawn afresh has

### Requirement: A frame holds a village's lights

A frame SHALL be drawn with up to 256 lights.

#### Scenario: Thirty-three lamps

- **WHEN** a world has thirty-three point lights
- **THEN** its frame SHALL be drawn, lit by all of them

### Requirement: Which lamps have maps does not flicker

While no more lamps cast than there are maps, every one SHALL have one, whatever the camera does. Past that a lamp SHALL
only take another's map when it matters more by a margin, and the shadow of either SHALL fade rather than change from one
frame to the next. A casting lamp without a map SHALL light without a shadow and be reported by the name of its object.

#### Scenario: Two lamps that matter alike

- **WHEN** there is one map fewer than lamps, and the camera swings between the two that matter least
- **THEN** the map SHALL stay with the one that has it
