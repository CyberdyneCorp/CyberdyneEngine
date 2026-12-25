# foliage Spec Delta

## ADDED Requirements

### Requirement: Tree trunks are solid
A tree species SHALL declare the shape of its trunk, and a played world SHALL hold each placed tree's trunk as
static collision with the plant's scale, turn and lean applied. A species that declares no trunk SHALL stop
nothing. The declared shape SHALL agree with the model it is drawn with.

#### Scenario: A character meets a tree
- **WHEN** a character walks at a painted tree's trunk
- **THEN** it SHALL be held off by it, and SHALL NOT pass through
- **AND** a character whose path clears the trunk's edge SHALL walk past

#### Scenario: A bush
- **WHEN** a character or a ball moves through a painted bush
- **THEN** its path SHALL be the same as without the bush

#### Scenario: A ray
- **WHEN** a ray meets a trunk
- **THEN** the hit SHALL report an entity named for the kind of tree

### Requirement: Trunk collision does not arrive late
Every trunk SHALL be solid from the first tick, and what a run does SHALL NOT depend on where the camera is.
The number of static bodies SHALL follow the ground the trees cover rather than the number of trees.

#### Scenario: A fast body
- **WHEN** a continuous body crosses the world towards a tree nothing has been near
- **THEN** it SHALL be stopped by the trunk

#### Scenario: The same run twice
- **WHEN** a world with trees is played twice with the same input
- **THEN** its state SHALL be the same at every tick

#### Scenario: Erased trees
- **WHEN** a tree is erased and the world is played again
- **THEN** nothing SHALL be solid where it stood
