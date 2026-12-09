# Proposal

## Why

`docs/ROADMAP.md` (M11.e) asks the sweep for "every remaining requirement, or an explicitly recorded
deferral with its re-entry point". This change sweeps `temporal-rendering` and
`rendering-post-processing`, 25 requirements, clause by clause against the tree with the bar task
6.1a set: a mapping is done when deleting the behaviour its requirement names turns the named case
red, and only when that case, with the siblings its note names, observes the whole requirement.

Several mappings fell short of that bar:

- `temporal-rendering` "One temporal framework": only the temporal resolve, the upscaler and the
  weapon view register with `TemporalFramework`. Screen-space reflections, screen-space GI,
  ambient occlusion, fog and shadow caching do not, and the many-light reservoirs keep their own
  history.
- `rendering-post-processing`:
  - "Post-process configuration and volumes": `blend_volume_weights` is read by nothing outside
    the module.
  - "Performance and quality scaling": `PostQualityTable` and `fit_preset_to_budget` are read by
    nothing outside the module.
  - "Ambient occlusion": the bent normal occludes no indirect specular in a frame, ray-traced AO
    is not selectable, and a half-resolution term is not read.
  - "Volumetric fog": no spot or point light scatters in the medium, so the shafts scenario is met
    by the sun.
  - "Depth of field": there is no custom aperture texture.

## What Changes

- `tools/roadmap/requirements-coverage.toml`:
  - The requirements above become `exempt:m11e`. Each entry names what is unmet, why, what is
    observed, and the case that would replace the exemption.
  - Each kept `test:` note cites its mutation.
- `evidence/mutate.py` deletes the behaviour behind every kept `test:` mapping of the two rows. It
  regenerates the committed SPIR-V and MSL for shader mutations, including bloom's
  `embed_bloom.py`. It records which named case went red in `evidence/falsification.txt`.

Tiers do not move: both rows stay Working, because each keeps exemptions.

| Row | test / exempt before | test / exempt after |
|---|---|---|
| temporal-rendering | 6 / 2 | 5 / 3 |
| rendering-post-processing | 14 / 3 | 9 / 8 |

## Impact

- `tools/roadmap/requirements-coverage.toml`, `openspec/changes/implement-m11e-ship/tasks.md`.
- No code, ABI, schema or format change.
