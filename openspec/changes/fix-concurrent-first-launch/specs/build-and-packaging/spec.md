# build-and-packaging Spec Delta

## ADDED Requirements

### Requirement: Copies of a packaged game start together
Copies of one packaged game launched at the same moment SHALL all start, on the first launch as on any
other. They SHALL share one content cache and one settings file without a lock and without waiting for one
another. A file in the cache SHALL be either absent or whole, whenever a launch is stopped.

#### Scenario: Two first launches at once
- **WHEN** a packaged game that has never run is started twice at the same moment
- **THEN** both copies SHALL start, and every file each of them reads from the cache SHALL hold the bytes the
  signed manifest records

#### Scenario: A launch killed while it unpacks
- **WHEN** a launch is killed part way through a file, and the game is started again
- **THEN** the unfinished file SHALL NOT be read, and SHALL be deleted by a launch that finds it an hour later
