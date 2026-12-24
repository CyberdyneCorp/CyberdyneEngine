# Design

## What a packaged game did before

| Game | Its world |
|---|---|
| `rts`, `tps` | a `.cypak` cooked from the sample's own source |
| `fps` | built in code |
| `ship` | a card |

None reads a `.cyworld`. Terrain has to come with the plants, or they stand on nothing.

## Decisions

**1. The document has one reader.** Strokes, layers and roads are read from a document by the editor's
Rust services. A second reader in C++ would have to agree with it for ever, so the editor exports the
`terrain.evaluate` and `foliage.evaluate` requests, and the heightmap if there is one, and the cook reads
those.

**2. Placements are stored, not strokes.** Re-running placement at launch would need the whole modifier
stack and the evaluators in the game, and would make a plant's position depend on the player's build. A
plant is already sixteen bytes and a patch of grass thirty-two, so the placed form is small. The sizes
and times measured are in `evidence/cost.txt`.

**3. The ground is stored as samples and meshed at load.** Heights, texels and holes are the ground;
vertices and normals follow from them through `mesh_tile`. The loader runs the function the editor's
evaluation runs, and a test compares the two results.

**4. One drawing path.** The game links the viewport's `AuthoredFrame` and `PaintedPlants`. Two things
kept them out of a shipped executable: `gi_runtime.h`, included for one struct, and `material_runtime.h`,
which brings the editor's preview class and the Slang compiler. The struct gets its own header, and
compiling a graph material becomes a function the host supplies.

**5. Only what is used.** Species with no plant and no grass are dropped and the slots renumbered. Plant
images stay in the cooked plant file, whose format belongs to another change.

**6. Refusals.** The package's hashes catch altered bytes. The loader also bounds every count before it
allocates and checks every index and size against what it refers to, so a well-formed package with wrong
contents is refused too. Nothing is drawn from a package that is partly read.

## Risks

- A world whose objects use graph materials cannot be drawn without the shader compiler. The cook refuses
  it and names the object.
- Only Vulkan draws the plants, as in the editor.
