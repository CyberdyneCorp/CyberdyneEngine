# gameplay-framework Spec Delta

## ADDED Requirements

### Requirement: The strategy game is heard
The strategy game SHALL have sounds for blows, shots, arrows that hit, deaths, digging, felling, building, a building
that falls, a building finished, a unit trained, an attack that the player does not see, the buttons and the orders, and
music for the match and for its end. Each SHALL come from where it happens, as the camera has it. The player's volumes
for effects and for music SHALL hold for them.

#### Scenario: A battle
- **WHEN** two hundred units fight in the picture
- **THEN** swords, bows, arrows and deaths SHALL be heard, and no more voices at once than each kind has

#### Scenario: Refused
- **WHEN** the player asks for something that is refused
- **THEN** the sound that confirms an order SHALL NOT be heard

#### Scenario: Turned down
- **WHEN** the player's volumes for effects and music are zero
- **THEN** the device SHALL be given silence

### Requirement: Sound does not change the game
What happens in the strategy game SHALL be the same with a sound device and without one, and SHALL NOT follow from which
sounds were played.

#### Scenario: With and without
- **WHEN** the same battle is played with a sound device and with none
- **THEN** the state after each step SHALL be the same

### Requirement: The fog hides sounds and the minimap's marks
The player SHALL hear nothing of the other side that happens where the player's side does not see, and the minimap SHALL
show a unit of the other side only while it is seen, and a building of theirs only once it was seen.

#### Scenario: Looking at a hidden base
- **WHEN** the camera looks at the enemy's base, where workers dig, and the player's side has never seen it
- **THEN** no digging SHALL be heard and the minimap SHALL show nobody there

#### Scenario: Hidden and heard at once
- **WHEN** many whom the fog hides make a noise, and farther off one makes it whom the player's side sees
- **THEN** the latter SHALL be heard

#### Scenario: The base is reached
- **WHEN** the player's units come to it
- **THEN** its units and buildings SHALL be on the minimap

### Requirement: The minimap is a way to look and to order
The left button on the minimap SHALL move the camera to that place and take it along until it is released. The right
button SHALL give the selected the order that it gives on the map there. What the camera sees SHALL be outlined, and a
place where the player's side is attacked SHALL flash.

#### Scenario: Pressed and dragged
- **WHEN** the player presses the left button on the minimap and drags
- **THEN** the camera SHALL look at the place under the pointer, and the selection SHALL stay

#### Scenario: A window of another shape
- **WHEN** the window has another shape than the picture, and the player presses or clicks a place on the minimap
- **THEN** the camera or the selected SHALL go to the place that is drawn there

#### Scenario: Sent
- **WHEN** units are selected and the player clicks the right button on the minimap
- **THEN** they SHALL go to that place

### Requirement: Units are kept under numbers
Control and a number from 1 to 9 SHALL make the selected units that group, Shift and the number SHALL add them to it, and
the number SHALL select it. The number twice in quick succession SHALL also move the camera to it. A unit that dies SHALL
leave its groups. These keys SHALL do nothing else.

#### Scenario: Recalled
- **WHEN** a group was made, others were selected, and its number is pressed
- **THEN** the group's units SHALL be selected, and only they

#### Scenario: Twice
- **WHEN** the number is pressed twice quickly
- **THEN** the camera SHALL look at a unit of the group

#### Scenario: The dead
- **WHEN** units of a group die
- **THEN** the group SHALL have those who live
