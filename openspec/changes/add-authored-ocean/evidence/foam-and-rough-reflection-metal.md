# Persistent crest foam and rougher reflections: Metal A/B

Real CyberdyneEngine captures, Apple M3 Pro / Metal, 1280 × 720, 60 frames at
30 fps. Use the same `--water-camera --seconds 2 --fps 30 --width 1280
--height 720 --no-frame-files --still FRAME.png --still-frame N --budget
BUDGET.csv --frames DIR` within each pair. Daylight is frame 15 with opt-in
detail; the legacy control omits it. Storm is frame 29 with an authored fixed
wind of 18.5 m/s at 20°, a 240 km fetch and visual detail 0.9. The storm's
earlier-detail baseline is commit `c6c59cd4e9a2db251ab23a0b67e74e36373555bc`.
The extra crop holds the new material and roughness fixed and toggles only
`--no-water-trails`.

| View | Same authoritative hash before/after | Median CPU patch time before → after | Water GPU time |
| --- | --- | ---: | --- |
| Daylight, detail | `0x8EB483210F16164E` | 0.430 → 0.543 ms | unavailable |
| Storm, detail | `0x6AF6C0FD04AC304C` | 0.428 → 0.537 ms | unavailable |
| Daylight, legacy | `0x8EB483210F16164E` | 0.323 → 0.322 ms | unavailable |

The legacy still is pixel-identical before and after. The storm isolation
pair differed on 284,735 full-frame pixels with no change to the new
reflection filter or the scene. Each main take reported zero RHI validation
errors. These CPU times are diagnostic, not representative budgets. Shader
header regeneration and Vulkan 1.2 SPIR-V validation passed; Vulkan runtime
was not exercised by these captures. The CPU pulse test verifies that foam
remains after emission stops, drifts, decays, and stays in place through a
grid recenter; the material renders that history on Metal.
