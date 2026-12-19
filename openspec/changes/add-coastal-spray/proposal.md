# Add bounded shoreline spray to the world sample

## Why

Shoreline swash currently shows foam but nothing lifts from an incoming break.

## What changes

An opt-in sample uses the resolved shore break coverage for short, seeded
presentation-time bursts. Up to 384 free droplets use the existing dynamic opaque
draw; no new buffers, stages, shader headers, water fields or actor emitters.
The effect is a small-scale stylized geometry pass, not a volumetric mist or a
particle simulation that persists after the source crest stops breaking.

## Evidence

Apple M3 Pro / Metal, matched same camera and frame 15, 1280 × 720 source frames.
The only flag changed is `--water-coastal-spray` on a detailed swash fixture.
Both retain authoritative digest `0xB24D3C6959D477E7` and report zero RHI validation
errors. The enlarged crop in the attached composite makes small droplets legible.
The focused synthetic test covers a live short burst, weak foam exclusion and expiry.
No Vulkan runtime, temporal stability over gameplay or representative performance
budget is claimed. Persistent wet sand and volumetric mist remain separate.
