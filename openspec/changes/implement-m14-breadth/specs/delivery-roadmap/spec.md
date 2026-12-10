## ADDED Requirements

### Requirement: Breadth deferred past 1.0 re-enters by consumer
The feature breadth that 1.0 ships without and that no earlier rung consumes SHALL re-enter at
M14. Every capability deferred to M14 SHALL be named in exactly one consumer group of M14's change
proposal, each group naming the kind of project that exercises its rows, and a check SHALL fail
naming a deferred capability that belongs to no group or to more than one.

M14 SHALL NOT be used as a destination for work a current rung finds inconvenient. A capability
arrives there only through a change that names its consumer; a rung that collects whatever nobody
did is the failure the ladder has already paid for once.

#### Scenario: A deferral names M14 without a consumer
- **WHEN** a deferral in `docs/roadmap/deferrals.toml` re-enters at M14
- **AND** M14's proposal names that capability in no consumer group
- **THEN** `m14:every-deferral-has-one-consumer` fails naming the capability

#### Scenario: A capability is placed under two consumers
- **WHEN** M14's proposal names one capability in two consumer groups
- **THEN** the same check fails naming the capability and both groups
