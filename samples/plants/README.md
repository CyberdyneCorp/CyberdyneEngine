# samples/plants

[`content/vegetation`](../../content/vegetation/README.md)'s trees, bushes and ferns as a renderer loads
them. The [third-person sample](../14-third-person/README.md) grows them on its hillside, and the
editor's viewport draws the ones an author paints.

| | |
|---|---|
| `cy_plant_cook` | packs every species, with its textures' mips, into `vegetation.cyplants` in the build tree |
| `plant_set.h` | reads that file back |
| `plant_look.h` | each plant's material numbers, how it stands in the wind, and when each level is drawn |

`cy_cooked_plants` is the target that makes the file; its `CY_COOKED_PLANTS_FILE` property is where.
