# editor-architecture Spec Delta

## ADDED Requirements

### Requirement: Project settings name the game
The project's name, version and icon SHALL be project settings, shown as the manifest of the open project
declares them. Setting or resetting one SHALL write the manifest at once and SHALL change nothing else in it. A
value a game cannot carry SHALL be refused with the reason, leaving the file and the setting as they were.

#### Scenario: The name in version control
- **WHEN** a person changes the project's name in Settings
- **THEN** the manifest's difference SHALL be that one member

#### Scenario: A connection limited to other folders
- **WHEN** a connection that may not write the project's manifest sets the project's name
- **THEN** it SHALL be refused
