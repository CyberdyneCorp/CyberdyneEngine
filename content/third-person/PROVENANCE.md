# `content/third-person/` — licence and provenance

## What is here

| file | what it is |
|---|---|
| `hillside.cymap` | the third-person demo's level source: the terrain's modifier stack, its layers, its materials, its foliage rules and its placements, written by hand in this repository |
| `hero/` | the hero's character and motions, third-party, CC0 1.0 — [their record](hero/PROVENANCE.md) |
| `README.md` | what the level holds and how to change it |

## Licence

**The same licence as the rest of this repository** — see [`LICENSE`](../../LICENSE) — for the
level's source. **`hero/` is third-party work under CC0 1.0**, and so are the ground and stone
textures the level names and the trees, bushes and ferns of
[`content/vegetation`](../vegetation/PROVENANCE.md) the demo draws, which are cooked into a file of
their own beside the level. `THIRD_PARTY.md` lists them all.

## What the cooked level is made of

Everything the cooked package holds is a pure function of `hillside.cymap`, the code that cooks it
and images already in this tree:

- **The terrain, its painting and the forest** are computed by the engine (`cy::terrain`,
  `cy::foliage`) from the source's seed and statements.
- **Every mesh** of the kit is built from primitives by `samples/13-rts-api/map/map_meshes.cpp`. The
  hero is cooked apart, by `cy_hero_cook`, from `hero/`.
- **The textures** are the photographed ground and stone of `content/terrain/textures`
  ([their record](../terrain/textures/PROVENANCE.md), CC0 1.0), the project's own
  `content/beauty/textures/copper_albedo.png` ([its record](../beauty/textures/PROVENANCE.md)), and
  the terrain's albedo, which the cook bakes.
- **The sounds** the sample plays are synthesised by `samples/14-third-person/host/sounds.cpp` from a
  fixed sequence; no sound is a file.

## How to check it

```
just build-engine                          # cooks build/<profile>/samples/14-third-person/hillside.cypak
ctest -R third_person                      # the run on it, headless and drawn
```
