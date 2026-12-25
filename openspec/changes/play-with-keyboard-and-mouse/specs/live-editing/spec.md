# live-editing Spec Delta

## ADDED Requirements

### Requirement: The hosted game hears its player
While a world plays in the hosted runtime, the keyboard and mouse a person gives the Game view SHALL reach
the behaviours through the input mapping a packaged game uses. Input whose version or control the runtime
does not know SHALL be refused by name, applying none of it.

#### Scenario: A key moves a behaviour
- **WHEN** the forward key is pressed in the Game view of a playing world
- **THEN** a behaviour that reads the `move` action SHALL receive what it receives in the package

#### Scenario: An editor of another version
- **WHEN** a batch of input has another schema version, or names a control the runtime does not have
- **THEN** the runtime SHALL refuse it, naming the version or the control, and SHALL release what was held

### Requirement: No input outlives its player
Every key and button the game holds SHALL be released when the game loses the input for any reason: focus,
pause, stop, or the loss of either process.

#### Scenario: Held through a pause
- **WHEN** a key is held as play is paused, and play is resumed
- **THEN** the key SHALL be up at the first tick after

#### Scenario: Held through Stop
- **WHEN** a key is held as play stops, and play starts again
- **THEN** no action SHALL be pressed in the new session
