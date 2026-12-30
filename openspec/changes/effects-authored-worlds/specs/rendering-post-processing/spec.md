## ADDED Requirements

### Requirement: A world sets its own ambient occlusion

A world SHALL be able to carry one ambient occlusion, with a radius in metres and a strength, that the editor's viewport, Play and
a packaged game draw it with. It SHALL be created, edited, undone and saved as an object of the world, from the editor and over
MCP, and a number outside a field's range SHALL be refused. A world without one, or with one that is off or of no strength, SHALL
be drawn byte for byte as without the feature.

It SHALL darken the light of the sky and of the global illumination, and SHALL NOT darken the light of the sun or of a lamp. Where
global illumination lights the surfaces, its search SHALL reach no farther than a cell of the finest distance field.

#### Scenario: A corner

- **WHEN** a corner that only the sky lights is drawn with and without ambient occlusion
- **THEN** it SHALL be darker with it, and an open floor beside it SHALL be as bright as without

#### Scenario: A corner in the sun

- **WHEN** the sun shines straight into that corner
- **THEN** the picture SHALL lose no more than a quarter of the share it loses under the sky alone

#### Scenario: Off

- **WHEN** a world's ambient occlusion is off, of no strength, or taken away
- **THEN** the picture SHALL be the one of the world without it, byte for byte
