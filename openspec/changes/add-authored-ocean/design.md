## Context

CyberWater owns the authoritative wave model. The existing world renderer uses an ocean patch and a separate water pass. The editor writes declarative world components.

## Goals / Non-Goals

- Share authored values with projects without coupling the editor to the sample.
- Preserve legacy sample inputs and keep sub-mesh ripples visual only.
- Do not add a second physics model, screen-space reflections, underwater transitions, or an editor preview in this slice.

## Decisions

Ocean stores level, wind, fetch, choppiness, weather control and a visual-only ripple amount. The runtime validates the asset before using it; when weather control is enabled only wind is overridden. The world sample evaluates the same authoritative geometry, and adds filtered normal perturbations in its fragment shader. The opt-in path uses seven visual wave trains with pixel-footprint filtering and a bounded reflection filter in linear radiance. Refraction and its depth guard still use the geometric slope. The legacy shader branch remains separate from the opt-in path.

## Risks / Trade-offs

The viewport cannot yet show this ocean on its own. This is a draft foundation; native editor preview, moving-camera comparisons, device timing and underwater work remain separate acceptance gates.
