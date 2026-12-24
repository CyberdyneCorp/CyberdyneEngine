# atmosphere-sky-and-clouds Spec Delta

## ADDED Requirements

### Requirement: Generated weather repeats without a seam
A weather map generated from a seed SHALL be periodic over its own extent: a step from its last cell to
its first SHALL be no larger than a step between neighbours elsewhere in it, in coverage, type and
moisture.

#### Scenario: A camera at the world's origin
- **WHEN** the camera looks along the line where the map meets itself
- **THEN** no cloud SHALL end in a straight wall along that line
