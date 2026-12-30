## ADDED Requirements

### Requirement: Spot lights are shadowed on surfaces

The frame SHALL draw a shadow map for each of the casting spot lights in the picture that matter most, up to eight, whether
or not there is fog, and every surface that receives shadows SHALL be lit by such a light only where the light reaches it.
That SHALL hold for objects, terrain, plants, grass, skinned meshes and compiled materials alike. A frame with no casting
spot in it SHALL be byte-identical to the one drawn without the feature, and SHALL have no pass for it.

Every index and count that the shader takes from a buffer SHALL be checked against a constant bound, and a lookup SHALL
NOT leave its light's tile.

#### Scenario: What stands in the light throws a shadow

- **WHEN** an object covers half of a casting spot's cone and there is no fog
- **THEN** the ground behind it SHALL get none of the light, and the ground beside it all of it

#### Scenario: A surface does not shadow itself

- **WHEN** a flat surface with nothing before it is lit at any slope from 0 to 85 degrees, from 2 to 20 metres
- **THEN** every pixel of it SHALL get at least 95 per cent of the light

#### Scenario: A shadow is attached

- **WHEN** a block stands on the ground in a casting spot's light
- **THEN** its shadow SHALL begin at its foot, with no line of light between them

#### Scenario: An edge does not crawl

- **WHEN** the camera moves and the light and its casters do not
- **THEN** a shadow's edge on the ground SHALL stay within a quarter of a map texel of one place, without temporal
  accumulation

#### Scenario: More spots than maps

- **WHEN** more than eight casting spots are in the picture
- **THEN** the eight most important SHALL have maps, and each other SHALL light without a shadow and be reported by the name
  of its object
