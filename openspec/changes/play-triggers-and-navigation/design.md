# Design

## What was there

| | Play mode | Package |
|---|---|---|
| Contacts and overlaps to behaviours | yes, by `AuthoredPlay::tick` | the same code |
| A way to author a trigger | **none** | **none** |
| A disabled node's body | stayed solid | the same |
| `NavAgent`, `Navigation` in Swift | **unavailable**: only tests bound the adapter | the same |
| A baked mesh | baked, stored, drawn and asked for paths by the **editor's** service; Play never saw it | **not carried, not read** |
| Terrain in a bake | **no** | — |
| Area costs | in the editor's test path; the agents' adapter ignored them | — |

So almost nothing was missing from the package alone. Both hosts lacked the same two things, and only
carrying the mesh, and refusing a bad one, is the package's own work.

## What was wrong in the physics layer

Each has a test that fails with the fault put back (`evidence/falsification.txt`).

1. Destroying a body inside a trigger lost the exit.
2. A visitor that fell asleep in a trigger was told as leaving.
3. A body reporting contacts only above an impulse was not seen by a trigger, which has no impulse.
4. A disabled node kept its body.
5. A destroyed or disabled character's capsule stayed in the world.
6. Stays could fill the 256 records of a tick and push exits out.
7. A changed filter was not seen by a pair already in contact.

And one in Play: a behaviour that wrote the `LocalTransform` of a node without a script of its own moved
nothing that is drawn, and where the node had a body, the solver put it back. Both now follow.

## Decisions

**1. A field on `Collider`, not a component.** The solver's triggers are a property of a shape. The field
is what the editor's existing panel, commands and undo already carry.

**2. Overlaps are settled once a step** from who overlaps now and who did in the last one, so an end
cannot be missed whatever caused it. Something destroyed in a tick is told as gone in the next.

**3. A trigger that is authored static is a sensor that never sleeps.** A mesh or a terrain cannot be, so
a visitor asleep in a mesh-shaped trigger is still told as leaving. Boxes, spheres, capsules and cylinders,
which are all the editor's panel offers, are not affected.

**4. One reader of the `Nav*` components**, `cy/game_backend/authored_navigation.h`, for the bake, Play,
the cook and the game. **One gatherer of a bake's sources**, `nav_sources.h`, for the editor and the cook.

**5. Stale is found when packaging, not in Play.** The cook gathers the sources again and compares their
fingerprint with the recorded one. Play starts on what was last baked, as an author trying things expects,
and the game has no sources to compare. Missing and damaged are refused by all three.

**6. A world never baked plays, with a warning, and is not packaged.** A behaviour asking for a path on it
is refused by the API.

**7. World 0 is the author's first.** The ABI calls 0 the default navigation world, and the editor numbers
from 1.

**8. The agents move after the behaviours, and before characters are placed.** An agent that is standing
moves nothing, so a behaviour owns its character then, and calls `move(velocity:)` as it would without an
agent.

**9. The bake waits for the terrain.** When a world is opened its recorded bake is checked against sources
that need the terrain, which is built a few frames later. The request is made again until it is.

**10. The example's bake is made by the editor, once.** A headless editor has no engine to bake with.
`just author-playable-world` bakes in the editor's window and writes down what was recorded
(`navigation.cyscript`); the test makes the level again from the scripts without a device, and the cook's
own check of the fingerprint catches a level that has moved on.

**11. A crowd's searches are spread over steps by a count.** All of a tick's paths used to be searched for in
the next: 100 at once made it 34 to 38 ms. `PathQueue` had a limit for one search and none for an update, so
it gains one. A search costs about 0.11 ms whatever it finds and 0.17 microseconds a polygon, so each is
charged its polygons and 512 more. A step that has been charged 8,192 starts no other, which is about 2 ms.
A time limit would have been simpler and would have made two runs differ. The oldest request is always
searched for: one alone is still answered in the next step, and none starves. An agent sent somewhere else
while it waits keeps its turn; before, one ordered every tick was never answered at all.

**12. A trunk is measured, not voxelised.** A painted trunk is 4 to 9 cm thick and a bake's cells are 20 to
40 cm wide. As triangles most trunks fall between two cell centres and leave no gap at all in the engine's
back end. So a bake is given pillars: a capsule each, and after the erosion every cell from which an agent of
the baked radius and height would touch one is taken out, by the same code for both back ends. A leaning trunk
is walked under where it is over the agent's head.

