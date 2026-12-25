# editor-viewport-and-gizmos Spec Delta

## ADDED Requirements

### Requirement: The keyboard and mouse have one owner
Clicking the Game view of a playing world SHALL give the game the keyboard and mouse, and Escape SHALL give
them back. While the game has them the editor SHALL act on none of their events, and at every other time the
game SHALL receive none. The view SHALL say how to enter and how to leave.

#### Scenario: A game key that is also a shortcut
- **WHEN** a key bound to an editor command is pressed while the game has the keyboard
- **THEN** the game SHALL receive it and the command SHALL NOT run

#### Scenario: Escape with a key still held
- **WHEN** Escape is pressed while another key is held
- **THEN** the game SHALL see that key released, and the editor SHALL ignore it until it comes up

### Requirement: A held cursor is always given back
Mouse look SHALL be relative, with the cursor hidden and held by the window. The cursor SHALL be freed
whenever the game loses the mouse, including when the runtime dies.

#### Scenario: The runtime dies
- **WHEN** the runtime dies while the game has the mouse
- **THEN** the editor SHALL free the cursor and go on running
