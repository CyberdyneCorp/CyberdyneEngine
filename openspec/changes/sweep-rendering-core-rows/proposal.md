# Proposal

## Why

`docs/ROADMAP.md` (M11.e) asks the sweep for "every remaining requirement, or an explicitly recorded
deferral with its re-entry point". This change sweeps the first batch of rendering rows:
`rendering-architecture`, `rendering-forward-clustered`, `rendering-lighting-and-shadows` and
`rendering-geometry-and-resources`. All 56 of their requirements were answered, but answered is not
observed. They were read clause by clause against the tree with the bar task 6.1a set: a mapping is
done when deleting the behaviour its requirement names turns the named case red, and only when that
case, with the siblings its note names, observes the whole requirement.

Several mappings fell short of that bar, and their own notes or the code said so:

- `rendering-architecture`:
  - "Handle-based render server": twelve of the twenty object families have no storage.
  - "Scene, view, and instance model": view families are read by nothing.
  - "Render passes are extensible": a caller records into a stage and cannot insert a pass.
  - "Render targets and formats": there is no precision fallback and no HDR output.
  - "Debug visualisation": no shader renders a debug view mode.
  - "Render statistics": CPU time per stage is produced by nothing, and the named case filled the
    report by hand.
  - "GPU scene": only extraction and virtual geometry publish into it.
  - "Renderer profiles": no scene is rendered under each profile.
  - "Renderer budget arbiter": nothing reports a configuration inside the convergence envelope.
  - "Render features": `RenderFeature` is an enumeration, not an interface.
  - "Render pipeline configuration": the configuration is a struct, not an asset.
- `rendering-forward-clustered`:
  - "Light and volume assignment": decals and probes are not assigned on the device.
  - "Depth prepass": the opaque pass's `Equal` depth test is not observed.
  - "Multi-view rendering": the forward frame declares no sub-views.
  - "Pipeline diagnostics": there is no occupancy view and no pipeline-cache report.
  - "Cluster grid": the case checked only the two ends of the range, so a linear slicing passed.
  - "Instance data" was exempt for want of one case.
- `rendering-lighting-and-shadows`:
  - "Shadow filtering": the disc rotation is not seeded by the frame index.
  - "Light types": a stationary area light has no baked indirect, because the lightmap bake takes
    no area lights.
  - "Decals": decals are not GPU-scene instances.
  - "Stochastic many-light direct lighting": visibility is one screen-space ray, so an off-screen
    occluder does not shadow.
- `rendering-geometry-and-resources`:
  - "Mesh representation": the depth-pass stream table is read by nothing, and the depth pipelines
    bind three streams.
  - "Mesh LOD": there are no authored LODs or proxies, and no virtual-asset fallback.
  - "Texture formats and compression": ASTC and BC6H are selected but not encoded.
  - "Texture streaming": eviction does not use the shared residency policy.

## What Changes

- `unit.render_forward`'s "depth slices are exponential" now requires four depths inside the range
  to land one per slice. Before this change it checked the two ends and a thickness the test
  computed itself, so a linear mapping passed (`evidence/regression.txt`).
- The `rendering-forward-clustered` spec sharpens "Exponential slicing matches depth distribution":
  a depth inside the range lands in the slice the formula names, which is what the case checks.
- `unit.render_server` gains "an instance created away from the origin starts with zero velocity".
  It is the re-entry case the "Instance data" exemption named. The existing case creates at the
  origin, so an identity previous transform passed it (`evidence/regression.txt`).
- `tools/roadmap/requirements-coverage.toml`:
  - The requirements above become `exempt:m11e`. Each entry names what is unmet, why, what is
    observed, and the case that would replace the exemption.
  - "Instance data" maps to the new case.
  - Each kept `test:` note cites its mutation.
- `evidence/mutate.py` deletes the behaviour behind every kept `test:` mapping of the four rows,
  regenerating SPIR-V and MSL for the shader mutations. It records which named case went red in
  `evidence/falsification.txt`.

Tiers do not move: all four rows stay Working, because each keeps exemptions.

| Row | test / exempt before | test / exempt after |
|---|---|---|
| rendering-architecture | 14 / 2 | 3 / 13 |
| rendering-forward-clustered | 7 / 4 | 4 / 7 |
| rendering-lighting-and-shadows | 17 / 1 | 13 / 5 |
| rendering-geometry-and-resources | 10 / 1 | 6 / 5 |

## Impact

- `src/servers/render/tests/test_server.cpp`, `src/rendering/forward/tests/test_cluster.cpp`.
- `tools/roadmap/requirements-coverage.toml`, `openspec/changes/implement-m11e-ship/tasks.md`.
- No ABI, schema or format change. No engine behaviour changes.
