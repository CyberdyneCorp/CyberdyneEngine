# samples/plants

[`content/vegetation`](../../content/vegetation/README.md)'s trees, bushes and ferns as a renderer loads
them. The [third-person sample](../14-third-person/README.md) grows them on its hillside, the
[RTS map](../../docs/guides/rts-map.md) draws its forest as them, and the editor's viewport draws the ones an
author paints.

| | |
|---|---|
| `cy_plant_cook` | packs every species, with its textures' mips, into `vegetation.cyplants` in the build tree |
| `plant_set.h` | reads that file back |
| `plant_look.h` | each plant's material numbers, how it stands in the wind, and when each level is drawn |
| `plant_draw.h` | the plants in a game's own frame: `PlantDraw` for materials, geometry, wind and pipelines, `choose_draws` for the levels on screen and in the sun's map, `scale_to_fill` for one the size of the mesh it stands in for |
| `breeze.h` | the wind at a frame, for a game's trees and grass |

`cy_cooked_plants` is the target that makes the file; its `CY_COOKED_PLANTS_FILE` property is where.
