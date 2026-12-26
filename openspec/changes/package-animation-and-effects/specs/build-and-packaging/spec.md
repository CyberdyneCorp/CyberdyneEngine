# build-and-packaging Spec Delta

## ADDED Requirements

### Requirement: A packaged world plays its animation rigs
Packaging a world with behaviours SHALL carry the project's baked animation rigs, with the skeletons, meshes and
clips they use. The game SHALL play them with the implementation the editor's Play mode uses, without the source
models and without an animation graph compiler. The same input SHALL give the same animator state and pose at
every tick in the game and in Play mode.

#### Scenario: As Play mode poses it
- **WHEN** a level with an animated character is played in the game and in Play mode with the same input
- **THEN** the character's state, blend, time and pose SHALL be equal at every tick

#### Scenario: Events reach the behaviours
- **WHEN** a clip's event falls in a tick of a packaged game, and any number of ticks later a frame begins
- **THEN** the behaviours SHALL be given the event in that frame, once

#### Scenario: Only what was baked
- **WHEN** a packaged level is inspected
- **THEN** it SHALL hold no source model, no animation graph's source and no animation graph compiler

### Requirement: A packaged world shows its effects
Packaging a world SHALL compile each distinct effect its objects name, once, and store the result. The game SHALL
simulate and draw them without an effect compiler, with each object's overrides, placement and switch. Packaging
the same world twice SHALL give the same bytes.

#### Scenario: As the viewport shows it
- **WHEN** a world whose object names an effect is packaged and played for some ticks
- **THEN** the game SHALL draw the effect at the object, with the object's own parameter values

#### Scenario: A behaviour changes it
- **WHEN** a behaviour of a packaged game sets a parameter of an object's effect
- **THEN** the effect SHALL be simulated with that value from the next tick, and reading the parameter SHALL give it

#### Scenario: No compiler in the game
- **WHEN** the packaged game is inspected
- **THEN** it SHALL contain no effect compiler and no effect source

### Requirement: What cannot be animated or shown is refused by name
Packaging SHALL refuse a rig that does not load, an object that shows a rig's mesh, animated or not, with a
material the skinned pipelines cannot draw, and an effect that does not compile or whose object sets a parameter it lacks. It SHALL write no
package, and SHALL name the rig or the object, the asset and the reason. A game SHALL refuse to start when a
stored rig or effect is missing or damaged.

#### Scenario: A rig that is not whole
- **WHEN** a world is packaged whose project has a rig with a record missing or cut short
- **THEN** packaging SHALL fail, naming the rig and the record

#### Scenario: A character with a shaded graph
- **WHEN** an object shows a rig's mesh with a material graph that needs a shader of its own
- **THEN** packaging SHALL fail, naming the object and the material

#### Scenario: An effect that does not compile
- **WHEN** a world is packaged whose object names an effect that is missing or not whole
- **THEN** packaging SHALL fail, naming the object and the effect
