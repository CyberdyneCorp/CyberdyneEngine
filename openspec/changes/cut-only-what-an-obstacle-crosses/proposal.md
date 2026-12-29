# Proposal

## Why

Placing a barracks in `samples/12-rts` made the longest tick of the game, 10 to 11 ms, and a frame of 14 to 17 where
there are 16.7. The building is cut out of the navigation mesh, and that took 7 to 8 ms where four tiles meet. In a
battle buildings are destroyed too, and each changes the mesh in the same way.

## What Changes

- A tile that obstacles may cut keeps how its polygons were joined when it was baked.
- An obstacle that comes or goes takes apart the polygons that its sides go through, and those beside them that get a
  new corner. The rest are copied.
- Only edges that the cutting may have changed are matched again. Across a border, only those that lie along it are.
- A tile that is replaced is disconnected from the four beside it, without a look at every tile of the mesh.

The mesh that comes out is the same as before, and it is ready in the same tick: nothing is put off.

## Impact

- `src/navigation` (`navmesh.h`, `navmesh.cpp`, `navmesh_carve.cpp`). No function changes its meaning.
- A played world keeps some more of each tile: a box for each polygon and a number for each edge, about 60 KB for a tile
  of 1,400 polygons.
