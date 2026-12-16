# Same-camera reflection A/B on Metal

Apple M3 Pro, 1280 × 720, 60 frames at 30 fps. Use the 10-world sample with
`--water-camera --water-detail --seconds 2 --fps 30 --width 1280 --height 720
--no-frame-files --still FRAME.png --still-frame N --frames DIR`. Baseline
adds `--no-water-sky-probe`. Daylight is frame 15; storm is frame 29 with the
same 18.5 m/s, 20°, fetch 240 km authored fixture used in #185. The image's
upper pair is daylight; the lower pair is rough sea.

| Scene | Changed pixels | Same authoritative hash |
| --- | ---: | --- |
| Daylight | 69,070 | `0x8EB483210F16164E` |
| Storm | 75,579 | `0x6AF6C0FD04AC304C` |
| Compatibility | 0 | `0x8EB483210F16164E` |

Zero RHI validation errors in all takes. The no-probe daylight still and
legacy still also matched the corresponding #185 captures byte-for-byte.
The host packing assertions passed; the render test translation unit compiled
and both embedded Vulkan 1.2 shader modules passed `spirv-val`. No native
Vulkan render, GPU-budget claim, SSR, or local cubemap probes.
