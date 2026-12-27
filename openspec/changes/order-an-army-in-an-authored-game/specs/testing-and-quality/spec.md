# testing-and-quality Spec Delta

## ADDED Requirements

### Requirement: A played world says what it drew
A packaged world played in a window SHALL report the passes, the draw calls and the posed draws of its last
frame, so that a frame's cost can be recorded with what it paid for.

#### Scenario: The army in view
- **WHEN** the strategy game is played on a graphics device
- **THEN** its output SHALL give the draw calls and the characters drawn
