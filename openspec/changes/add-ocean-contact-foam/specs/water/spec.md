## ADDED Requirements

### Requirement: Bounded visual contact foam
A water presentation consumer SHALL be able to stamp a moving contact trail and a circular
contact crest into the existing world-space foam history using bounded work and memory. These
stamps SHALL NOT modify authoritative displacement or buoyancy.

#### Scenario: A contact leaves the camera's current cell
- **WHEN** a contact has stamped a wake and the field shifts with the camera
- **THEN** a trail point still inside the field SHALL keep its world-space position and fade with the existing history
