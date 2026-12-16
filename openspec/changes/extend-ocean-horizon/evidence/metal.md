# Detailed ocean on Metal

The panel compares c5ca6975 (#185) with the first annulus build. Its dark
horizontal band prompted a correction to the reflected sky projection. The
panel predates that correction. A fresh device check remains open.

![Matched Metal captures of the orbit and water camera](ocean-horizon-metal.png)

## Reproduction

Use the [sample instructions](../../../../samples/10-world/README.md#checking-the-ocean-horizon-on-a-device)
with the default seed and the sample Ocean actor. The elevated orbit crosses
Z = 1,632 m between frames 14 and 15 and X = 1,056 m between frames 15 and 16.
The low camera crosses X = 1,152 m between frames 15 and 16. Inspect both sides
of each crossing. Weather and simulated time change every frame of this take.
The integration test separately moves the eye 0.2 mm across both axes at fixed
time to isolate any jump caused by recentering.

| First device run | Digest in both builds | Changed pixels in still | Median CPU ocean ms, base → first pass |
| --- | --- | ---: | ---: |
| Elevated | 0xE6F4001508B723FB | 214,211 | 0.551 → 0.237 |
| Low | 0x8EB483210F16164E | 450,328 | 0.551 → 0.235 |
| Default | 0xE6F4001508B723FB | 0 | 0.326 → 0.325 |
| Detail with shading disabled | 0xE6F4001508B723FB | 0 | 0.549 → 0.536 |

Each of eight takes rendered 60 frames with zero RHI validation errors. The
two compatibility still pairs matched byte for byte. Detailed views added
256 triangles on all frames. GPU timestamps were unavailable.

The image regression checks an open strip to the left of the island.
The base shows the underside of the dome in place of water. The first
pass extends the water but clips the reflected dome at the sea plane,
leaving a band with minimum luma 66 against distant water at 119.5.
The revised draw zeros clip Z for sky and stars only, preserving the
terrain clip in the reflection.
