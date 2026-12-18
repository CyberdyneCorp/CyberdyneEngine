## ADDED Requirements

### Requirement: Shelf response
Detailed shaded water SHALL use resolved depth for visual shoaling and swash by default
(`improve-ocean-waves` gives the surf model), and SHALL leave the shore to the spectral sea
when the surf is turned off.

#### Scenario: Incoming crest
- **WHEN** a crest reaches the shelf
- **THEN** the run-up foam tapers at the shore without changing buoyancy

### Requirement: Shared detailed water contact
The detailed surface SHALL derive its foam front from the unrefracted column,
crest height and resolved foam pattern. Near the foam band the column SHALL be
measured on the bed averaged over a metre-scale disc of the refraction picture,
rejecting taps that do not continue the centre's bed: walls, a pier's face
beside a deeper bed, and points across silhouettes.

#### Scenario: Bed creased by the terrain mesh
- **WHEN** the shore's bed is the terrain's triangle mesh and two triangles meet at a crease
- **THEN** no 10 cm of a constant-column contour turns by more than a third of the crease's turn
- **AND** a tap more than one smoothing radius above or below the centre's bed point, or more than four smoothing radii from it across, is not averaged

#### Scenario: Foam sheet seen close
- **WHEN** shore or crest foam is resolved by the pixel footprint
- **THEN** it is broken into round holes at two scales instead of one smooth value
- **AND** each scale fades to its mean before its holes fall under about three pixels
- **AND** the laced coverage stays between zero and one, so a full sheet is never blended past the foam colour

#### Scenario: Moving crest between mesh samples
- **WHEN** a crest reaches a shallow wetted point between tagged vertices
- **THEN** the foam may advance between those samples and recede with the crest
- **AND** the added front vanishes at zero depth and outside the foam band

#### Scenario: Native preview moves relative to a solid
- **WHEN** a camera-relative preview moves past a fixed contact
- **THEN** the foam pattern remains in scene coordinates at a fixed simulation time
- **AND** the preview requires no wet-sand history or scripted breaker tags
