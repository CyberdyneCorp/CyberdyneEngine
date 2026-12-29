## ADDED Requirements

### Requirement: Drawing an imported material
The authored frame SHALL draw a cooked standard material with its base colour, normal, packed occlusion,
roughness and metallic, and emissive maps, in the viewport, in Play and in a packaged game alike.

A masked material SHALL be cut out at its cutoff in the depth, shadow and opaque passes. A two-sided one SHALL
be drawn from both sides, with the normal turned towards the viewer. A clamped or mirrored map SHALL be sampled
so, whatever the frame's one sampler does. A material that needs none of these SHALL be drawn with the frame's
own pipelines. On a device these pipelines are not built for, the material SHALL be drawn with the frame's own.

#### Scenario: The game and the viewport agree
- **WHEN** a world with a textured model is packaged
- **THEN** the game's picture SHALL be the viewport's, texel for texel

#### Scenario: A cut-out casts its own shadow
- **WHEN** a masked material has holes
- **THEN** light SHALL pass through them, and what stands behind SHALL be seen

#### Scenario: More textures than the frame holds
- **WHEN** a world names more textures than the frame has slots for
- **THEN** the materials beyond SHALL be reported by object, and the rest of the world SHALL be drawn

#### Scenario: Two models hold the same image
- **WHEN** textures of the same bytes are named by different models
- **THEN** the device SHALL hold one of them, and so SHALL the package

#### Scenario: A sheet in the sun
- **WHEN** a two-sided surface with no thickness is lit
- **THEN** it SHALL NOT shade itself, and it SHALL cast a shadow

### Requirement: Taking up an import made again
The viewport SHALL draw a cooked material or texture that was written again since it was read, without being
restarted.

#### Scenario: A texture is edited while the viewport is open
- **WHEN** a model on screen is imported again after its image changed
- **THEN** the viewport SHALL show the new image
