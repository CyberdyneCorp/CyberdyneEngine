## ADDED Requirements

### Requirement: An authored world's fog is lit by the light its surfaces are

Where the global illumination lights the surfaces of an authored world's frame, the frame's volumetric fog SHALL take its
indirect light from the radiance cache in the place of the flat ambient light, and SHALL never take both. Where it does
not, the fog SHALL have the ambient light, and the frame SHALL be byte-identical to one drawn without the feature. The
editor's viewport, Play and a packaged game SHALL draw the same fog.

#### Scenario: Red before a red wall

- **WHEN** a lamp lights a red wall, and fog that the lamp's own light does not reach stands before it
- **THEN** the fog SHALL be redder and brighter than with the lamp out
- **AND** the fog behind another wall SHALL gain less than a twentieth of that, four metres from it

#### Scenario: Nothing is counted twice

- **WHEN** a world that throws no light back stands in the open under an even sky
- **THEN** its fog SHALL be as bright with the global illumination as without
- **AND WHEN** every wall of a closed room sends out E and throws back a share a of what arrives
- **THEN** the light in the fog SHALL be E / (1 - a) within half a per cent

#### Scenario: Worlds the global illumination does not light

- **WHEN** a world has no "Global Illumination" node, or has one in mode `none`, `baked` or `probe`
- **THEN** its picture SHALL be byte-identical to the one drawn without the feature

#### Scenario: The history

- **WHEN** the global illumination runs on in a room where nothing changes, or its light is dimmed
- **THEN** the fog's history SHALL be kept
- **AND WHEN** the global illumination is taken away
- **THEN** the next frame SHALL have none of its light

#### Scenario: A packaged game

- **WHEN** a world with fog and global illumination is packaged
- **THEN** the game's picture SHALL be that of the editor's viewport, in every pixel
