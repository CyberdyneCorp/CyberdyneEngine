## 1. Spectrum

- [x] 1.1 Give each train its share of the band's variance, so the surface carries the reported significant height.
- [x] 1.2 Add an authored swell band and read it from the Ocean document.
- [x] 1.3 Build a seeded 48-train detail spectrum and evaluate it per pixel with footprint filtering, unresolved roughness and folding foam.
- [x] 1.4 Light thin crests from behind.

## 2. Shore

- [x] 2.1 Model shoaling, breaking, breaker type, travel-time phase, bore profile and run-up in `cy::water::surf`.
- [x] 2.2 Lay the surf and the swash lens over the world sample's water mesh, restitch ring edges, and feed whitewater and wet sand from it.
- [x] 2.3 Fade the film at the waterline per pixel by default.

## 3. Verification

- [x] 3.1 Unit tests: surface energy, swell, detail spectrum, dispersion, shoaling, breaking onset, breaker type, profile, run-up, crest smoothing on a creased bed, coarse-cell rejection.
- [x] 3.2 Matched before and after captures with zero validation errors and the water cost on Vulkan.
