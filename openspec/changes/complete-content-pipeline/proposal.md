# Proposal

## Why

The 1.0 triage left two content-pipeline requirements between a game author and shipping content:

- `core-assets-and-io` — **Hot reload**: reload in place worked, but "Reload SHALL notify dependents
  so derived state (GPU uploads, material instances, shader pipelines) is rebuilt" had no consumer.
  An edited texture replaced the bytes of the resident asset and nothing re-uploaded it, so a
  material sampling it kept showing the old image until a restart. The asset system also could not
  load what the importer wrote: the importer writes `<id>.cyasset` and the loader reads
  `packaged/<id>`, so a live import never reached a running asset system.
- `asset-import-pipeline` — **Build-time cooking and packaging**: a cook produced one package, and
  nothing trimmed unreachable assets, chunked packages by scene, folder or explicit table, or wrote
  a pipeline manifest for shader warm-up.

## What Changes

- `CookedDirectoryMount` (`cy/core/assets/cooked_mount.h`) serves an importer's output directory at
  the paths the asset system loads, so imported assets load and reload without a package step.
- `TextureAssetReloader` (`cy/rendering/pipeline/texture_reload.h`) is a reload listener on
  `AssetSystem`: it decodes a reloaded cooked texture, uploads it into a new bindless slot, rebinds
  every material instance that names it, waits for the device and releases the old image. A payload
  that does not decode is refused: the old texture stays bound and `texture.reload.refused` is
  logged. `MaterialTextureTable::release` is new.
- The `package` build producer (`cy/build/content_package.h`): cooked packages in; one `.cypak`
  per chunk (rule `scene`, `folder` or `manifest` with a `cychunks 1` table), a `cytrim 1` report
  naming every excluded asset and why, and the merged pipeline manifest out. Under the scene rule
  each level's package holds its whole dependency closure, so it mounts alone. Under the folder and
  table rules each asset is placed once and a package records the packages it needs in its
  manifest. The graph's cache makes packaging incremental.
- `PipelineManifest::merge` folds play-session recordings, summing the uses of shared states.
- Fix: the asset system loaded a parent's dependencies as variant `any`, so a variant-keyed package
  served every dependency as a placeholder. Dependencies now load as the parent's variant.
- Map both requirements to the cases that prove them, and record `core-assets-and-io` Complete.
  `asset-import-pipeline` keeps its approved deferral of "Other importers" to M14.

## Impact

- New public headers in `core-assets`, `rendering-pipeline` and `build-content`; no C ABI change.
- `cy::build-content` links `cy::shader` privately.
