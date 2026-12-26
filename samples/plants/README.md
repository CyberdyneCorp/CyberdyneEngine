# samples/plants

[`content/vegetation`](../../content/vegetation/README.md)'s trees, bushes and ferns as a renderer loads
them. The [third-person sample](../14-third-person/README.md) grows them on its hillside, the
[RTS map](../../docs/guides/rts-map.md) draws its forest as them, and the editor's viewport draws the ones an
author paints.

| | |
|---|---|
| `cy_plant_cook` | packs every species, with its textures' mips, into `vegetation.cyplants` in the build tree |
| `plant_set.h` | reads that file back |
| `plant_images.h` | the images as block formats, and decoded for a device that samples none |
| `plant_compress.h` | the images into block formats: in the cook alone, so a game has no encoder |
| `plant_look.h` | each plant's material numbers, how it stands in the wind, and when each level is drawn |
| `plant_draw.h` | the plants in a game's own frame: `PlantDraw` for materials, geometry, wind and pipelines, `choose_draws` for the levels on screen and in the sun's map, `scale_to_fill` for one the size of the mesh it stands in for |
| `plant_trunks.h` | the trees' trunks where the trees stand, for a solver |
| `breeze.h` | the wind at a frame, for a game's trees and grass |

**The images are blocks**, as the cook leaves them: 13.4 MB on the device where RGBA8 took 43.7 MB.

| image | format | why |
|---|---|---|
| a leaf's colour and cut-out, a wood's colour | BC7 | each mip's coverage is still within 0.03 of the first's, so a far tree does not thin |
| a leaf's normal | BC5 | two channels each with its own line; BC7 bends these normals three to four times as far |
| how open a leaf's texel is to the sky | BC4 | the third channel of `<species>_detail.png`, which BC5 has no room for |

`samples_plant_blocks` asks the device. One without all three is given the images decoded, at full size: colour
to four channels, a normal to two and openness to one. A device that takes no SPIR-V draws no plants and loads
none.

**A tree's trunk is solid.** `plant_look.h` declares it as a line of points with a thickness at each, measured
from the model; `integration.plant_trunks` cuts the model at each point and compares. `trunks_of` places it with
every plant's scale, turn and lean, and `cy::game_backend::TrunkColliders` makes one static body for each kind
of tree in each 16 m cell. The bush and the fern declare no trunk and stop nothing. A new tree needs a line in
`trunk_of`, or it is walked through.

`cy_cooked_plants` is the target that makes the file; its `CY_COOKED_PLANTS_FILE` property is where.
