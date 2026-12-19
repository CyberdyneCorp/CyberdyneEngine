## ADDED Requirements

### Requirement: Authored Ocean viewport
The native authored viewport SHALL draw an enabled Ocean using CyberWater displacement and the world water shader before tone mapping, with pre-water colour, depth and a mirrored reflection.

#### Scenario: Edit and reopen
- **WHEN** an author changes Ocean optics with camera and time fixed
- **THEN** visible water pixels change, opaque foreground remains visible and reopening the saved world reproduces the edit

#### Scenario: No active actor
- **WHEN** the Ocean is removed or disabled
- **THEN** the ordinary viewport renders without the water stage or stale water pixels
