# Design

## Decisions

**1. The trunk is declared, not derived.** `samples/plants/plant_look.h` holds, for each tree, two to five
points up the trunk's middle with its thickness at each. A collider made from the mesh would take in branches
and cost triangles; one capsule would miss the broadleaf, whose trunk leans half a metre by head height.
`integration.plant_trunks` cuts the cooked model at every declared point and compares.

**2. Every trunk exists from the first tick.** The alternative was to make colliders near moving bodies. It
needs a margin that grows with speed, a second index to ask what is near, and an answer for a ray that leaves
it. Making them all removes the question: no body, however fast, arrives before a collider does, and neither
the camera nor the order things move in changes a result. `evidence/cost.txt` has what it costs.

**3. A body a cell, not a body a tree.** A cell's trunks are one compound. In a forest of 1,514 trees that is 128
bodies, 2.4 MiB and under 2 ms to make, against 1,514 bodies, 3.1 MiB and a little longer. It does not step
faster: a body a tree was about 0.01 ms quicker with 100 balls moving (`evidence/cost.txt`). The smaller body
count was worth more, because the world's capacity is fixed when it is made. The cell is the painted
cluster's, 16 m.

**4. A node for each kind of tree.** A ray hit already reports the entity that owns the body. The trunks'
bodies belong to nodes made for the session under the terrain's, named for the plant, so a behaviour reads
"fir" with the calls it has. The hit's layout is fixed and did not need to change. Which tree of its kind was
hit is not said.

**5. Trunks have a collision layer of their own**, 31, and the play camera's queries leave it out. A fir's
trunk is 8 cm across: a camera that pulled in for each one passing behind a character would jolt all through a
wood. Every other default query meets them, and a game can leave the layer out of a mask.

**6. Read at the start, like the ground.** Play makes the trunks from what is painted when it starts and
destroys them when it stops, so an erased tree is gone at the next Play.

**7. Play waits for the plants, as it does for the ground.** A world just opened is given its terrain first and
its plants a request later. Play pressed between the two would run a wood that is drawn a moment later and
walked through, so a world that paints plants is refused by name until they have grown.

## Limits

- If the engine refuses a world's strokes, for one that names a plant that is not installed, Play is refused
  too. The Foliage panel says why.

- A body that is not `continuous` and crosses more than a trunk's width in a tick can pass through it, as
  through any thin wall. Set `continuous` on what is thrown or shot.
- Branches and leaves are not solid, and a fir is solid to 4.5 m at unit scale.
- Trees cannot be felled or moved by the game.
