## ADDED Requirements

### Requirement: Distant characters are drawn between two poses

A picture of an authored world SHALL work out the pose of a character less often the smaller it is in the picture, SHALL draw it
between two poses in every frame, and SHALL spread the characters of a crowd over the ticks. A character that is 96 pixels tall
or more SHALL be drawn in its exact pose. What a game, a save or a replay reads SHALL be the exact pose of the tick, whatever is
seen. A character that a game gave a level of detail with an evaluation rate of its own SHALL be posed and drawn at that rate. One
that the fog of war hides SHALL NOT be posed for the picture.

#### Scenario: A distant crowd walks

- **WHEN** forty characters that are 25 pixels tall walk
- **THEN** each SHALL be posed once in four ticks, a quarter of them in each tick
- **AND** each SHALL move in every tick, and be within half a pixel of its exact pose

#### Scenario: The camera comes up to one

- **WHEN** a camera goes from a distant to a near view of a character
- **THEN** no joint SHALL move half as far again in a tick as it does in the exact motion
- **AND** the character SHALL be exact when it is near

#### Scenario: A game asks

- **WHEN** a game asks for the pose of a distant character, also after it told it to do something else
- **THEN** the pose SHALL be, bit for bit, the one it would have if it were posed in every tick

#### Scenario: A game gave a character a rate of its own

- **WHEN** a game attaches a distant character at the simplified, cached or baked tier
- **THEN** its pose SHALL be, in the picture and for the game, bit for bit the one it has in a run without a picture

#### Scenario: The same play, drawn and not

- **WHEN** a packaged game is played with the same input with every picture drawn and with none
- **THEN** the state it is left in, its characters' poses included, SHALL be the same
