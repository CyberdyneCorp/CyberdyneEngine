# Place an object below another once

## Why

In the editor's Play mode and in packaged worlds, an object below another that is not at the origin was
drawn in the wrong place, and moved away by as much again with each parent.

A node's stored `Transform` is its own, under its parent. `PlaySession::publish_placements` wrote where the
node stands in the world there instead, and the frame put the parents' places on it a second time. Lights,
cameras, markers, selection bounds and the gizmo's pivot come from the same frame, so they went with it.

Readers disagreed about what the stored value means, which is why it had not been changed:

- **Effects, sounds, terrains and joint overlays** took it for a place in the world. They were right in
  Play, by the fault above, and wrong for an object below another in the edit view. A sound source and a
  terrain are also read when Play starts, before anything is published, so they were wrong there too.
- **The frame, global illumination and navigation** each composed the parents by hand, as a product of
  matrices. Under a parent stretched along one axis that skews a child that is turned, which the scene
  tree does not do: a light pointed one way in the edit view and another way in Play.
- **`recreate_entity`**, which an edit to a `Transform` during Play uses, built the object again below the
  root and not below its parent.

## What changes

- `scene::serialization::world_transform_of` and `world_transforms` are the one way to ask a world file
  where a node stands. They compose as the scene tree does, to the bit. Every reader that wants a place in
  the world uses them. `game_backend::node_matrices` is gone.
- A play session stores a node's own place under its parent. For a node still on its authored parent that
  is the scene tree's `LocalTransform`, to the bit. The file cannot say that a behaviour has put a node on
  another parent, or has moved a container that has no `Transform`; there the stored place is the one that
  brings a reader to where the node is. A node with no parent is stored as before.
- `recreate_entity` puts the object back below its parent.
- The navigation bake's reach and the editor's lightmap description compose as the scene tree does. The
  description of an object under a stretched parent changes, so its lightmap is baked again.
- The editor's Frame Selection, probe grids, sound previews and illumination volumes use the place in the
  world.

## Impact

- `scene-graph-and-nodes`, `live-editing`.
- Worlds with nothing below a moved object play, draw and bake as they did. No change of format or ABI.
- A play session's tick costs 0.02 us more for each object that is below another
  (`evidence/measurements.txt`).
