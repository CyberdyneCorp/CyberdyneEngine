# input-and-actions Spec Delta

## ADDED Requirements

### Requirement: A game has Escape while it has something open
A packaged game SHALL be paused by Escape and by a gamepad's Start, except while a context that binds that control is
on the player's stack. A paused game SHALL be resumed by them whatever it has open.

#### Scenario: A tool that Escape closes
- **WHEN** a game pushes a context that binds Escape and the player presses it
- **THEN** the game SHALL have the press, and SHALL not be paused

#### Scenario: Nothing is open
- **WHEN** no context on the stack binds Escape and the player presses it
- **THEN** the game SHALL be paused
