## 1. The maps

- [x] `pipeline/lamp_shadows.h`: cells, faces, who has one, what changed, which tiles to draw
- [x] The atlas: kept from frame to frame, a stale tile emptied and drawn
- [x] More than 16 lights in a frame: a world with 17 drew nothing
- [x] Shadow views past 28 in the assembly, and their sets in the frame's bindings

## 2. The surfaces and the fog

- [x] `lampShadowVisibility` in `cy/frame.slang`; every embedded header that reads the block regenerated
- [x] The fog's march reads the lamps' tiles

## 3. The authored frame and the editor

- [x] Casters watched, tiles planned, nothing new without a shadowed lamp
- [x] A lamp's size in the inspector and in the lights that are added from now on

## 4. Tests and records

- [x] `integration.render_pipeline`'s cases of the choice and of what is kept; `smoke.editor_spot_shadows`'s of the pictures
- [x] Faults put back and caught, costs, pictures
- [x] Guides and coverage notes

## 5. Not done here

- [ ] D3D12
