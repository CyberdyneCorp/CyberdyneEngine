## Why

The world sample already renders spectral waves, depth attenuation, planar reflections, foam, and caustics. Its sea is configured in code, and near-field surface detail is limited by its mesh sampling. Designers need a reusable ocean asset rather than a sample-only effect.

## What Changes

- Author one global Ocean in the scene editor and persist it in the world.
- Provide a reusable C++ reader for that contract, and consume it in the game-like world sample.
- Add opt-in, footprint-filtered short-wave surface normals and a roughness-dependent sun highlight without changing wave queries or buoyancy.

## Impact

- Affected capability: water.
- Affected code: editor scene actors, CyberWater, and the world sample.
- This slice does not replace the editor viewport renderer or implement underwater effects.
