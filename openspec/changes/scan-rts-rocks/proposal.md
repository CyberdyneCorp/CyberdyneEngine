# The RTS map's rocks are scanned stone

## Why

The map's rocks were noisy spheres of 32 to 128 facets under a paving texture. Beside photographed ground they
read as folded card, and the paving's joints ran across them.

## What Changes

- `content/rocks` holds five CC0 scans, reduced to two levels each, with what the reduction flattens baked back
  as normals and one atlas for all of them.
- A `.cymap` names a rock set with `rocks <file>`. The kit's gold mine, gold rock, rock pile, outcrop and boulder
  are then made of the scans. A map that names none keeps the noisy spheres.
- Each scan is stretched to the exact bounds of the sphere it replaces.
- The RTS map's renderer draws a material's normal and data textures, as the third-person demo's already did.
- The pile's four cut blocks become a row of small rocks, so the whole pile meets the ground.
- The map's gold is half a metal, so it reads as gold and not as brown.

## Impact

- Specs: `terrain`.
- Code: `samples/13-rts-api`, `tools/content/make_rocks.py`. No engine module changes.
- The repository grows by 6.5 MB of content and the cooked map from 28 to 36 MB.
- No placement, collision, walkable cell or gameplay result changes.
- The third-person hillside keeps its rocks: it already holds the eight content textures a map may have.
