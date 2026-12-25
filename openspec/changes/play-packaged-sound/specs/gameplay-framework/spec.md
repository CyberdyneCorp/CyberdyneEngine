# gameplay-framework Spec Delta

## ADDED Requirements

### Requirement: One player sounds an authored world
The editor's Play mode and a packaged game SHALL play an authored world's mixer, audio sources and the cues
its behaviours start with the same code, heard from the game's camera. Sound SHALL NOT change the state the
game simulates.

#### Scenario: Heard from the camera
- **WHEN** a packaged world with a source plays, and its camera moves away from the source, then past it
- **THEN** the source SHALL grow quieter, then be heard from the other side

#### Scenario: Stop and Pause
- **WHEN** a behaviour has started a looping cue, and Play is paused or stopped
- **THEN** nothing SHALL be heard, and after a stop the buses SHALL be at their authored levels

#### Scenario: No sound device
- **WHEN** a packaged world is played on a machine with no sound device, or its device is lost
- **THEN** the game SHALL say so and go on without sound
