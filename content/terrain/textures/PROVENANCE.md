# `content/terrain/textures/` — licence and provenance

Photographed textures for terrain layers — grass, dirt, rock, sand, gravel, meadow and field — and
two for built stone, paving and masonry.

## Licence

**Third-party, CC0 1.0** (<https://creativecommons.org/publicdomain/zero/1.0/>). They are derived from
texture sets published by [Poly Haven](https://polyhaven.com), whose licence page
(<https://polyhaven.com/license>, read 2026-12-23) releases every asset under CC0: any use, commercial
included, redistribution allowed, no credit required. They are credited here all the same.

| files | Poly Haven asset |
|---|---|
| `grass_*.png` | [`leafy_grass`](https://polyhaven.com/a/leafy_grass) |
| `dirt_*.png` | [`brown_mud_dry`](https://polyhaven.com/a/brown_mud_dry) |
| `rock_*.png` | [`rock_face_03`](https://polyhaven.com/a/rock_face_03) |
| `sand_*.png` | [`dense_sand`](https://polyhaven.com/a/dense_sand) |
| `gravel_*.png` | [`gravelly_sand`](https://polyhaven.com/a/gravelly_sand) |
| `meadow_*.png` | [`forrest_ground_01`](https://polyhaven.com/a/forrest_ground_01) |
| `field_*.png` | [`farm_soil`](https://polyhaven.com/a/farm_soil) |
| `paving_*.png` | [`stone_floor`](https://polyhaven.com/a/stone_floor) |
| `masonry_*.png` | [`stone_brick_wall_001`](https://polyhaven.com/a/stone_brick_wall_001) |

## What the files are

Tileable PNGs made from the 1K JPEG originals. Colour and normal are 1024 x 1024, `_data` is 512 x 512:

| suffix | what it holds |
|---|---|
| `_albedo` | base colour, sRGB; patches broader than about a tenth of the picture are evened out, because they are what shows as a repeat; paving and masonry are also graded from dark brown to a pale stone, none of it bluer than it is green; seven bits a channel, to keep the file small |
| `_normal` | tangent-space normal, linear; green rises with the row, as `content/beauty`'s does. The originals' rises up the picture, so it is negated. Seven bits in x and y; z is not stored (blue is 255) and is recovered from them |
| `_data` | R roughness, G ambient occlusion, B metalness (none), A height |

`materials.txt` is the engine's own: the list the editor reads, with each ground's colour, repeat and name.

## How to check it

`originals.json` holds the SHA-256 of every original. The script refuses one that does not match, and
`--check` compares what it makes with what is committed:

```
python3 tools/content/make_ground_textures.py --originals <dir> --fetch --check
```
