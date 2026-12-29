# navigation Spec Delta

## ADDED Requirements

### Requirement: An obstacle costs what lies along its sides
In a played world an obstacle that comes or goes SHALL have only those polygons cut and joined again that its sides go
through, and those beside them. The change SHALL be complete when the call returns.

#### Scenario: A house where four tiles meet
- **WHEN** a house is placed over the corner of four tiles of 1,600 polygons each, and removed
- **THEN** both together SHALL take less time than adding those four tiles does

### Requirement: The mesh does not depend on what stood there before
After any number of obstacles have come and gone, the mesh SHALL be the one that is made with those that stand there now.

#### Scenario: Random placements and removals
- **WHEN** obstacles are placed and removed at random, over one another and over tile borders
- **THEN** after each change every tile SHALL equal, bit for bit, that of a mesh made from the start with what is there
