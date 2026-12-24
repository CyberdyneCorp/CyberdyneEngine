# terrain Spec Delta

## ADDED Requirements

### Requirement: An edit evaluates the tiles it reaches
Bringing an evaluated region up to date SHALL evaluate only the tiles whose inputs changed, and the
result SHALL be identical to evaluating the whole region: heights, material texels, holes, shared edges,
normals, triangles and collision holes. A modifier that covers the region SHALL evaluate every tile when
it changes.

#### Scenario: One dab on a large region
- **WHEN** a brush dab that reaches one tile is added
- **THEN** that tile alone SHALL be evaluated, and the region SHALL equal a whole evaluation byte for byte

#### Scenario: Any sequence of edits
- **WHEN** modifiers are added, removed, reordered, disabled, extended and abandoned in any order
- **THEN** the updated region SHALL equal a whole evaluation of the resulting stack after every edit

### Requirement: A caller is sent the tiles that changed
The terrain evaluation service SHALL let a caller name the evaluation it holds and SHALL answer with the
tiles that changed since, or with the whole region when it cannot. Applying either answer SHALL leave the
caller holding the whole region's bytes. Requests in the earlier formats SHALL be answered whole.

#### Scenario: A reply that never arrived
- **WHEN** a caller misses a reply and names the older evaluation it still holds
- **THEN** the next answer SHALL include the tiles changed by both edits

#### Scenario: A generation the session never reached
- **WHEN** a caller names a generation of another session, another terrain or another size
- **THEN** the answer SHALL be the whole region
