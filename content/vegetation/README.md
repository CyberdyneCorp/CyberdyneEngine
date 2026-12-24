# `content/vegetation/` — trees, bushes and ferns

Four species for a real-time forest, reduced from CC0 models of one to five million triangles each
([licence and provenance](PROVENANCE.md)).

![The third-person demo's hillside with the kit's trees, left, and these, right](../../docs/design/images/third-person-trees.png)

| species | shapes | triangles a level | height as modelled |
|---|---|---|---|
| `fir` | 2 | 5 800, 1 380, 12 | 8.7 m, 7.7 m |
| `broadleaf` | 1 | 8 393, 1 959, 12 | 4.5 m |
| `shrub` | 2 | 2 520, 650, 12 | 2.6 m, 1.9 m |
| `fern` | 2 | 2 380 and 2 250, 12 | 0.4 m, 0.3 m |

The first two levels are the wood, simplified, and the foliage as crossed cards showing sprays of the
model's own leaves. The last is a few crossed cards showing the whole plant.

| file | what it is |
|---|---|
| `<species>.plant` | the mesh, laid out as below |
| `<species>_leaf.png` | colour, sRGB, with the cut-out in alpha |
| `<species>_detail.png` | R, G the normal over the card; B how open the texel is to the sky |
| `<species>_<wood>.png` | the wood's colour |

`cy_plant_cook` (`samples/plants/`) packs them, with their mips and as BC7, BC5 and BC4 blocks, into the file the third-person demo,
the RTS map and the editor load.

`plants.txt` lists what the editor's foliage brush paints, one species a line: its key, whether it is a
plant or grass, the spacing in metres, the least and greatest scale, the lean in degrees and the name
shown. A key's plants are placed from its numbers, so changing a species' numbers moves or resizes the
ones already painted.

## `.plant`

Little-endian, in this order:

1. `CYPLANT1`, the material count and the shape count (u32 each);
2. a 16-byte name a material; `leaf` is the cut-out one;
3. for each shape its height in metres (f32) and its level count; for each level its part count; for
   each part its material, first vertex, vertex count, first index and index count (u32 each);
4. the vertex count and the index count;
5. the vertices, 36 bytes each: position (f32 x3), UV (f32 x2), normal (snorm16 x3 and two bytes of
   padding), then height, radius, openness and wind phase (unorm16 each);
6. the indices (u32), relative to their part's first vertex.
