# navigation Spec Delta

## ADDED Requirements

### Requirement: The ways of groups are searched within a budget
All groups together SHALL search no more than a set number of flow field cells in one update, however many are
ordered in it and however large the map. The number SHALL be of cells, never a time, so that a run repeats. A group
SHALL set off once the search has come to all of its members, without waiting for the rest of the map.

#### Scenario: Across a large map
- **WHEN** a group is sent from one corner of a map of 57,600 cells to the other
- **THEN** no update SHALL cost as much as searching the whole field does

#### Scenario: Several groups at once
- **WHEN** four groups are ordered in the same tick
- **THEN** no update SHALL search more than the set number of cells
- **AND** all four SHALL set off

#### Scenario: A short way beside a long one
- **WHEN** one group is sent across the map and another a few metres in the same tick
- **THEN** the second SHALL set off without waiting for the first

### Requirement: Agents wait for a group's way without stopping
An agent that is on its way SHALL go on as it was until the way of its new group is found, and SHALL NOT be reported
as arrived at the place it was sent to before. An agent that stands SHALL be reported as computing until then. Another
order SHALL replace the one that is waited for.

#### Scenario: Ordered again on the way
- **WHEN** a walking group is sent elsewhere, and comes to its first target before the new way is found
- **THEN** no member SHALL report an arrival
- **AND** all SHALL go on to the second target

#### Scenario: Stopped while waiting
- **WHEN** every member is told to stop before the way is found
- **THEN** all SHALL stay where they are, and the search SHALL end

### Requirement: A group's way follows a mesh that changes within the budget
Ground that a change makes impassable SHALL be closed to groups on their way in the same update. The ways round it
SHALL be searched within the same budget while the groups walk on, and SHALL be those that a new search would find.

#### Scenario: Built across the way
- **WHEN** an obstacle is placed across the way of a walking group
- **THEN** no member SHALL enter it, and all SHALL arrive

#### Scenario: Built while the way is searched for
- **WHEN** obstacles come and go before a search has ended
- **THEN** each cell SHALL have the cost that a search begun afterwards gives it
