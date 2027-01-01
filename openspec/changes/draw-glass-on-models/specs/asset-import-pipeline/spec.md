## ADDED Requirements

### Requirement: See-through materials of a model

The glTF importer SHALL carry `alphaMode: BLEND` with the alpha of the base colour's factor and texture, and
`KHR_materials_transmission` with its factor and its texture. The FBX and OBJ importers SHALL carry an opacity between 0
and 1 where the file says one. An opacity of 0 SHALL be read as solid, since exporters write it for "not said".

A record that says so SHALL be written for such a material alone; every other SHALL cook to the bytes it had. A record
written before SHALL be read as solid.

#### Scenario: A model with a window

- **WHEN** a glTF has a wall and a pane whose material is blended or transmits
- **THEN** the pane's cooked material SHALL be see-through, the wall's SHALL be the bytes it was, and the report SHALL NOT
  name either

#### Scenario: A model that was imported before

- **WHEN** a world holds a blended material cooked before see-through materials were carried
- **THEN** it SHALL be drawn solid, as it was, until its model is imported again

#### Scenario: What is not carried

- **WHEN** a material has a volume or an index of refraction, or both an alpha mode and a transmission texture
- **THEN** the report SHALL name it, and the rest SHALL be imported
