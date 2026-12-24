## ADDED Requirements

### Requirement: Terrain layer textures are block compressed
A terrain layer's colour, normal, and roughness with occlusion and height SHALL be sent to the device block
compressed with their full mip chains, where the device samples the formats. Only colour SHALL be decoded
from sRGB. Where the device does not sample them, the layer SHALL be drawn from uncompressed textures and
the ground SHALL look the same but for detail.

#### Scenario: A device without the formats
- **WHEN** the same ground is drawn with block compression and without
- **THEN** the pictures SHALL differ by less than 1.5 of 255 on average
- **AND** the uncompressed textures SHALL take less than twice the memory of the compressed

#### Scenario: One map, two devices
- **WHEN** a map is loaded with its blocks kept and with them decoded
- **THEN** its digest SHALL be the same

### Requirement: Cooked terrain layers do not depend on the machine
The bytes a cook writes for a terrain layer's textures SHALL depend on its source alone, and SHALL NOT depend
on the compiler, the C library or the processor.

#### Scenario: Another machine cooks the map
- **WHEN** the same layers are cooked on two platforms
- **THEN** their textures SHALL have the same digest

### Requirement: Ground keeps its detail at a slant
Ground drawn at the highest tier SHALL be filtered along the direction it recedes in, up to what the device
offers. A frame that does not ask for it SHALL be drawn as before.

#### Scenario: Standing on gravel
- **WHEN** gravel is drawn from 1.5 m above it, looking ahead
- **THEN** it SHALL have at least one and a half times the detail it has with one sample a pixel

### Requirement: A layer's texture does not visibly repeat
At the highest tier, ground SHALL read a layer's texture at an offset and a turn that change from cell to
cell, with no edge where cells meet. Its normals SHALL keep the direction the relief has in the world. A
layer that declares a pattern SHALL be read where it lies.

#### Scenario: Two cells meet
- **WHEN** the surface is evaluated in small steps across the edge of a cell
- **THEN** no step SHALL differ from the last by more than the steps inside a cell do

#### Scenario: A turned cell
- **WHEN** a texture of one constant slope is drawn in cells of different turns
- **THEN** the normal SHALL be the slope of the height the cell shows, in the ground's own axes
