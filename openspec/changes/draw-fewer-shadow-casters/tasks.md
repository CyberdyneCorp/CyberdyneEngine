## 1. Depth alone

- [x] 1.1 Shadow pipelines with no fragment stage and no colour attachment, but for what is cut out
- [x] 1.2 The sun's, the spots' and the lamps' maps as one sampled depth texture each
- [x] 1.3 The entry point that emptied a tile's colour removed, and the embedded shaders generated again

## 2. Casters nobody sees

- [x] 2.1 `shadow_is_unread` and `shadow_is_tiny` in the shadow caster cull
- [x] 2.2 The world map's own mask in the assembled frame
- [x] 2.3 Lamps and spots leave out what is under their texel
- [x] 2.4 The same picture, byte for byte, on the device

## 3. Coarser triangles

- [x] 3.1 `coarse_casters`: closed meshes stay closed, joints stay apart
- [x] 3.2 The coarsest list that a map cannot tell from the mesh, by the map being drawn
- [x] 3.3 The same picture but for a texel's worth of edge

## 4. Records

- [x] 4.1 Each fault put back and seen to fail (`evidence/falsification.txt`), and the cost (`evidence/cost.txt`)
- [x] 4.2 The lighting guide, the modules' READMEs, the coverage note
