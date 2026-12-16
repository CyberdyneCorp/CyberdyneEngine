## Why

A displaced planar lookup has weak coverage at the frame edge and carries too much coherent landscape into distant rough water. A low-frequency directional fallback should agree with the scene sky and keep nearby silhouettes instead of stretching the last texel.

## What Changes

- Blend a cloud-aware sky radiance probe into the opt-in planar ocean shader when distance, roughness, or screen coverage make the planar picture less representative.
- Keep the compatibility path and the optical/physics contract unchanged.
- Provide `--no-water-sky-probe` for a matched capture and a fallback if desired.

## Capabilities

### Modified Capabilities

- `water`: opt-in rough planar ocean has a directional environment fallback.

## Impact

Touches the 10-world sample frame, sky-light snapshot, and embedded water shaders. No change to authoring, collision, or networking. This is a sky environment probe, not local reflection probes, SSR, or ray tracing.
