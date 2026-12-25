# audio Spec Delta

## ADDED Requirements

### Requirement: A cue played by a behaviour is played as authored
A cue a behaviour plays SHALL take its bus, volume, pitch, variation and looping from the cue, where the
call does not give its own.

#### Scenario: The call says nothing
- **WHEN** a behaviour plays a cue authored at half volume on the `SFX` bus, with no bus or volume given
- **THEN** it SHALL be heard at half volume through `SFX`

### Requirement: A player's volumes scale the mixer's
A player's master, music and effects volumes SHALL each multiply the level the project's mixer gives that
bus. The buses named `Music` and `SFX` SHALL be found in any case of letters.

#### Scenario: Half of an authored level
- **WHEN** a mixer authors `SFX` at 0.8 and the player's effects volume is 0.5
- **THEN** the bus SHALL be at 0.4
