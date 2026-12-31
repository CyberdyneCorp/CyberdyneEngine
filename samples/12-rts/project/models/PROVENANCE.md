# `models/` and `characters/` — licence and provenance

The strategy game's soldiers, archers, workers and buildings, which are made from the work of others, and the
smaller things round them, which are not.

## Licence

**Third-party, CC0 1.0** (<https://creativecommons.org/publicdomain/zero/1.0/>): any use, commercial included,
redistribution allowed, no credit required. They are credited here all the same. Every page was read on
2026-12-29, and every archive was fetched from it on 2026-12-30.

| what is made of it | work | author | where the licence is stated |
|---|---|---|---|
| `characters/swordsman.glb`, `archer.glb`, `worker.glb`: bodies, clothes, armour, skins and motions | [Modular RPG characters](https://opengameart.org/content/modular-rpg-characters), and its rig for animating | System G6 | on the page; the archives carry no licence file |
| the swordsman's shield | [Kite Shield 1](https://opengameart.org/content/kite-shield-1) | Lucian Pavel | on the page, which adds that credit is appreciated |
| the archer's bow | [Animated Longbow](https://opengameart.org/content/animated-longbow) | djonvincent | on the page |
| `models/buildings.glb`: the keep and the tower | [Medieval Gatehouse](https://opengameart.org/content/medieval-gatehouse) | Daniel Andersson (Daniel74) | on the page, and in the archive's licence file |
| `models/buildings.glb`: the barracks and the storehouse; `plan-barracks.glb`, `plan-storehouse.glb` | [Medieval House Pack](https://opengameart.org/content/medieval-house-pack), its second and third house | Daniel Andersson (Daniel74) | on the page, and in the archives' licence files |

The sword, the pick, the axe, the hammer, the hat, the quiver, the arrows, the bow's string, the cone roofs of
the towers, the flags' poles, the crates and the barrels are the project's own shapes, made by the same tool.

`arrow.glb`, `gold.glb`, `timber.glb`, `load-*.glb`, `scaffold-*.glb` and `refused.glb` are the project's own
and licensed as the rest of the repository is: `tools/content/make_rts_kit.py` makes them from nothing.

## What the files are

| file | what it holds |
|---|---|
| `characters/swordsman.glb` | 4,280 triangles on 19 joints, 1.8 m tall, facing -Z, its origin in the middle; idle, guard, strike, run, fall, lying |
| `characters/archer.glb` | 3,874 triangles on 19 joints; the same motions |
| `characters/worker.glb` | 2,792 triangles on 21 joints; idle, dig, chop, hammer, run, fall, lying |
| `characters/*.cyanimgraph` | the states that the game plays, one for each motion |
| `models/buildings.glb` | keep (4,824 triangles), tower (820), barracks (3,684), storehouse (5,020), banner (24), and the materials of both sides |
| `models/plan-*.glb` | the barracks and the storehouse in one colour, on the ground they take |

Each unit is one mesh with one material, and has a material for each side: `blue` and `red`. The dyes are
painted over the originals' cloth by hue and place. The motions are the originals', cut, blended and timed to
the game's blows, strokes and speeds, on a skeleton without fingers and toes.

The gatehouse, the houses and the characters come with colour pictures alone. So a building has one roughness for each
material, chosen here, and a unit has a map of its roughness and metal made here from its parts. The kite shield and the longbow
have normal maps, which are left out: from the game's camera a shield is a few dozen pixels, and a bow fewer.

## How to check it

`originals.json` holds the SHA-256 of the seven archives. Download them from the pages above under those names;
the script refuses one that does not match, and `--check` compares what it makes with what is committed. It
needs Blender 5.2, 7z, Pillow and numpy. A build runs none of them.

```
python3 tools/content/make_rts_models.py --originals <dir> --check
```
