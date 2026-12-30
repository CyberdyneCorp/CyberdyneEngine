# native-abi Spec Delta

## ADDED Requirements

### Requirement: A playing world as bytes through the ABI
ABI 1.28 SHALL append `play_state_save` and `play_state_restore`, by which a game takes the simulation between two steps
as bytes, and goes on from them in the first step of the same world. After a restore each entity SHALL have the number it
had, and the following steps SHALL be those that would have followed the save. What the module keeps in members of its own
is not part of it. A state that is refused SHALL change nothing.

#### Scenario: Going on
- **WHEN** a world is saved, started over and restored, and both go on for the same steps with the same input
- **THEN** the state of the two SHALL be the same after each step

#### Scenario: A damaged state
- **WHEN** a state is cut off or has a byte changed
- **THEN** the call SHALL return `CY_RESULT_INVALID_ARGUMENT`, and the world SHALL go on as it was

#### Scenario: Another version or another world
- **WHEN** a state is of another version of the format, or of another world
- **THEN** the call SHALL return `CY_RESULT_VERSION_MISMATCH` or `CY_RESULT_NOT_FOUND`

#### Scenario: A world it cannot keep
- **WHEN** a world has characters, or bodies that the solver moves
- **THEN** `play_state_save` SHALL return `CY_RESULT_UNAVAILABLE`

#### Scenario: What would be made twice
- **WHEN** a behaviour that was made during play makes or destroys others as it is told that it is ready, or the module makes an
  entity other than through `spawn`
- **THEN** `play_state_save` SHALL return `CY_RESULT_UNAVAILABLE` from there on, and say why

#### Scenario: A play that makes without end
- **WHEN** more was made and destroyed in a play than the host keeps an account of
- **THEN** the account SHALL be given back, the play SHALL go on, and `play_state_save` SHALL return `CY_RESULT_UNAVAILABLE`

### Requirement: The last frame of a window that is closed
When the player closes the window of a packaged world, the host SHALL run one more frame in which `time_get` reports
`CY_TIME_CLOSING`, paused or not, and wait for the files written in it before it ends.

#### Scenario: Saving at the end
- **WHEN** a game writes a file of the player's in that frame
- **THEN** the file SHALL be there, whole, after the game has ended

### Requirement: Nothing of a world outlasts its start over
When a playing world starts over or stops, the host SHALL take away the interface its game made and the input contexts
its game pushed.

#### Scenario: A menu that was open
- **WHEN** a game pushes an input context and shows a page, and starts its world over
- **THEN** the new world SHALL begin with an empty screen and with the contexts the project begins with
