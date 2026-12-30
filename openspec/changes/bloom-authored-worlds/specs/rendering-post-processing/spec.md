## ADDED Requirements

### Requirement: A world sets its own bloom

A world SHALL be able to carry one bloom, with an intensity, a threshold in stops above the picture's white, and a scatter, that
the editor's viewport, Play and a packaged game draw it with. It SHALL be created, edited, undone and saved as an object of the
world, from the editor and over MCP, and a number outside a field's range SHALL be refused with the range. A world without one, or
with one that is off or of no intensity, SHALL be drawn byte for byte as without the feature.

The threshold SHALL follow the exposure the picture is drawn at, manual or automatic, and an automatic exposure SHALL be metered from
the picture without its glow. Selection outlines, interfaces and debug views SHALL NOT glow.

#### Scenario: The same lamp by night and by day

- **WHEN** every light of a world is some stops brighter and its exposure is as many stops lower
- **THEN** the glow in the picture SHALL be the same

#### Scenario: Automatic exposure

- **WHEN** a bloom is added to a world with an automatic exposure
- **THEN** the metered exposure SHALL NOT change

#### Scenario: A selected object

- **WHEN** an object of a world with a bloom is outlined
- **THEN** the picture SHALL differ from the one without the outline only where the outline is drawn

#### Scenario: Another size of picture

- **WHEN** the same world is drawn at another size, odd and tiny ones included
- **THEN** it SHALL be drawn, and the widest glow SHALL be about the same share of the picture's height

### Requirement: A glow does not pulse

A bloom chain SHALL be able to keep the glow of a light a few texels across steady while the camera moves, by blending its first
level with the last frame's along the motion vectors. What it keeps SHALL NOT outlast the light nor hold back the glow of one that
appears, and SHALL be dropped when the view is of another place. A caller that asks for no history SHALL have the chain without it.

#### Scenario: A far lamp before the night sky

- **WHEN** the camera turns past a lamp three texels across
- **THEN** its glow SHALL NOT change by more than an eighth of itself from one frame to the next

#### Scenario: A lamp is switched on

- **WHEN** a lamp is switched on, or what hid it is gone, from one frame to the next
- **THEN** its glow in that frame SHALL be at least three quarters of what it settles at

#### Scenario: The lamp leaves the picture

- **WHEN** the camera turns away from a bright lamp in one frame
- **THEN** nothing of the glow SHALL remain in the next picture

### Requirement: Bloom of light the colour format cannot hold

The chain SHALL take a scene colour that is infinite or no number as the brightest the format holds, and SHALL NOT write either to a
texel that had a finite colour.

#### Scenario: One infinite texel

- **WHEN** one texel of the scene is infinite
- **THEN** every other texel of the bloomed picture SHALL be finite and no darker than it was
