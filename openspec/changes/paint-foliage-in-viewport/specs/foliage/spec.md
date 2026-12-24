# foliage Spec Delta

## ADDED Requirements

### Requirement: Painted foliage is evaluated from strokes
The engine SHALL place painted foliage as a pure function of an ordered list of strokes, a seed, a
species table and the terrain. The same inputs SHALL give the same instances whatever order the
clusters are evaluated in and whatever was evaluated before. Painted instances SHALL be stored in the
compact instance form and marked as painted.

A paint stroke SHALL raise a species' density toward the stroke's own and SHALL NOT raise it further
when the same ground is painted again. An erase stroke SHALL lower the density of one species, or of all.
Raising a density SHALL add plants without moving those already there.

#### Scenario: The same strokes twice
- **WHEN** a list of strokes is evaluated from nothing, and again after other strokes were added and removed
- **THEN** both results SHALL be identical

#### Scenario: Painting more densely
- **WHEN** an area painted at one density is painted at a higher one
- **THEN** every plant that stood there SHALL still stand where it did

#### Scenario: Erasing one species
- **WHEN** one species is erased where two were painted
- **THEN** the other species' plants SHALL be unchanged

### Requirement: Painted foliage follows the ground
Painted plants SHALL stand on the surface the terrain is rendered with. When the terrain changes they
SHALL be placed again on the new surface. A stroke's slope and height limits SHALL be tested against the
current ground, and nothing SHALL grow over a hole or outside the terrain.

#### Scenario: Sculpting under a wood
- **WHEN** the ground under painted plants is raised
- **THEN** the plants SHALL stand on the raised ground at the same horizontal positions

#### Scenario: A hole is cut
- **WHEN** a hole is cut under painted plants
- **THEN** no plant and no grass SHALL remain over the hole

### Requirement: An edit to painted foliage costs what it touches
Evaluating a changed list of strokes, or a changed terrain, SHALL place again only the clusters whose
strokes or ground changed.

#### Scenario: One dab on a painted terrain
- **WHEN** a stroke of one sample is added to a terrain painted over its whole area
- **THEN** only the clusters within the brush's reach SHALL be placed again

### Requirement: Painted foliage says why nothing grew
For each species the evaluation SHALL report how many plants grew and how many were refused by slope, by
height, and by missing ground.

#### Scenario: Painting a cliff
- **WHEN** a species limited to gentle slopes is painted over a cliff
- **THEN** no plant SHALL grow there, and the report SHALL attribute the refusals to slope
