# Coast fixture: shallow optics A/B on Metal

At the same camera, seed, material, frame (15) and resolution (1280 × 720),
compare two 60-frame, 30 fps takes. Use `cy_sample_world --water-detail
--water-shore-fixture --width 1280 --height 720 --seconds 2 --fps 30
--still-frame 15 --no-frame-files --frames DIR --still FILE.png`, adding
`--no-shallow-optics` for the baseline. The labelled fixture is a real
terrain shelf rendered through the world sample; it does not replace the
normal terrain unless requested with that flag.

The shoreline A/B changed 404,107 pixels and retained authoritative digest
`0xB24D3C6959D477E7`. The deeper fjord comparison changed 83 pixels by at most
one 8-bit step and retained `0x8EB483210F16164E`. Both pairs reported zero
RHI validation errors. The legacy low-camera still remains byte-identical
to the equivalent capture from `efc2527f`. Water GPU time was unavailable.
The new look is a bounded shallow material approximation, not an underwater
pass or a replacement for authored coastal wave breaking.

Local `unit.water` and `integration.water_foam` passed; OpenSpec and embedded
header regeneration passed. Both shader SPIR-V modules passed Vulkan 1.2
validation. The dedicated Vulkan render regression was checked for host
syntax but not executed on this Metal device.
