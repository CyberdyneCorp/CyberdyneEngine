# Tasks

- [x] Render and check README.md's headline counts in `roadmap status` (`record.headline_counts`, `readme_drift`, `write_readme`); rewrite them with `--write-lists`; refuse a README that dropped a headline sentence.
- [x] Negative fixtures in `tools/roadmap/selftest.py` (`test_readme_headline_counts`): stale counts fail naming each, the rewrite restores the real README byte for byte, a missing sentence is refused.
- [x] Delete `forward-material-constants.png` (unreferenced) and ignore images at the repository root.
- [x] Read cooked textures in `AuthoredFrame::texture_slot` with `decode_cooked_texture`; regression case `authored frame samples every cooked texture the importer writes` in `smoke.editor_authored_frame_vulkan`, red on the old code.
- [x] Mutation proofs in `evidence/falsification.txt`; update the roadmap tooling README; validate this change.
