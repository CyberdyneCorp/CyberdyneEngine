## ADDED Requirements

### Requirement: Opt-in shelf response
Detailed water SHALL use resolved depth for visual shoaling and swash only when explicitly selected.

#### Scenario: Incoming crest
- **WHEN** a crest reaches the shelf with swash enabled
- **THEN** the run-up foam tapers at the shore without changing buoyancy

### Requirement: Shared detailed water contact
The detailed surface SHALL derive its foam front from the unrefracted column,
crest height and resolved foam pattern without adding scene samples.

#### Scenario: Moving crest between mesh samples
- **WHEN** a crest reaches a shallow wetted point between tagged vertices
- **THEN** the foam may advance between those samples and recede with the crest
- **AND** the added front vanishes at zero depth and outside the foam band

#### Scenario: Native preview moves relative to a solid
- **WHEN** a camera-relative preview moves past a fixed contact
- **THEN** the foam pattern remains in scene coordinates at a fixed simulation time
- **AND** the preview requires no wet-sand history or scripted breaker tags
