## ADDED Requirements

### Requirement: A still view holds still
While neither the view nor what it shows changes, the engine SHALL keep the viewport's temporal
history from frame to frame, so that the sub-pixel camera jitter of temporal anti-aliasing is resolved
and never presented as movement. This SHALL hold for the edit view, for the Game view while playing,
and while an animation preview is shown.

The engine SHALL drop that history, on the first frame that shows it and only on that frame, for a
change of what the frame shades with (materials, tints, lights, painted ground and plants, global
illumination), of the set of objects drawn, of the terrain's shape, or of the camera looked through,
and for a camera that jumps. Objects and cameras that move SHALL keep it and be followed by motion
vectors.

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

#### Scenario: Between the edit view and the game's
- **WHEN** the viewport goes from the edit view to a camera of the game, or back
- **THEN** the first frame SHALL take nothing from the view before it
