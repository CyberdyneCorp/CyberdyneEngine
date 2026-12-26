# project-and-plugins Spec Delta

## ADDED Requirements

### Requirement: The manifest declares the game's identity
A project manifest MAY declare the game's name, its version and an icon, which is a file of the project named by
its path below the project's folder. The manifest SHALL be the only place they are declared: the editor and the
packager SHALL read them there, and SHALL accept and refuse the same names and versions.

#### Scenario: One rule for both
- **WHEN** a name is refused by the packager
- **THEN** the editor SHALL refuse it too, when it is set
