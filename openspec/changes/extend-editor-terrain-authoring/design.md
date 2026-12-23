# Design: terrain size, generators and heightmaps

## Decisions

### Size is authored on the root, and positions are fractions of it

`TerrainAuthoring` gains `extent` (metres) and `tiles`. Strokes, craters and roads already store
their positions from 0 to 1, so they spread with a resize, while radii, widths and heights stay in
metres. The alternative, positions in metres, would have rewritten every recorded stroke. The engine
evaluates at most 16 tiles an edge, whose reply is about 11.5 MB of the 16 MB frame limit. A larger
world is a streaming problem, not a larger reply.

Existing documents have neither field. They read as 128 m and 2 tiles, and the fields are written
only when the terrain is resized.

### One table describes a generator

`terrain_generators::GENERATORS` states each generator's parameters, defaults and engine limits. The
commands, the panel's form, the checks and the parameter edits are all read from it. A value the
engine would refuse is refused before it is recorded.

The command registry fills in every optional argument, so a handler cannot tell "omitted" from "the
default". Editing is therefore its own command, `terrain.modifier.set`, which names one parameter.

### Noise keeps its hills

A noise modifier without a seed is keyed by its place in the stack, so slipping a stroke beneath it
would change the landscape. The editor always records a seed. An author who gives none gets one
derived from the modifier's identity, so replaying the document gives the same hills.

### A heightmap is the ground beneath the stack

`ModifierKind::Heightmap` replaces the surface beneath it. The import puts it at the bottom, so
strokes stack on it and importing again replaces the grid and keeps them.

The document records the cooked asset's identity and the content hash its header carries, not the
samples. The editor gives the engine the cooked file with `terrain.heightmap.put` once per
connection, before the first evaluation that names it. The engine verifies the hash and answers with
the hashes it holds (eight at most, oldest dropped first). Sending the grid inside every evaluation
would have cost up to 2.1 MB per edit. Passing a path would have made the engine trust that both
processes see the same file.

If the cooked file is missing, or its hash is not the recorded one, the stack is not sent. The panel
says why and to import again. It is tried again when the file changes.

A raw grid carries no description of itself, so every property is a required argument and nothing is
inferred. A grid must be square and a whole number of tiles, because resampling it would silently
change the author's data.

### Engine faults fixed

1. **Erosion left a seam between tiles.** It swept in place, so a sample's result depended on where
   its tile began. Each pass now reads only the pass before it, as the smooth brush already did.
2. **Erosion ignored its bounds.** It eroded the whole tile it touched.
3. **The halo was the widest modifier's, not the sum.** Two neighbourhood passes in one stack read
   ground the first had not been given enough of. The halo is now the sum over the modifiers that
   reach the tile, at most 64 samples.
4. **Unseeded noise reused a cached tile.** The derivation key did not include the stack index that
   chose its hills.
5. **Resizing forgot stale navigation.** It cleared the stale regions of an evaluated terrain instead
   of marking all of it.

## Limits

- Noise and erosion cover the whole terrain. A road has one height along its length.
- A stack whose neighbourhood passes sum past 64 samples is evaluated with a 64-sample halo.
- Every edit evaluates the whole region, so a 16-tile terrain responds more slowly than a 2-tile one.
