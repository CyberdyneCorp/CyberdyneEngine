## Why

The authored-ocean sample can show caustics and refraction from above, but a submerged camera
does not yet see the body's own participating medium or the underside of the interface.

## What Changes

- Add an opt-in shoreline dive presentation with above, surface-crossing and below views.
- Integrate the submerged portion of the view ray with the existing water extinction and
  in-scattering coefficients.
- Reuse the sample's scene-copy passes for an underwater Snell window, Fresnel response and
  total internal reflection; keep the legacy above-water path and simulation intact.
- Validate the capture against the authoritative digest of the same shoreline fixture.

## Capabilities

### Modified Capabilities

- `water`: The world sample exercises the existing underwater-state contract through native
  graphics rendering, without changing physics or water query behavior.
