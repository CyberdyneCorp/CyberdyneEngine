# Unified sky and cloud changes

The stack was replayed as a single tree delta on main at
`ad5c5ce64cddbb452c42d13d7a950352629229b5`. The common base was
`75460f41953e804fa8a15ce99bfbbc9ae904c4aa`. Main changed none of the 57
paths touched by the stack. The consolidation commit `53d8d84d` preserves all
57 final blobs and modes. The branch has since been rebased onto later main, so the
consolidation commit has a new hash; `53d8d84d` remains the published original the commands
below compare against. The counts below overlap as the later changes refine earlier files.

| Source | Published head | Delta | Included behavior and evidence |
| --- | --- | ---: | --- |
| #183 | `29c71bc2ecf25c14d3846d67e4240d4011b227f6` | 54 paths | Shared CPU reference, GPU density, integration, weather presets, shadow styles, quality tiers, game adapter, editor creation, Inspector, persistence, viewport and tests. [Dome comparison](evidence/metal-legacy-vs-volumetric.png) and [cumulus](evidence/metal-cumulus-showcase.png) |
| #206 | `121524cde6090a12fe9855034b696e210af53761` | 7 paths | Height-dependent fill and forward scattering in both clients. [Matched lighting comparison](../../../docs/design/images/cloud-cumulus-lighting-metal-ab.png) |
| #208 | `1daec7f8ed24d77391b3758abc13bbcce6cc174e` | 8 paths | Generic sky dome helper and explicit game sample switch. [Horizon comparison](../../../docs/design/images/sky-horizon-filter-metal-ab.png) |

To verify with the source commits available locally, run from the repository root:

```sh
base=75460f41953e804fa8a15ce99bfbbc9ae904c4aa
tip=1daec7f8ed24d77391b3758abc13bbcce6cc174e
git diff --name-only "$base" "$tip" | wc -l
git diff --name-only -z "$base" "$tip" | xargs -0 git diff --exit-code "$tip" 53d8d84d --
git diff --stat 53d8d84d HEAD
```

The first comparison should print 57 and no diff. Later commits initialize the
existing water aerial table directly in the fragment to preserve its Metal address
space, add regression coverage, and document this integration. There is no dependency
on another feature branch. [Historical trace data and rejected trials](lab/README.md)
are isolated from the executable paths.

## Consumers and validation

- [Game API](../../../src/rendering/sky_gpu/README.md) and
  [sample](../../../samples/10-world/README.md). Keep the ordinary dome by default.
  Use `--gpu-clouds` for the volumetric path. `--filter-horizon` is optional and
  applies to the sample's atmospheric background before cloud composition.
- [Editor](../../../editor/README.md). Create or select one CloudVolume, choose a
  preset and edit quality, coverage override and self-shadow in the Inspector.
  The viewport uses a preview gradient. It does not expose the dome filter or
  project cloud shadows on editor terrain. Games choose how to consume settings.
- Run `cargo test -p cy-editor-interface --test cloud_volume` in `editor/`.
  The test uses the same scene command and generated Inspector as the editor,
  edits a single actor, serializes and reopens it and checks the resulting world
  against the [viewport fixture](../../../samples/05b-editor-window/runtime/tests/data/cloud_volume.cyworld).
- On a graphics host run the density and editor tests below. Inspect the log for
  an actual device. A missing device is not rendering evidence. Set
  `CY_EDITOR_CLOUD_CAPTURE` to a writable filename prefix to retain the three
  viewport captures. The world comparison also checks the simulation digest.

```sh
ctest --test-dir build/dev -R 'cloud_density_pass|editor_volumetric_clouds' -V
python3 samples/10-world/reference_clouds_test.py --sample build/dev/samples/10-world/cy_sample_world
```

The linked images are original Metal captures, not a new cross-platform comparison.
Slang regeneration, Metal AIR compilation and SPIR-V validation do not demonstrate
runtime behavior on Windows or mobile. No mobile budget or visual parity claim is made.

## Vulkan validation after the rebase

On Linux with an NVIDIA GeForce RTX 5060 the three device suites above pass with zero RHI
validation errors. That run found the density kernel's weather wrap disagreeing with the CPU
field for any map whose edge is not a power of two (fixed, with a regression case), and it
replaced the shared sample offset that caused distant intra-cloud stripes with per-pixel offsets.
Captures and the measured cost of each tier are in the
[volumetric clouds guide](../../../docs/guides/volumetric-clouds.md).
