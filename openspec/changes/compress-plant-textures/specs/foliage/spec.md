## ADDED Requirements

### Requirement: A plant's images are stored in block formats
A cooked plant's images SHALL be stored in block formats a desktop device samples, with their mip chains. A channel
that has no relation to the others SHALL NOT share a block's line with them. A cut-out image SHALL keep, at each mip
down to 16 texels a side, the share of texels its first level's cut-out keeps, measured on the decoded blocks.

A renderer SHALL ask the device which of the formats it samples, and SHALL draw from decoded images on a device that
lacks one of them.

#### Scenario: A distant tree from compressed leaves
- **WHEN** a leaf's image is decoded from its blocks
- **THEN** the share of texels the cut-out keeps at each mip SHALL be within 0.03 of the first level's

#### Scenario: A device that samples no block format
- **WHEN** plants are loaded on a device without one of the formats
- **THEN** the same plants SHALL be drawn from decoded images, and the game's report SHALL be the same

#### Scenario: The same source cooked twice
- **WHEN** the plants are cooked again from the same content
- **THEN** the file SHALL be the same bytes
