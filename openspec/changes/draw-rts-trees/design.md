# Design

## The trees are only drawn

The map's forest is `foliage::generate_region` over the terrain, and nothing in the game reads it: no tree blocks
a unit, is chopped, felled or selected, or is on the minimap or in the bounced light. So the cook is untouched and
the renderer alone decides what a species looks like.

## Size

The plants are 2 to 9 m tall and the kit's trees 1 to 4.5 m. A plant is scaled to the old height, and across so that
its bounds cover the old area. One scale for both was tried first: the bushes came out as twigs, because the shrub is
narrow for its height.

## Levels from overhead

The last level is a few upright cards. From the player's camera they are a star on the grass. `Detail::coarsest`
stops the picture at the level before by holding the coverage above its cross-fade. Casters are chosen from that level
and may still be the cards, whose shadow is a tree's.

## Tiers

| Tier | Coverage scale | Shadow |
|---|---|---|
| high | 1.0 | one level coarser |
| medium | 0.8 | one level coarser |
| low, baked | 0.5 | two levels coarser |

## Colour

The RTS multiplies each plant's tint by one of its own (`plant_tint` in `map_render.cpp`); the shared look and
textures are not touched, so the third-person demo and the editor draw as before. The map draws no sky, so every
crown is lifted by 1.4 or it reads as a hole beside the units, and the fir by more. The shrub's leaf is as red as it
is green, which over grass reads as dead, so its red is held back and its green raised.

## Draws

The kit's trees were merged into one draw per 32 m of map. The plants are an instance each, with draws of the same
part next to each other in the sorted list, so the recorder draws them instanced. More draws are submitted; the
costs are in `evidence/cost.txt`.
