## Context

Seven grids consume 7,623 of 8,192 reserved vertices. Another full grid would exceed capacity and double the recenter step. The sky radius also sets atmospheric sampling distances.

## Decisions

Keep the dome and lighting inputs intact. Zero the emissive clip Z row after composing the main and mirrored projections. Mirrored terrain retains the water-plane clip. Clipping the reflected dome against that plane leaves a dark band beyond its 9 km radius. With reverse Z and greater-or-equal comparison, the stars pass against the dome and lose to nearer geometry.

Keep the snapped storage origin. Offset the detailed lattice by the camera remainder and evaluate waves at double-precision world positions. Reduce train amplitudes smoothly with distance according to wavelength, and reach mean level, up normals and zero breaking at the last rim. Join its 128 edges directly to an outer perimeter beyond the view limit in the existing water draw.

## Risks

Continuous resampling can change interpolation while moving. Compare small steps across the snap at fixed time and check a moving camera. The outer geometry is planar and bounded by the camera clip plane. Atmospheric sampling remains capped at the existing distance.
