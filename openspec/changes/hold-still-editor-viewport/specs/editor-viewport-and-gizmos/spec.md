## ADDED Requirements

### Requirement: A still view holds still
While neither the view nor what it shows changes, the engine SHALL keep the viewport's temporal
history from frame to frame, so that the sub-pixel camera jitter of temporal anti-aliasing is resolved
and never presented as movement. This SHALL hold for the edit view, for the Game view while playing,
and while an animation preview is shown.

The engine SHALL drop that history, on the first frame that shows it and only on that frame, for a
change of what the frame shades with (materials, tints, lights, painted ground and plants, global
illumination), of the set of objects drawn, of the terrain's shape, or of the camera looked through,
and for a camera that jumps. It SHALL also drop it on each frame in which the camera turns too fast for
the jitter to be seen, so that near objects leave no ghost behind them. Objects and cameras that move
otherwise SHALL keep it and be followed by motion vectors, each object by its own whatever others come
into view.

Running water SHALL be drawn without history, and SHALL NOT take the motion of what is under it.

The decision SHALL be made once per frame, after everything it depends on is known.

#### Scenario: Nothing changes
- **WHEN** the same world is drawn from the same camera for many frames
- **THEN** only the first frame SHALL drop its history

#### Scenario: An edit starts the picture afresh once
- **WHEN** an author changes a light, a tint or the terrain
- **THEN** the first frame with the change SHALL drop the history, and the next SHALL keep it

#### Scenario: A behaviour follows a character
- **WHEN** a behaviour sets the target of its camera on every frame
- **THEN** the Game view SHALL keep its history while the camera does not jump

#### Scenario: A quick turn beside a near object
- **WHEN** the camera turns by more than half a degree in a frame
- **THEN** that frame SHALL take nothing from the one before it

#### Scenario: Walking through painted plants
- **WHEN** a plant comes within reach of a moving camera, or falls out of it
- **THEN** the motion of the other plants SHALL be the camera's and the wind's alone

#### Scenario: Running water in a still view
- **WHEN** an ocean runs under a still camera
- **THEN** its foam and ripples SHALL be as sharp as in a frame drawn without history

#### Scenario: Between the edit view and the game's
- **WHEN** the viewport goes from the edit view to a camera of the game, or back
- **THEN** the first frame SHALL take nothing from the view before it
