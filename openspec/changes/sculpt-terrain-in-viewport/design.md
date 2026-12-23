# Design

## The ray is tested in the editor, against the engine's answer

The editor computes no terrain, but it already holds the engine's evaluated heights and holes for the
panel. `TerrainSurface` walks a ray over that lattice and tests the two triangles of each quad with
the engine's own diagonal, so a hit is on the mesh the runtime draws. Asking the runtime to pick would
put a round trip between the hand and every sample and would need a second pick path that ignores
other objects. The cost is that the brush cannot start until the first evaluation has arrived, and the
editor says so.

A stroke begins only on ground that is there: a ray through a hole goes on to what is behind it. Once
begun, holes count as filled. Otherwise a hole brush would cut the ground from under itself and
its next sample would jump to whatever is behind.

## The stroke in progress travels beside the document

Committing during the drag would make one drag many undo steps. Instead `TerrainEngine` holds the
stroke in progress and sends it on top of the document's stack in request format 3, marked by enabled
state 2. The engine evaluates it like any brush, so the final commit shows the same ground. It does not
remember it, so an abandoned stroke never marks navigation stale. Without a stroke the request is
still format 2, byte for byte. One evaluation is in flight at a time, so a slow evaluation drops
intermediate steps and never queues them.

## Who gets the left button

In order: a gizmo handle, the armed brush for a press with no modifier, a navigation gesture, then
selection. The brush comes before navigation only because one preset orbits on the plain left button,
where it would otherwise never get a press; every other camera gesture uses another button or a
modifier. Ctrl and Shift keep their selection meaning while the brush is armed. An armed navigation-point pick or lighting explain
also comes first, because the author just asked for that click. The order lives in
`cy_editor_viewport::interaction`, where it is tested without a window.

## How a stroke ends

- Release records it.
- Escape abandons it, as it does a gizmo drag.
- A lost press (focus gone, or the button up with no release seen) records it. The author has seen that
  ground change, and one undo removes it.
- Gizmo drags keep their behaviour on a lost press; this change does not touch them.
- Changing the document or the terrain abandons it, because it belongs to neither.

The pointer moves faster than the brush is wide, so samples are filled in along the ground between
two hits, a quarter of a radius apart. Leaving the terrain breaks the trail, and coming back resumes it
without a line across the gap.

## The ring

The editor draws it as interface, like the marquee: 64 pieces on the evaluated surface, hidden where a
hill is in front. It is not in the engine's frame, so it costs the runtime nothing and never appears in
a capture of the game. Other objects do not hide it.
