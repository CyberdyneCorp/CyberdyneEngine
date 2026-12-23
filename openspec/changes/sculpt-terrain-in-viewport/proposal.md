# Sculpt and paint terrain in the 3D viewport

## Why

Terrain could only be brushed on the terrain panel's top-down field. An author could not see the
slope being shaped from where the camera stands, and could not brush the ground they were looking at.

## What Changes

- `viewport.toggle-terrain-brush` (B, or the terrain panel's checkbox) hands a plain left drag in the
  viewport to the terrain panel's current tool: raise, lower, smooth, flatten, paint or hole.
- The brush lands where the cursor's ray meets the surface the engine evaluated. A ring follows the
  ground and shows the radius and where the falloff starts.
- One drag is one `terrain.stroke.commit`, the command the panel's field already records.
- The ground changes during the drag. `terrain.evaluate` gains request format 3, which carries a
  stroke in progress. The engine evaluates it and records nothing for it.
- Gizmo handles and camera navigation come before the brush, and Ctrl or Shift still selects.
- A stroke whose release never arrives, because the window lost the focus, ends and is recorded once.
- Two faults found on the way are fixed. A press on a control that floats over the picture also
  reached the picture behind it. Several labels, the terrain stack's up and down buttons among them,
  drew missing-glyph boxes.

## Impact

- Specs: `editor-viewport-and-gizmos`, `terrain`.
- Code: `editor/crates/cy-editor-viewport`, `cy-editor-services`, `cy-editor-interface`,
  `cy-editor-shell`; `src/editor_backend`.
- Not changed: how the runtime draws terrain, and the panel's own field, which still works.
