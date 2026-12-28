## ADDED Requirements

### Requirement: A world sets its own exposure

A world SHALL be able to carry one exposure, manual by EV100 or automatic, that the editor's viewport, Play and a packaged game
draw it with. It SHALL be created, edited, undone and saved as an object of the world, from the editor and over MCP. A world
without one, or with one that is off, SHALL be drawn byte for byte as without the feature.

The setting SHALL also say how much darker than a clear noon's the sky's own light is, and that SHALL apply to the ambient light, the
drawn sky, and what fog and water take from them.

#### Scenario: Real lamps at night

- **WHEN** every light of a world and its sky are twelve stops darker and its exposure is twelve stops lower
- **THEN** the picture SHALL be the same, with clouds, fog and ocean as without

#### Scenario: The editor shows the game's picture

- **WHEN** a world has an exposure and a light
- **THEN** the Editor view SHALL draw it as a packaged game does, without a light of its own

### Requirement: Automatic exposure is reproducible

Automatic exposure SHALL adapt by the time between the frames it is given and by no measured duration, so that the same
frames at the same times are the same pictures on a slow machine and a fast one. While the frames' time stands still it SHALL NOT
adapt. The first frame of a view, and one that shows another place, SHALL be adapted to whole.

#### Scenario: A slow machine

- **WHEN** the same frames, at the same times, are drawn with a pause between them and without
- **THEN** the pictures SHALL be byte-identical

#### Scenario: Another camera

- **WHEN** the picture is seen through another camera
- **THEN** the exposure SHALL be that camera's from its second frame on, however slow the adaptation is
