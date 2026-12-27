# Edit, start and rebuild objects that are below others

## Why

`place-nested-objects-once` put objects below others in one place, and left four faults that show once such an
object is worked on:

- **The gizmo.** A drag wrote the world's movement straight into the object's own transform, which is under its
  parent. Below a parent turned by 90 degrees, the X arrow moved the object along Z. A selected parent and its
  selected child both moved, so the child moved twice. The handles were drawn along the world's axes in local
  mode too, and the pivot was only the active object's.
- **A character's start.** `CharacterController.Description.start` is a place in the world. The only place a
  behaviour had been shown to read is `LocalTransform`, which is under the parent. The engine's
  `WorldTransform` was readable through the component API, but no facade or guide said so.
- **Rebuilding in Play.** `recreate_entity` destroyed the old entity, and the scene tree destroys a node's
  subtree with it: everything below the edited object was gone until Play stopped.
- **Uneven scale.** Writing a world transform multiplied by the parent's inverse. A translate, rotate and scale
  triple has no inverse of that kind when its scale is uneven and the child is off its axes. A body below a
  stretched and turned parent drifted sideways while it fell.

## What changes

- A drag is computed in the world and written under each object's parent. An object below another selected one
  is carried by it. The engine draws the handles where the drag takes them from: on the selection's pivot, and
  along the active object's axes in local space.
- `SceneTree.pose(of:)` in Swift answers where a node stands in the world, from the reflected `WorldTransform`.
  The native ABI does not change. A character or navigation agent that the engine moves keeps the turns that
  its behaviour gives it below any parent.
- `recreate_entity` hands what is below the old entity to the new one: the same entities, in the same order,
  with their state and their bodies.
- `cy::relative_to(parent, stands)` is the exact counterpart of composing a child with its parent.
  `Node::set_world_transform`, the physics bridge and Play use it.

## Impact

- `editor-viewport-and-gizmos`, `scene-graph-and-nodes`, `live-editing`, `swift-scripting`.
- Objects with no parent are dragged, played and started as before. No change of file format, wire or ABI.
- A game that starts a character from `LocalTransform` still works for a node with no parent. Below another
  object it has to change to `SceneTree.pose(of:)`; the engine cannot tell which place it was given.
- Below a parent whose scale is zero along an axis, that axis cannot be written from the world. Zero is
  written there; before, it was infinite.
