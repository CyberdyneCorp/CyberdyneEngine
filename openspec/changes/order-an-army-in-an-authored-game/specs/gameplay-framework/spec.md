# gameplay-framework Spec Delta

## ADDED Requirements

### Requirement: An authored game has the pointer
A behaviour of an authored world SHALL read where the pointer is in the picture its camera draws, and SHALL be
able to cast a ray through it, both in the editor's Play mode and in the package, whatever the size of the
window round the picture.

#### Scenario: A picture smaller than its window
- **WHEN** the picture is drawn with bars at its sides and the pointer is over the middle of the picture
- **THEN** the behaviour SHALL read the middle of its viewport

### Requirement: An authored game draws an interface
A behaviour of an authored world SHALL be able to create interface elements, which SHALL be drawn over the game's
picture and SHALL take the pointer from the world where they are. Elements made by one run of Play SHALL NOT
be there in the next.

#### Scenario: The pointer over a panel
- **WHEN** the pointer is over an element the game made
- **THEN** the behaviour SHALL be told that it is over the interface

### Requirement: An authored game marks what is selected
A behaviour of an authored world SHALL be able to outline an entity, in Play and in the package, and the
outline SHALL follow every mesh below that entity.

#### Scenario: A posed character
- **WHEN** a behaviour highlights a node drawn by a posed character
- **THEN** the character SHALL be outlined as it is posed

### Requirement: A strategy game is a project
The repository SHALL hold a strategy game that is an editor project with no program of its own, played by
Play mode and as a package.

#### Scenario: An army is sent through a pass
- **WHEN** a recorded hand draws a box round two hundred soldiers and orders them past a ridge
- **THEN** all two hundred SHALL be selected and all SHALL arrive
- **AND** a second run SHALL give the same digest over every tick, and so SHALL Play mode
