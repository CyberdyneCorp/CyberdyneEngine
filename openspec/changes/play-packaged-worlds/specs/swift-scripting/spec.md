# swift-scripting Spec Delta

## ADDED Requirements

### Requirement: Behaviours in an authored world reach the engine
In Play mode and in a packaged world, a behaviour SHALL receive its whole lifecycle and its body's
collisions, find other nodes by their authored names, and use input, characters, physics and the camera.
Its authored exports SHALL be applied before `onReady`.

#### Scenario: A node found by name
- **WHEN** a behaviour declares `@Node("../Gate")` and its parent has a child named `Gate`
- **THEN** the property SHALL hold that node when `onReady` runs

#### Scenario: A behaviour that throws
- **WHEN** a behaviour throws while the game runs
- **THEN** the behaviour and its error SHALL be reported, and the rest of the game SHALL go on
