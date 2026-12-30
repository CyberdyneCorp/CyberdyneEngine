# save-and-persistence Spec Delta

## ADDED Requirements

### Requirement: A packaged world keeps its player's files
A packaged world SHALL give its game a folder for the player's files, made when the first one is written. A file that is
written over SHALL be the old one or the new one at any moment, whole. Writing SHALL NOT wait for the disk's flush in the frame that
asks for it. A read, the next write and the end of the game SHALL wait for a file that is being kept.

#### Scenario: Killed while saving
- **WHEN** a game is killed while it writes over a file
- **THEN** the file SHALL be the old one or the new one, and what was left beside it SHALL be removed at the next start

#### Scenario: Read back at once
- **WHEN** a game reads a file that it has just written
- **THEN** it SHALL get what it wrote

#### Scenario: No room
- **WHEN** the disk has no room for the file
- **THEN** the call SHALL fail, and the old file SHALL stay
