## ADDED Requirements

### Requirement: A scroll solves each brick from the placements that can answer it
When the distance field's clipmaps scroll, the field SHALL solve each newly exposed brick from the
placements whose grid the brick reaches, and from those far placements whose lower bound is less
than the brick's largest sample as it stands after the placements already taken, taken nearest
first. The values SHALL equal those of a solve over every placement. When the field has a job system,
it SHALL solve a scroll's bricks on its workers, and the bricks, their storage slots, the change
journal and the scroll's report SHALL be those of a solve on the calling thread.

#### Scenario: A camera crossing one brick in a scattered courtyard
- **WHEN** the camera crosses one level-0 brick in a field of a ground slab and forty scattered boxes
- **THEN** the scroll SHALL sample at most three placements a solved brick on average

#### Scenario: The same route with and without a job system
- **WHEN** two fields of the same placements follow the same camera route, one with a job system
- **THEN** every report, every change-journal entry and every distance SHALL be equal

#### Scenario: The third-person game played at 1080p
- **WHEN** `samples/14-third-person` is played at 1920x1080 without v-sync on the reference device
- **THEN** the 99th percentile and the worst frame's work, and the 99th percentile and the worst of
  the frame's device wait, SHALL be under 16.7 ms
