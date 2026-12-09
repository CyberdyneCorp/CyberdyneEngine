# Proposal

## Why

`docs/ROADMAP.md` (M11.e) asks the sweep for "every remaining requirement, or an explicitly recorded
deferral with its re-entry point". This change sweeps `rendering-global-illumination`. It has 30
requirements, and each was read clause by clause against the tree with the bar task 6.1a set. A
mapping is done when deleting the behaviour its requirement names turns the named case red, and only
when that case, with the siblings its note names, observes the whole requirement.

Three requirements fall short of that bar:

- **"Illumination classification of dynamic objects"**: skinned geometry is meant to come from the
  GPU pose world. Today `pose_object` is called by nothing outside the module, and no frame
  assembly registers objects with the GI system.
- **"Lightmap baking"**: the bake should share the real-time path's light representations. It
  reads `GiLight`, which has no rect, disc, sphere or tube form, so a baked area light contributes
  nothing. This is the "lightmap baker skips area lights" gap.
- **"Irradiance volumes and light probes"**: the volume places probes on a regular grid only. It
  does not subdivide near geometry or accept hand-placed probes, and no runtime loads a baked
  volume.

One case was weak. In "Convergence and capture", the requirement says converged mode forces the
scheduler to full update rates. The named case passed with converged mode never entered, because
the room's probe queue fit inside the default budget.

## What Changes

- `integration.render_gi_pipeline`'s "converged mode reaches a stable state and reports how far it
  is from one" caps the probe-update lever at four. It then requires a converged frame to update
  every queued probe. `evidence/regression.txt` shows the old case surviving the mutation.
- `tools/roadmap/requirements-coverage.toml`:
  - The three requirements above become `exempt:m11e`. Each names what is unmet, why, what is
    observed, and the case that would replace the exemption.
  - Every kept `test:` note cites its mutation.
- `evidence/mutate.py` makes 22 mutations, one or more per kept mapping. Five device or import
  mappings keep the mutation proof of the change that added them, named in each note.

The tier does not move: the row stays Working.

| Row | test / criterion / exempt before | after |
|---|---|---|
| rendering-global-illumination | 29 / 1 / 0 | 26 / 1 / 3 |

## Impact

- `src/rendering/gi/tests/test_system.cpp`, `tools/roadmap/requirements-coverage.toml`,
  `openspec/changes/implement-m11e-ship/tasks.md`.
- No engine code, ABI, schema or format change.
