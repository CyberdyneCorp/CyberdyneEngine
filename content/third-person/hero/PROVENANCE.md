# `content/third-person/hero/` — licence and provenance

The third-person demo's hero: an armoured soldier and the six motions it plays.

## Licence

**Third-party, CC0 1.0** (<https://creativecommons.org/publicdomain/zero/1.0/>): any use, commercial
included, redistribution allowed, no credit required. They are credited here all the same. Both pages
were read on 2026-12-23.

| files | work | author | where the licence is stated |
|---|---|---|---|
| `soldier.glb`, `soldier_*.png` | [Sci-fi soldier](https://opengameart.org/content/sci-fi-soldier) | Irondust | on the page; the archive carries no licence file |
| `motions.glb` | [Universal Animation Library](https://opengameart.org/content/universal-animation-library), its free edition | Quaternius | on the page, and in the archive's `License.txt` |

## What the files are

| file | what it holds |
|---|---|
| `soldier.glb` | 3392 triangles on a 63-joint skeleton, 1.8 m tall, facing -Z, at rest in the motions' own rest pose |
| `motions.glb` | the library's idle, walk, jog, jump start, jump loop and landing |
| `soldier_albedo.png`, `soldier_normal.png` | base colour (sRGB) and tangent-space normal, green up |
| `soldier_orm.png` | R ambient occlusion, G roughness, B metalness |
| `soldier_emission.png` | the visor's glow, sRGB |

The skin was painted for specular-gloss shading; the maps are its conversion to metal-roughness. The
visor's glow is regraded from one flat blue to a run from deep blue to cyan.

## How to check it

`originals.json` holds the SHA-256 of both archives. Download them from the pages above under those
names; the script refuses one that does not match, and `--check` compares what it makes with what is
committed. It needs Blender 5.2, Pillow and numpy. A build runs none of them.

```
python3 tools/content/make_hero_assets.py --originals <dir> --check
```
