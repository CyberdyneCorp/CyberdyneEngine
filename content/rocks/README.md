# `content/rocks/` — scanned rocks

Five rocks reduced from CC0 scans of 59 000 to 109 000 triangles each
([licence and provenance](PROVENANCE.md)). The RTS map's boulders, outcrops, piles and gold rocks are
made of them.

![The RTS map's rocks before, left, and made of these scans, right](../../docs/design/images/rts-rock-models.png)

| rock | triangles a level | size as scanned | texels in the atlas |
|---|---|---|---|
| `crag` | 1 800, 260 | 2.5 x 1.9 x 2.5 m | 1024 x 1024 |
| `block` | 800, 200 | 2.4 x 1.5 x 3.1 m | 512 x 512 |
| `ledge` | 900, 219 | 2.5 x 0.9 x 1.2 m | 512 x 512 |
| `slab` | 700, 180 | 1.4 x 0.5 x 0.7 m | 512 x 512 |
| `round` | 700, 180 | 0.7 x 0.7 x 1.2 m | 512 x 512 |

| file | what it is |
|---|---|
| `rocks.rockset` | the meshes; `samples/13-rts-api/map/map_rocks.h` has the layout |
| `rocks_albedo.png` | colour, sRGB. The scans run from grey to orange, so each is graded to one stone and its broad light and dark patches are evened out |
| `rocks_normal.png` | the scan's surface over the near level's, green rising with the row |
| `rocks_data.png` | R roughness, G ambient occlusion, B metalness (none) |

All five share the atlas, so one material draws them. A `.cymap` takes them up with three lines:

```
texture rocks content/rocks/rocks_albedo.png content/rocks/rocks_normal.png content/rocks/rocks_data.png
rocks content/rocks/rocks.rockset
material rock 0.62 0.60 0.56 1 0 texture rocks meets-ground
```