**13. The fingerprint has the pillars only where there are some**, so a bake of a world without painted trees
is as current as it was. A trunk outside every surface is not gathered, and painting one there makes nothing
stale. Nor does a bush, a fern or grass, which stops nobody. Since decision 16 that is so by the strokes and
not by the trunks they grew.

**14. The plants are waited for as the terrain is.** `game_backend::paints_plants` is what Play already asks
before it starts, and the gatherer asks the same: no trunks for a world that paints is a refusal, and the
request that restores a recorded bake is made again until they have grown.

**15. Tiles are joined where an agent can step across.** Two repairs to the bake, found when the example's
guard walked back and forth at a seam:

- A tile that is not a whole number of cells ended past the start of its neighbour, and no two tiles of the
  engine's back end were joined. The editor's own defaults, 0.3 m in 16 m, are such a tile. The cell is now
  the next smaller size that divides the tile. It is in the fingerprint, so a bake made before is stale, and
  one whose cells already fitted is not.
- A tile takes the height of a corner from its own cells, so over uneven ground its neighbour's differs. They
  were joined where the two agreed within a centimetre: here and there, on terrain. They are now joined within
  the agent's step height. That is settled when a mesh is loaded, so a saved bake needs no other.

**16. A bake is known by what the author made, not by what was computed from it.** The fingerprint digested
the bits of world-space vertices and trunks. A bake made on x86-64 was stale on arm64, where the compiler
fuses a multiply with an add and rounds once instead of twice: of the example's 40,984 points only 4 trunks
differed, by less than a micrometre (`evidence/fingerprint.txt`). A project is shared between machines, so
nothing computed is in it any more. It has the terrain's modifiers, the strokes that paint trees, the
primitives' parameters, the imports' records, the volumes and the transforms, all as they were stored.

- Rounding to a grid was not done: a value beside the edge of a step still falls to either side of it.
- One thing has to be computed: whether something reaches a surface, because what does not must not make the
  bake stale. It is computed with sums of products of two 32-bit numbers in 64 bits. Such a product is exact,
  so to fuse it changes nothing, and IEEE 754 rounds every other operation used alike everywhere. There is
  no sine in it. It reaches 10 cm further than the gatherer, so nothing that is baked is left out.
- An imported mesh is known by the `.import` record beside its source, which is committed; the cooked file is
  made on each machine. One without a record is known by the content hash of its cooked file.
- The version of the bake went from 1 to 2, so every bake made before is stale and is refused as such.
- A tree that is painted and then erased is a stroke more, and the bake is stale though the same trees stand.
  Undoing the stroke makes it current. This is stricter than before, and never wrong the other way.

## Limits

- Whether a plant stands is settled by a slope, a height and a density that are computed. Where one is within
  the last bit of its limit, a tree can stand on one machine and not on another. The bake is current on both,
  and its mesh goes round the trees of the machine that made it: at the worst one tree has no gap, and a
  character is stopped by its trunk, or there is a gap without a tree. A packaged game has the trees of the
  machine that cooked it.
- What is within 10 cm of a surface and does not touch it makes the bake stale as well.
- The box of an FBX mesh comes from its importer's own arithmetic. One whose edge is within the last bit of
  that reach could be counted on one machine only.
- An agent turns for the next corner of its path when it is within its arrival distance of this one, so it
  cuts corners by that much. A character or a body is stopped by the wall; a bare node goes through its edge.
- A mesh on a node a behaviour makes a character of is baked where it stands: nothing in the file says it
  will walk away. The agent finds the mesh beside it.
- The mesh is as it was baked while playing: a crate pushed into the way does not close it.
- The engine's back end measures the agent's radius between the middles of cells and from places with no
  floor. Beside a drawn wall, whose top is a floor, the mesh can come up to the wall; the character's own
  capsule keeps it off, as before. A trunk's gap is measured and does not depend on this.
- As for a mesh, a trunk beyond every surface is not in the bake, and the last tiles of one reach past its
  surface when the surface does not end on a tile's edge. The trunk still stops a character there.
- Recast straightens the outline of a gap by up to 1.3 cells, so a way may pass a trunk closer than the baked
  radius there. The engine's back end, which the editor uses unless told otherwise, does not.
- A navigation world's obstacles are placed when Play starts and do not move.
- An agent waiting for its path stands still, also when it was following another: its new path is searched
  for from where it stood when it asked, and one that had walked on could cut a corner it cannot pass.
- A step goes over its search budget by one search at the most. One search expands 2,048 polygons unless a
  behaviour asks for more, and is not itself spread over steps.
- The path queue keeps a small record of every request until Play stops, so asking again every tick is a
  cost that grows. The example's guard asks three times a second.
