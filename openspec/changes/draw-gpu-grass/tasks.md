# Tasks

## 1. The expansion

- [x] 1.1 `GrassField::plan`: patches in reach and in view, nearest first, held to the ceiling
- [x] 1.2 Density falloff that shrinks a blade before it goes and widens the ones left
- [x] 1.3 `grass_expand.slang`: the processor's blades on the device, each at a fixed place
- [x] 1.4 The interaction field on the device: primitives and the trail

## 2. The drawing

- [x] 2.1 Blades of nine and five vertices in the depth prepass and the opaque pass, drawn indirectly
- [x] 2.2 Motion vectors, received shadows, GI and fog, light through a blade, the ground's colour
- [x] 2.3 `cy/foliage_wind.slang` behind one function
- [x] 2.4 Tiers, the off switch, and the fallback with its reason
- [x] 2.5 An invariant position, so that the opaque pass shades every blade the prepass drew

## 3. The placement

- [x] 3.1 `cover_ground`, with the cells refused counted by reason
- [x] 3.2 The third-person hillside, trodden by its hero
- [x] 3.3 One gusting breeze for the sample's trees and grass, no harder after an hour than at the start
- [x] 3.4 A sway rate that does not depend on the wind's speed, in the shared response and its shader

## 4. Evidence

- [x] 4.1 `render.foliage_grass_gpu` and the cases of `integration.foliage_grass`
- [x] 4.2 Mutations, each red (`evidence/falsification.txt`)
- [x] 4.3 Cost by tier at 1080p (`docs/guides/third-person-demo.md`)

## 5. Left open

- [ ] 5.1 The renderer's budget arbiter driving density and distance
- [ ] 5.2 The wind field sampled where a blade stands
