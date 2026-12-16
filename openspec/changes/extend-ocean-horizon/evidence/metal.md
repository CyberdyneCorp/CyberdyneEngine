# Detailed ocean on Metal

Final corrected reflected-sky version versus c5ca6975 (#185), with matched
scene, camera, seed, lighting and settings. The lower camera and elevated
orbit both use actual engine output. The sky projection correction softens
the dark band in the elevated view without requiring an image edit.

![Matched Metal captures of the orbit and water camera](ocean-horizon-metal.png)

## Reproduction

Use the [sample instructions](../../../../samples/10-world/README.md#checking-the-ocean-horizon-on-a-device)
with the default seed and the sample Ocean actor. The elevated orbit crosses
Z = 1,632 m between frames 14 and 15 and X = 1,056 m between frames 15 and 16.
The low camera crosses X = 1,152 m between frames 15 and 16. Inspect both sides
of each crossing. Weather and simulated time change every frame of this take.
The integration test separately moves the eye 0.2 mm across both axes at fixed
time to isolate any jump caused by recentering.

| Final device run | Digest in both builds | Changed pixels in still | Median CPU ocean ms, base → after |
| --- | --- | ---: | ---: |
| elevated | `0xE6F4001508B723FB` | 214,211 | 0.549 → 0.255 ms |
| low | `0x8EB483210F16164E` | 450,796 | 0.642 → 0.324 ms |
| legacy | `0xE6F4001508B723FB` | 0 | 0.339 → 0.350 ms |
| unshaded | `0xE6F4001508B723FB` | 0 | 0.563 → 0.546 ms |

Each of eight takes rendered 60 frames with zero RHI validation errors. The
two compatibility still pairs matched byte for byte. Detailed views added
256 triangles on all frames. GPU timestamps were unavailable.

The image regression checks an open strip to the left of the island.
The base shows the underside of the dome in place of water. The first
pass extends the water but clips the reflected dome at the sea plane,
leaving a band with minimum luma 66 against distant water at 119.5.
The revised draw zeros clip Z for sky and stars only, preserving the
terrain clip in the reflection.
