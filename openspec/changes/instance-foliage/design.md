# Design

## Runs in the draw list, not a second path for plants

The draw list is sorted by pipeline, material and mesh before depth, and its records are uploaded in
its order. So plants that share a part are already neighbours in the buffer the vertex stage indexes,
and an instanced draw needs nothing but the first record's index and a count. The order of the list
is kept, front to back within a run, and everything a plant has of its own — placement, tint, phase,
fade word — is still read through its record. That is why the picture is the same to the bit.

The recorder checks what the draws resolve to as well as their keys, because the key truncates its
fields: the material slot, the flags that decide a pass, and the geometry lookup's answer. A skinned
or a deformed draw has vertices of its own and never merges.

A pipeline has to opt in. The frame's own shaders index by the push constant alone, so a run drawn
through them would be its first draw many times over.

## Why not `cy::foliage`'s clusters

They were considered as the source of the runs, with the renderer culling a cluster and not a plant.
Measured first, culling, choosing levels, listing and sorting 2,271 plants is 0.17 ms of the median
frame, which is the most a cluster path could save here. It would also draw from
`FoliageInstance`, whose position, yaw and scale are quantised, so every tree would move. Clusters
earn their place with tens of thousands of plants, and `add-forward-foliage` 5.2 keeps them, with
the aggregate for a distant forest.
