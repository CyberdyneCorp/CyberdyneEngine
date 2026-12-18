# Check the README's headline counts, drop a stray capture, and read cooked textures one way

## Why

Three small defects found while triaging 1.0:

- **The README's headline counts were typed by hand.** README.md opens with the size of the contract
  ("76 capabilities, 1,274 requirements and 2,878 scenarios") and how much is done ("Today 20 are
  Complete, 52 Working, 3 Seed and 1 not started"). Every pull request that moved a tier retyped
  them, nothing compared them with `docs/roadmap/status.yaml` or `openspec/specs/`, and with several
  tracks moving rows at once they drifted between merges. The capability matrix's lists had the
  same defect until M9 rendered them from the record; the README was left out.
- **`forward-material-constants.png` sat at the repository root.** Commit aee3e2dc added it by
  accident: an early `test_forward_material_texture` wrote its photographs into the working
  directory. The test was fixed to write to `CY_TEST_ARTEFACT_DIR` or its build tree, but the
  committed image stayed, and nothing referenced it. Nothing stopped the next one either.
- **The editor's authored frame decoded cooked textures itself.** `AuthoredFrame::texture_slot`
  (samples/05b-editor-window) parsed the importer's texture header by hand instead of calling
  `rendering::pipeline::decode_cooked_texture`, the reader the import suite holds to the importer's
  writer. The copy had drifted: it accepted only RGBA8 and encoded BC7, and refused the payload the
  importer writes for a format it names but cannot yet encode — ASTC for a mobile cook, BC6H for a
  desktop HDR texture — although `cy::import::CookedTexture` says such a payload carries RGBA8 and
  the runtime's hot-reload path samples it. A project with one such texture could not be drawn in
  the editor's viewport at all, because a refused texture fails the whole frame.

## What changes

- `just roadmap-status` checks README.md's headline counts against the record (tiers) and the
  specifications (capabilities, requirements, scenarios), naming every stale count, and
  `just roadmap-status --write-lists` rewrites them in place with the generated lists. A README that
  loses one of the headline sentences is refused rather than skipped. The check runs in CI's
  `roadmap-status` job, and `just roadmap-test` holds it to negative fixtures.
- The stray image is deleted, and `.gitignore` ignores image files at the repository root, where no
  tracked image belongs (documentation images live under `docs/`).
- `AuthoredFrame::texture_slot` calls `decode_cooked_texture`, keeping its own check that the levels
  are the size the render server computes. Every payload the old code accepted decodes to the same
  format, extent and levels; the payloads it newly accepts are the importer's unencoded ones.

## Impact

- `delivery-roadmap`, Implementation status is recorded in one place: summaries of the record are
  rendered from it and checked.
- `samples/05b-editor-window/runtime/authored_frame.cpp`: one cooked-texture reader in the tree.
- No ABI, format or requirement-count change.
