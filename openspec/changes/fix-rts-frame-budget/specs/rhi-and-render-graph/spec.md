# Spec Delta

## ADDED Requirements

### Requirement: Transient pool growth is amortised
The render graph's transient pool SHALL be reserved at exactly the plan's peak the first time.
When a later plan's peak exceeds the pool, the pool SHALL grow by at least a quarter of its size,
so that a peak which creeps up from frame to frame does not reallocate the pool, and idle the
device, on every frame.

#### Scenario: A peak grows by a few bytes each frame
- **WHEN** successive frames' plans need a pool a few bytes larger than the last
- **THEN** the pool SHALL be reallocated once, to at least five quarters of its size, and kept for the frames after
