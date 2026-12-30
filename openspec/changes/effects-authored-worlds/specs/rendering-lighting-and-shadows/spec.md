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
