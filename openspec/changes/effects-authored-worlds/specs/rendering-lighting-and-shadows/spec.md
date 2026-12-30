## ADDED Requirements

### Requirement: A world sets its own contact shadows

A world SHALL be able to carry one contact shadow setting, with a length in metres and a strength, that the editor's viewport, Play
and a packaged game trace the sun's shadow in the frame's depth with. It SHALL be created, edited, undone and saved as an object of
the world. A world without one, with one that is off or of no strength, or without a sun that casts shadows, SHALL be drawn byte
for byte as without the feature.

What a shadow map darkens already SHALL NOT be darkened again, and no surface SHALL become lighter.

#### Scenario: The foot of a thin step

- **WHEN** the sun shines across a step too low for the shadow map to tell from the floor, from several places of the camera
- **THEN** the floor at its foot SHALL be in shadow from each of them

#### Scenario: Inside a shadow

- **WHEN** a surface is in the shadow map's shadow
- **THEN** contact shadows SHALL NOT change it

### Requirement: The strength and the end of a contact trace

The contact shadow pass SHALL take a strength, which is how much of the light its darkest shadow takes, and a share of its largest
distance over which the shadow fades out. With a strength of one and no share it SHALL give the trace it gave without either.

#### Scenario: Half as strong

- **WHEN** the same scene is traced at a strength of one and of a half
- **THEN** each texel SHALL lose half as much light at the second

### Requirement: A world has decals

A world SHALL be able to carry decals, each an object whose transform is the box it paints, with an image, a colour, a roughness, an
opacity, an angle and a distance at which it is gone, and an order. The editor's viewport, Play and a packaged game SHALL draw them
alike, on the terrain and on meshes. A world without one that is shown SHALL be drawn byte for byte as without the feature.

What a skeleton poses, and what it wears, SHALL take a decal only when the decal asks for it.

The editor SHALL show the box of the selected decal and a mark where each is, which selects it when clicked. An image that cannot be
read, or a text that is no image's identity, SHALL be named, and the decal not drawn.

#### Scenario: A picture on the ground

- **WHEN** a decal with an image lies on the ground, and is then turned a quarter
- **THEN** the image SHALL be there upright, and then turned, and no pixel outside its box SHALL change

#### Scenario: The foot of a wall

- **WHEN** the box of a decal on the ground reaches a wall
- **THEN** the wall SHALL NOT be painted

#### Scenario: Two in one place

- **WHEN** two decals overlap
- **THEN** the one of the higher order SHALL be on top, whichever object is first

#### Scenario: A character

- **WHEN** a character stands in the box of a decal
- **THEN** it SHALL be painted only if the decal is `on_characters`

### Requirement: A playing game leaves marks on an authored world

A game played in an authored world SHALL be able to place decals by the name of a `Decal` of that world, shown or not, through the
game interface. There SHALL be at most a fixed number at a time, of which the least important and then the oldest go first. They
SHALL NOT be part of what a game saves, nor change what it simulates, and a world that starts over SHALL have none.

#### Scenario: More than there is room for

- **WHEN** a game places ten more marks than fit
- **THEN** the ten oldest SHALL be gone, a mark of more importance SHALL still be there, and the state of the game SHALL be that of
  one that placed none
