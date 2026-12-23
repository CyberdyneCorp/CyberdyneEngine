# editor-architecture Spec Delta

## ADDED Requirements

### Requirement: Shipped ground materials are offered by name
The terrain editor SHALL offer the engine's shipped ground materials by name with a preview, for a layer
and for the unpainted ground, through undoable commands. A reference to a shipped material that does not
exist SHALL be refused with the names that do. A material of the project SHALL keep working, and a
terrain saved without an unpainted ground's material SHALL load and draw unchanged.

#### Scenario: A shipped ground becomes a layer
- **WHEN** an author picks a shipped ground in the terrain panel
- **THEN** one undoable command SHALL add a layer that names it, and the panel SHALL select that layer

#### Scenario: The unpainted ground of an earlier terrain
- **WHEN** the unpainted ground is set on a terrain that has no such field, and then undone
- **THEN** the terrain SHALL show the material, and then be as it was

### Requirement: Shipped ground is found from an installation
The editor and its runtime SHALL find the shipped grounds from their own location and not from the
project's, and SHALL read the same list.

#### Scenario: A project outside the repository
- **WHEN** the editor opens a project that has no shipped content above it
- **THEN** the shipped grounds SHALL be offered and drawn

### Requirement: Missing ground images are reported
The terrain panel SHALL name each layer whose image is missing or cannot be read. The layer SHALL be
drawn in its tint. Images SHALL be read and checked off the interface thread.

#### Scenario: An image is deleted and put back
- **WHEN** a layer's image is removed and later restored
- **THEN** the panel SHALL report it by the layer's name, and stop reporting it

#### Scenario: An image has not been read yet
- **WHEN** the panel is drawn before a ground's image has arrived
- **THEN** it SHALL show a placeholder without waiting, SHALL NOT report the image as missing, and SHALL
  show the image once it arrives
