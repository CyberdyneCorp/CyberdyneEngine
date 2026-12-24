## ADDED Requirements

### Requirement: Animation clips are cooked by name from a file of many
An animation cook SHALL be able to take a named clip from a source file that holds several, and SHALL
refuse, naming it, a clip the file does not hold.

#### Scenario: A motion library
- **WHEN** a cook asks for the second of a file's two clips by its name
- **THEN** the cooked clip SHALL be that one and not the first

#### Scenario: A clip that is not there
- **WHEN** a cook asks for a name the file does not hold
- **THEN** the cook SHALL fail

### Requirement: Rigify skeletons map to the humanoid profile
The importer SHALL recognise the joint names Blender's Rigify generates, with and without the prefix
of its deforming copies, as humanoid joints.

#### Scenario: A deforming copy
- **WHEN** a skeleton names a joint `DEF-upper_arm.L`
- **THEN** it SHALL map to the profile's left upper arm
