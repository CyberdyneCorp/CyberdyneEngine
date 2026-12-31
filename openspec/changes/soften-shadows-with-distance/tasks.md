## 1. The filter

- [x] `ShadowBlocks`: the nearest of each 16 by 16 texels, kept with the maps it is of
- [x] `softMapVisibility` in `cy/frame.slang` for the sun, spots and point lamps; headers regenerated
- [x] One width in every map of the sun; cascades that move by the filter's own lattice

## 2. The frame and the editor

- [x] The sun's blocks after its maps, the lamps' after theirs, nothing of it without a light with a size
- [x] Programs without any of it for frames without a light with a size
- [x] A sun's size in the Inspector and in `scene.set-light-size`, and in the suns the menus add

## 3. Tests and records

- [x] The edges against rays, still under a moving camera, unchanged without a size
- [x] Faults put back and caught, costs, pictures
- [x] Guides and coverage notes

## 4. Not done here

- [ ] D3D12
- [ ] Soft edges in the fog's beams
