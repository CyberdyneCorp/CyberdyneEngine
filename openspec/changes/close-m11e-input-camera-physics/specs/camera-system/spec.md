## MODIFIED Requirements

### Requirement: Camera settings and accessibility
Player settings SHALL be first-class inputs to cameras and to input processing: look sensitivity,
inversion, field of view, shake scale, aim sensitivity, gyroscopic sensitivity, and edge scrolling.

Accessibility settings SHALL include at minimum: reduced or disabled camera shake, reduced head
motion, motion reduction, a field-of-view override, automatic centring behaviour, and adjustable
camera collision strength.

Settings SHALL be applied in **one place** — as processors, modifiers, or rig parameters — and SHALL
NOT be duplicated independently by input and camera implementations.

#### Scenario: One sensitivity setting
- **WHEN** a player changes look sensitivity
- **THEN** it SHALL apply once in the pipeline, and no camera code SHALL apply it a second time

#### Scenario: Motion reduction is global
- **WHEN** motion reduction is enabled
- **THEN** shake, head motion, and camera acceleration SHALL all respond

#### Scenario: Auto-centre does not fight the player
- **WHEN** automatic centring is enabled and the player turns an orbiting camera
- **THEN** the camera SHALL turn as asked, and SHALL return behind its target once the player
  stops looking around

### Requirement: Forbidden camera patterns
The following SHALL NOT appear, and each SHALL be checkable in review:

- A monolithic camera base class that camera behaviours inherit from
- Gameplay systems writing final camera transforms
- Per-node heap-allocated virtual graphs in the camera evaluation path
- Renderer jitter, backend projection conventions, or resource concepts in gameplay camera
  interfaces
- The camera target implicitly identical to the controlled entity
- Camera transforms treated as authoritative gameplay state
- Minimap, reflection, split-screen, and cinematic views forced through one global camera singleton
- Frame-rate-dependent smoothing formulations
- Per-frame physics ray casts where a direct terrain or spatial query exists

#### Scenario: A proposal is checked
- **WHEN** a change would let a gameplay system set the camera transform
- **THEN** it SHALL be flagged against this requirement

#### Scenario: A reviewed exception stays visible
- **WHEN** gameplay code must override a camera pose for a debug or custom-node path
- **THEN** the call SHALL carry a waiver a reviewer can read, and a call without one SHALL fail the
  layering gate
