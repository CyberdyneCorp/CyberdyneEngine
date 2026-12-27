## ADDED Requirements

### Requirement: Where a node stands in the world
Swift game code SHALL be able to ask for a node's position and rotation in the world, under everything it is
below, through the overlay and without naming component fields. The overlay's documentation SHALL say which
places are in the world and which are under the parent, and that the answer is as of the last propagation.

The engine SHALL keep the turns a behaviour gives a node whose position a character controller or a navigation
agent writes, whatever the node is below.

#### Scenario: A character started below another object
- **WHEN** a behaviour on a node below a moved and turned parent starts a character from the node's place in
  the world
- **THEN** the character SHALL stand where the node was authored
