## Why

Next to the Unreal Engine 5 Water plugin the open sea read calm and the shore had no surf. The
spectral surface carried a quarter of the variance its spectrum reported (each train took the
whole band's peak amplitude divided by the number of trains in it), so the significant height on
screen was half the reported one. The pixel detail was seven fixed ripples, so crests had no
multi-scale texture. At the shore, waves kept their offshore shape until a run-up tag painted
foam on them, and the water's edge was the mesh's intersection with the terrain unless two
opt-in flags were set.

## What Changes

- The surface carries the spectrum's own energy, and an authored swell band (height, period,
  direction) joins the wind sea.
- A 48-train detail spectrum (Pierson-Moskowitz tail, cosine spreading about the wind,
  seeded phases and directions) replaces the fixed ripples; trains the mesh cannot draw become
  roughness, and whitecaps follow the detail's folding as well as the mesh's.
- Thin crests glow from behind (wave-scale subsurface transmission).
- `cy::water::surf` models the shore: linear dispersion, Green's-law shoaling, depth-limited
  breaking at the 0.78 breaker index, the Iribarren number for spilling, plunging or surging,
  a travel-time phase that turns crests to the depth contours, a bore after the break and
  Hunt's run-up for the swash.
- The world sample lays the surf over the spectral sea wherever the bed is resolved, by default
  in the detailed shaded path, with whitewater, a thin swash lens and the wet-sand history fed
  from it. The film fade at the waterline is on by default.

## Capabilities

### Modified Capabilities

- `water` gains a correct spectrum energy, a swell band, a per-pixel detail spectrum and a surf
  model.

## Impact

The simulation's significant height doubles for the same wind (the reported value is now what
the surface carries); buoyancy and queries see the corrected sea. The surf, detail spectrum and
crest glow are presentation only. Ocean documents gain three optional swell fields; files
without them have no swell. `--water-coastal-swash` and `--water-breaker-variation` are gone
(the surf is the default); `--no-water-surf` turns it off.
