# editor-architecture Spec Delta

## ADDED Requirements

### Requirement: Terrain size, generators and heightmaps are authored undoably
The terrain editor SHALL author the terrain's extent and tile count, and SHALL author noise,
erosion, crater, mound and road modifiers in the same stack as brush strokes. Each addition, resize
and parameter change SHALL be one undoable transaction, available from the panel and as the same
command to an agent. A value the engine would refuse SHALL be refused before it is recorded. A
document that records no size SHALL keep the size it had before size was authored.

#### Scenario: Undo sends the engine the stack as it was
- **WHEN** a generator is added or one of its parameters is changed, and the change is undone
- **THEN** the editor SHALL send the engine a stack byte-identical to the one before the change

#### Scenario: One drag is one change
- **WHEN** an author drags a modifier's parameter in the panel
- **THEN** exactly one transaction SHALL be recorded, when the drag ends

### Requirement: Heightmaps are imported from a stated description
The terrain editor SHALL import a height grid only from a stated resolution, sample format, spacing
and height range, and SHALL infer none of them. The import SHALL place the grid beneath the existing
modifiers and size the terrain to it in one undoable transaction. The document SHALL record the
cooked asset's identity and content hash. The engine SHALL be given the grid before a stack that
names it, and SHALL verify its content.

#### Scenario: The cooked file is missing
- **WHEN** a terrain names a heightmap whose cooked file is missing or no longer has the recorded content
- **THEN** the stack SHALL NOT be evaluated, and the author SHALL be told to import the heightmap again

#### Scenario: Importing again keeps the work
- **WHEN** a heightmap is imported onto a terrain that already has one and has strokes above it
- **THEN** the grid SHALL be replaced and every other modifier SHALL be kept
