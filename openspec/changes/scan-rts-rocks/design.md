# Design

**The bounds are the contract.** The third-person demo collides with a kit mesh's bounds, both demos build GI
boxes from them, and the grass clears them. So a scan is fitted to the bounds of the shape it replaces and not to
its radius, and turning the scans on in a map moves nothing but the picture. `integration.rts_map` compares every
mesh of the kit both ways.

**One atlas.** A map may hold eight content textures and a material with relief takes three. Five rocks with their
own textures would need fifteen, and a mesh made of several rocks would be several draws.

**Levels are chosen, not switched.** The kit has no per-instance level of detail, and its scattered boulders are
merged into 32 m batches. A boulder therefore uses a scan's far level (260 triangles) and the large rocks the near
one. The far level keeps the near level's normals at the vertices it keeps, so one normal map serves both.

**Graded to one stone.** The scans' colours run from grey to orange. Each keeps 30% of its own hue and is brought
to a common mean, and most of its broad light and dark patches go: an outcrop is made of three of them.

**Rejected: `boulder_01`,** the most detailed scan. Its texture is cut into thousands of islands, and the collapse,
which keeps every seam, stops at 6 900 triangles.
