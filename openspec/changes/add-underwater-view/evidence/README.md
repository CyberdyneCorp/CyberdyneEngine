# Metal shoreline dive evidence

This is one generated sequence through the low-poly shoreline fixture, not a comparison to Unreal.

- Apple M3 Pro / Metal, 1280 × 720, seed 20260913, 8 regions, 2 seconds at 24 frames/s,
  water detail on. The regular camera and the opt-in dive drawn on this fixture each report
  48 frames with zero RHI validation errors and simulation digest `0x6E6ED3D7C087C37F`.
- Selected dive frames: 11 at -0.9878 m signed water depth (above); 14 at 0.0912 m
  and 0.6425 camera-submersion fraction (crossing); 20 at 2.0263 m (below).
- The visible bright window in frame 20 is the refracted above-water skyline. The dark outer
  region is the approximate internally reflected underwater view, not a flat tint.
- In an additional legacy check, all eight original default images matched the base build
  `c5ca6975` byte-for-byte (960 × 540, same seed, 4 regions, 2 seconds at 4 frames/s).
- Native Metal `unit.water` and `smoke.world_water_dive` passed. The latter also rejects
  black proof frames or mismatched simulation digests. Both updated fragment shaders passed
  offline Vulkan 1.2 validation. There was no runtime Vulkan capture.
