# Tasks

## 1. Hot reload reaches dependents

- [x] 1.1 `CookedDirectoryMount` serves `<dir>/<id>.cyasset` at `packaged/<id>`; integration.assets_loading cases
- [x] 1.2 `decode_cooked_texture` and `TextureAssetReloader` (track, bind, apply, refuse); `MaterialTextureTable::release`
- [x] 1.3 integration.render_pipeline: dependents rebuilt; undecodable reload keeps the old binding and logs
- [x] 1.4 render.forward_material_texture device case: the edited texels reach a rendered frame
- [x] 1.5 integration.import_pipeline: an edited TGA source reaches two material instances through a live import

## 2. Build-time packaging

- [x] 2.1 `plan_chunks`, `trim_report`, `read_chunk_manifest` (scene, folder, manifest rules)
- [x] 2.2 `package` producer registered in `add_content_producers`
- [x] 2.3 `PipelineManifest::merge` and its unit case
- [x] 2.4 integration.build_content: two levels and an orphan, packages mounted alone, report, pipeline manifest
- [x] 2.5 integration.build_content: cached rebuild, one-level edit, patch carries one package
- [x] 2.6 Fix variant-keyed dependency loads; regression case in integration.assets_loading

## 3. Record

- [x] 3.1 Mutation proofs in evidence/falsification.txt
- [x] 3.2 READMEs: core/assets, rendering/pipeline, tools/build
- [x] 3.3 Coverage map, status record, regenerated 1.0 record and lists
