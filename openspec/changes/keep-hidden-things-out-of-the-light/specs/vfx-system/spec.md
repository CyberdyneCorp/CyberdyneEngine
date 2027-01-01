## ADDED Requirements

### Requirement: An effect may be left out of a picture with its owner
An effect SHALL be able to name the node it belongs to, and publication to the renderer SHALL leave out the effects of the owners it is
given, neither drawing nor counting them. The effect SHALL go on being simulated.

#### Scenario: The smoke of a hidden unit
- **WHEN** the owner of a running effect is hidden from the shown side
- **THEN** none of its particles SHALL be published, and those of every other effect SHALL be published as before
