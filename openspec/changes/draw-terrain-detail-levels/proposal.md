# Draw terrain at the level each tile needs

## Why

`terrain` derives coarser tiles and nothing draws them. The editor's viewport and the open world
draw every tile at full detail, on screen or not, and draw it again for the shadow map or for the
water's two pictures. That is affordable at a few hundred metres and grows with the square of the
size.

The editor's shadow map has a second fault. It is drawn from what the camera sees, so a hill just
outside the picture throws no shadow into it.

## What Changes

- `cy::terrain` gains `detail.h`: the hierarchy over a lattice of full-detail tiles, the error of
  each coarse tile in metres, and the choice of tiles for a camera by that error in pixels, with
  hysteresis. Neighbours differ by one level at most and draw the same vertices along the edge they
  share. It needs no renderer.
- The editor's viewport and `samples/10-world` draw the chosen tiles, and cull them for each view
  they draw: the camera, the shadow map, and the water's refraction and reflection.
- `AssemblyView::shadow_casters` gives the frame the casters outside the picture, for the shadow
  pass alone. The editor sets it. A frame that does not is unchanged.

Collision, navigation, queries, holes and brush picking keep reading full detail.

## Impact

- Specs: `terrain`, `rendering-lighting-and-shadows`.
- Code: `src/terrain`, `src/rendering/assembly`, `src/rendering/pipeline`,
  `samples/05b-editor-window/runtime`, `samples/10-world`.
- The RTS map is not changed: it is 128 m across.
- Not here: tiles are still all resident, so memory still grows with the area. Streaming them needs a
  cooked form of a tile and a mesh that exists in part; `design.md` says what is missing.
