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

### Requirement: A world's colours are graded

A world SHALL be able to carry one colour grading: warmth, tint, contrast, saturation, lift, gamma, gain, and a look file of the
project. It SHALL be applied to the display-referred picture after the exposure, bloom and the tone curve, and alike by the editor's
viewport, by Play and by a packaged game. A world without one, or with one that changes nothing, SHALL be drawn byte for byte as
without the feature. What the editor draws over the world SHALL keep its colours.

A look that cannot be read, or whose table is outside the project, SHALL be named and left out by the viewport, and SHALL stop the
packaging of a game.

#### Scenario: With either exposure

- **WHEN** a world with a manual or an automatic exposure is given a warmer grade
- **THEN** its picture SHALL be warmer and SHALL keep the exposure it had

#### Scenario: A table outside the project

- **WHEN** a look names a table by a path that leaves the project
- **THEN** the picture SHALL be the one without a look, and the object SHALL be named

#### Scenario: A look is saved again

- **WHEN** the look file a world names is written while the viewport shows the world
- **THEN** the next picture SHALL be drawn with it

### Requirement: Vignette and film grain

The engine SHALL be able to darken a picture towards its corners, and to add film grain to it. Both SHALL work in the display space,
after the colour grading and before the dither.

The vignette SHALL be round in every aspect ratio. Grain SHALL be monochrome, SHALL leave black and white as they are and the mean
brightness of the picture unchanged, and SHALL be a function of the pixel and of the world's clock alone.

#### Scenario: A frame that is held

- **WHEN** a paused world is drawn twice, or a picture is taken of it
- **THEN** the grain SHALL be the same in both

#### Scenario: Time goes on

- **WHEN** a playing world is drawn a tenth of a second later
- **THEN** the grain SHALL be another

### Requirement: A world draws its scene smaller

A world SHALL be able to carry one upscaling, with a scale of each side from a half to one and a sharpness, that the editor's
viewport, Play and a packaged game draw it with. A player's own scale and sharpness SHALL go before the world's in a packaged game.
A world without one, with one that is off, or with a scale of one SHALL be drawn byte for byte as without the feature.

The interface, text, outlines and what the editor draws over the world SHALL be drawn at the picture's own extent, and picking SHALL
NOT depend on the scale. An automatic exposure SHALL meter the whole picture.

#### Scenario: Half the size

- **WHEN** a world is drawn at half its size and the camera rests
- **THEN** the picture SHALL come within one level of 255, in the mean, of the one that is drawn whole

#### Scenario: A player's choice

- **WHEN** a packaged world whose own scale is a half is started with a render scale of 100 percent
- **THEN** its scene SHALL be drawn at the picture's extent

#### Scenario: An outline

- **WHEN** a selected object is drawn in an upscaled picture
- **THEN** its outline SHALL be as wide as in one that is not, and what is in sight of it SHALL NOT be shown as hidden

### Requirement: A world's camera has a focus and a shutter

A `Camera` of a world SHALL be able to have a depth of field, with a distance and a blur in percent of the picture's height, and a motion
blur, with a share of the time between two pictures and a share of the camera's own motion. They SHALL be given, edited, undone and saved
from the editor and over its command interface. They SHALL be drawn where a world is seen through that camera: the editor's Game view,
Play and a packaged game. The view a world is edited in, and a camera without them, SHALL be drawn byte for byte as without the feature.

#### Scenario: Near and far

- **WHEN** a camera is focused on a near row of bars and then on a far one, with the scene drawn whole or upscaled
- **THEN** the row in focus SHALL keep its detail and the other SHALL lose it

#### Scenario: The view it is edited in

- **WHEN** the same world is seen from there
- **THEN** no pixel SHALL change

#### Scenario: A moving camera

- **WHEN** the camera slides past a near row of bars
- **THEN** the row SHALL be blurred, and not where only the motion of objects is asked for

### Requirement: A near thing is blurred through

A thing nearer than the focus and thinner than its own blur SHALL be spread over it, and SHALL NOT be left sharp within.

#### Scenario: A thin bar

- **WHEN** a bright bar of four pixels stands before a plane in focus, blurred by twelve
- **THEN** its middle SHALL be about as bright as beside it, and no more than the share of the blur that the bar fills
