## MODIFIED Requirements

### Requirement: Cluster grid
The renderer SHALL partition the view frustum into a 3D grid of **clusters**: a 2D screen tiling
(default 32×32 pixel tiles) subdivided into depth slices (default 32) distributed
**exponentially** in view depth, so slices are thin near the camera and thick far away.

Depth slice index SHALL be computed as
`slice = floor(log(z / near) * slice_count / log(far / near))`, with the mapping constants
supplied in a uniform buffer so the shader computes it with two instructions.

#### Scenario: Exponential slicing matches depth distribution
- **WHEN** clusters are assigned
- **THEN** slice thickness SHALL grow with distance, matching the distribution of geometry and
  the precision of reversed-Z depth
- **AND** a view depth inside the range SHALL land in the slice the formula names, not in the
  slice a linear split of the near-to-far range would give

#### Scenario: Cluster dimensions adapt to resolution
- **WHEN** the view resolution changes
- **THEN** the cluster grid SHALL be resized so tile size in pixels stays constant, and buffers
  SHALL be reallocated only when the count changes
