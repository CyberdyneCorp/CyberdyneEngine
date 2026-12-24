# rhi-and-render-graph — delta

## ADDED Requirements

### Requirement: Every pass of a frame can be timed on the device
The graph's executor SHALL, when given a pass clock, report each recorded pass's device time by the
pass's name and in the order it was recorded, once that frame has completed. Without a clock it SHALL
record no timestamp.

#### Scenario: A graph timed
- **WHEN** a graph is executed with a pass clock and its frame completes
- **THEN** the clock SHALL return one named time for each pass recorded, and the bytes the passes wrote SHALL be the same as without it
