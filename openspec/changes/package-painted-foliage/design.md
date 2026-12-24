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

Verifying entries as they are read is off by default in `PackageReader`; the loader turns it on. The end
to end test found that it had not.

**7. The long frame while painting.** A world's first ground, first grass and first plants each compiled a
lit pipeline of 0.6 to 0.8 s inside the frame that needed it, which was the second-long pause seen while
painting. The device could already save and load its compiled pipelines, and nothing called it. The
viewport now loads them when it starts and saves them when it stops, never while somebody is authoring:
the second session's worst frame was 239 ms where the first's was 1,065 ms (`evidence/cost.txt`). The first
session after an install, an engine change or a driver update still pauses. Compiling on another thread
would end that too, and needs the renderer to draw without a pipeline meanwhile.

The same store sits beside the play host, whose presenter makes the device of every game played through
it: the packaged world's first frame took 2,101 ms on its first run and 648 and 614 ms on the next two. The
RTS makes a device of its own and does not use it yet.

**8. Exports come from the saved file.** A document edited since it was opened numbers its field
declarations in the order they appeared, so the export of a live session and of the same world reopened
differ in those numbers. `just package world` always opens the file, so equal files give equal packages.

**9. The world keeps its path.** A node's identity follows from the document's path, and the cloud volume
is seeded by its node's identity. The package first gave every world one path of its own, so the game drew
another sky than the editor. The export and the package carry the path. Any other thing that comes to be
seeded by identity is then right too.

**10. The weather map meets itself.** The first comparison showed a cloud ending in a hard vertical edge. It
was in the cloud field: it drifted with the wind, and the viewport's march keeps no history. The map
repeats every 40 km and is sampled wrapped, and its noise did not repeat, so coverage and type jumped at
the world's x = 0 and z = 0. The camera stood 64 m from one of those planes and looked along it. The last
fifth of the map now turns evenly into the cells one period earlier. The other four fifths, and the cost
of drawing, are unchanged. Every sky has the map: the third-person demo's clouds move slightly, and none of
its seven stills showed the wall.
Five committed pictures hold clouds near the origin and were rewritten: the four times of day and the
hillside at frame 880. With the old map restored all five still match their old references, so nothing else
moved them. `integration.render_illumination_clouds` had found its only shade under the wall, and now has
enough cloud to find some inside the map.

## Risks

- A world whose objects use graph materials cannot be drawn without the shader compiler. The cook refuses
  it and names the object.
- Only Vulkan draws the plants, as in the editor.
