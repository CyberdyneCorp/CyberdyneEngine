# Draw roads on the terrain in the 3D viewport

## Why

The stack has had a road modifier since the terrain was first authored, but the only way to lay one was
to type its points. It also made a poor road. It ran in straight pieces between the points, stood at one
height along its whole length, was level only along its centre line and had a hard edge of paint.

## What Changes

- The terrain panel has a **Roads** tool. With it chosen, the viewport's brush places a road's points:
  - a click on the ground begins a road, the second makes it, and each one after carries it on;
  - a point is dragged to move it, and the line is pressed to put a point in it;
  - `Delete` takes out the chosen point, and `Escape` lets go of the road.
- Each gesture is one command and one undo step. The ground follows while a point is dragged.
- A road has a **falloff**: metres beyond each edge over which the ground returns to its own height.
  Width, falloff, height and the material layer are changed in the panel, or with
  `terrain.modifier.set`.
- The engine makes a road along a smooth curve through its points. Each point stands on the ground
  beneath it unless the road states a height. The road is level across its width, and its surface is worn
  away in patches at its edges.
- Moving one point evaluates only the tiles near the parts of the road that moved.

## Impact

- Specs: `terrain`, `editor-viewport-and-gizmos`.
- Code: `src/terrain`, `src/editor_backend`, `editor/crates/cy-editor-services`, `cy-editor-shell`.
- A road recorded by an earlier editor has no falloff. It is sent and evaluated as it was, and takes the
  new form when an author gives it a falloff. The RTS map's roads are of the old kind and do not change.
