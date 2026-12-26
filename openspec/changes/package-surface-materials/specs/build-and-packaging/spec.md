# build-and-packaging Spec Delta

## ADDED Requirements

### Requirement: A packaged world carries its material graphs compiled
Packaging a world SHALL compile each distinct material graph its objects use, once, and store the shaders
with the parameters, images and defaults that bind them. The game SHALL draw them without a shader compiler,
with each object's own overrides. Packaging the same world twice SHALL give the same bytes.

#### Scenario: As the viewport draws it
- **WHEN** a world with material graphs is packaged and drawn from a given eye at a given time
- **THEN** the picture SHALL be the one the editor's viewport draws

#### Scenario: No compiler in the game
- **WHEN** the packaged game is inspected
- **THEN** it SHALL contain and load no shader compiler

#### Scenario: Packaged from a release build
- **WHEN** a release build without a shader compiler packages a world whose graphs need one
- **THEN** a development build's cook SHALL be used, and if there is none packaging SHALL fail before it
  writes a file, saying what to build

#### Scenario: A development build that is out of date
- **WHEN** the development build was built from other shader sources than the release build, or the sources
  were edited after the build
- **THEN** packaging SHALL fail before it writes a file, naming the cook and the command that rebuilds it

### Requirement: A material that cannot be drawn is refused by name
Packaging SHALL refuse a world with a graph the viewport cannot draw. A game SHALL refuse to start when a
graph's stored shaders are missing, damaged, of another version or graph, or compiled from other shader
sources than the game was built from. Each refusal SHALL name the
object and the material.

#### Scenario: A see-through graph
- **WHEN** a world is packaged whose object uses a see-through graph
- **THEN** packaging SHALL fail, naming the object, the material and the reason

#### Scenario: Damaged shaders
- **WHEN** a stored shader file is altered and the game is started
- **THEN** it SHALL NOT start, and SHALL name an object that uses the material, and the material
