# editor-viewport-and-gizmos Spec Delta

## ADDED Requirements

### Requirement: The scene draws an author's material graphs
The viewport SHALL compile and draw every opaque surface graph a world uses, with the frame's own lighting,
the object's parameter overrides and tint, and a shadow of the shape that is drawn. Objects whose graphs
are the same text SHALL share one compile.

#### Scenario: A graph and an imported material that say the same
- **WHEN** a graph and an imported material give the same colour, roughness, metal, emission or image
- **THEN** an object drawn with either SHALL be the same picture, and so SHALL its shadow

#### Scenario: Vertices that move
- **WHEN** a graph offsets its vertices
- **THEN** the object and its shadow SHALL both move

#### Scenario: Three objects, one graph
- **WHEN** three objects use one graph and two of them override a parameter
- **THEN** the graph SHALL be compiled once and each object SHALL be drawn with its own values

#### Scenario: An edit while frames are drawn
- **WHEN** a graph is edited in a viewport that compiles beside the frame
- **THEN** the object SHALL keep its last look until the new program is ready

### Requirement: A material that cannot be drawn costs its own object
An unsupported or broken material SHALL NOT stop the viewport. The object SHALL be drawn with an obvious
error material, and the object, the material and the reason SHALL be reported. Cut-out and see-through
graphs SHALL be refused this way until the scene can draw them.

#### Scenario: A see-through graph beside a good one
- **WHEN** a world holds an object with a see-through graph and an object with an opaque one
- **THEN** the first SHALL be drawn with the error material and reported by name, and the second as authored

#### Scenario: A build without a shader compiler
- **WHEN** a build without Slang opens a world whose graph is more than one constant colour
- **THEN** the object SHALL be reported, with the missing compiler as the reason

#### Scenario: Mended
- **WHEN** a refused graph is changed to one the viewport can draw
- **THEN** the object SHALL be drawn with it and nothing SHALL be reported
