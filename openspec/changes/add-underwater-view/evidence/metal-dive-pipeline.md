# Metal dive pipeline specialization

- Before: `e77ec1ec` uses the same discard-capable fragment for ordinary world
  geometry, both water scene copies and the optional submerged main view.
- After: no discard or underwater medium code in the ordinary fragment. The
  refraction pass always uses the ordinary pipeline. The mirrored reflection
  does as well, except for the submerged eye's separate above-water interface
  lookup. Only the opt-in dive creates the specialized pipeline, on first use.
  It was already warmed by the sample's first warm-up shot before the take.
- Ordinary SPIR-V is identical to pre-dive `c5ca6975`. Generated MSL and SPIR-V
  were checked for discard exclusively in the dive fragment; both entries
  passed Xcode native Metal compilation and `spirv-val --target-env vulkan1.2`.
- Apple M3 Pro / Metal: each before/after take has 48 frames at 1280×720 with
  seed 20260913, 8 regions, 2 seconds at 24 fps and the same shore fixture.
  Ordinary frame 20 and dive frames 11, 14 and 20 compare byte-for-byte, with
  zero RHI validation errors and world digest `0x6E6ED3D7C087C37F` in all takes.
  The accompanying panel uses the actual ordinary and submerged frame 20
  captures, reduced identically for side-by-side presentation.
- A successful specialization is not a promise about absolute frame budget,
  all hardware, underwater timing or runtime Vulkan.
