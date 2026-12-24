## ADDED Requirements

### Requirement: Retargeting carries the root through model space
Retargeting SHALL transfer the root chain's translation in the model frame of each skeleton, so that a
rotation held by a joint above the root in either skeleton does not turn the motion.

#### Scenario: A source whose root joint turns the rig upright
- **WHEN** the source skeleton's root joint rotates a Z-up rig to Y-up and its hips rise by 0.1 m
- **THEN** the target's hips SHALL rise by that much, scaled by the two skeletons' heights, and SHALL
  NOT move sideways

### Requirement: A synchronised space shared by states advances once a tick
Where several states of a graph play one synchronised blend space, the space's phase SHALL advance once
for each tick whichever of them are active, including through a transition between them.

#### Scenario: Two states over one stride
- **WHEN** two states both play a synchronised space and the graph is updated by a quarter of its cycle
- **THEN** the space's phase SHALL have moved by a quarter
