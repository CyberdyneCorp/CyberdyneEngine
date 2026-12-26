# Tasks

## 1. Assertions and the crash report

- [x] 1.1 `CY_ENSURE`, `CY_FATAL_ASSERT` and `kAssertionBehaviour`, compared with the running build in
      every profile (`integration.diagnostics_assertions`)
- [x] 1.2 The runtime installs the assertion bridge with the crash handler, so a failed assertion
      names itself with no trace open (regression case: `diagnostics.crash`, mode `fatal`)
- [x] 1.3 Thread, registers, system, module ids, log tail and trace tail in the report, redacted
      under the capture policy, with no lock taken on the crash path
- [x] 1.4 `crash_inspect.py --symbols`, and a stripped, moved probe symbolicated from the archive
      (`diagnostics.crash_symbols`)

- [x] 1.5 The tails are filled with no trace open, and the runtime bridges base's diagnostics with the
      crash handler (`diagnostics.crash`, modes `fatal` and `untraced`; `integration.diagnostics_log`;
      `smoke.startup_order`)
- [x] 1.6 A failed assertion's report carries its sanitised site and its message

## 2. Diagnostics recipes

- [x] 2.1 `diagnose-logs`, `diagnose-profile`, `diagnose-bundle`
- [x] 2.2 `tools/trace/test_bundle.py`, and a bundle packed from a real crash in `diagnostics.crash`
- [x] 2.3 The bundle keeps files that share a name, packs only options of the report's configuration,
      and finds reports in the engine's own order

## 3. Recipes

- [x] 3.1 `maintenance-clean` by component (implement-m11e-ship task 5b.4)
- [x] 3.2 `test-named`; documents name recipes in place of raw `ctest` lines
- [x] 3.3 Every recipe's last comment line is a description that stands alone
- [x] 3.4 `env-overrides` reports `CY_RESERVED_CORES`
- [x] 3.5 `tools/workflow/check_patterns.py` and `tools/ci/test_recipe_effects.py` in `just ci-check`

## 4. Environment and generated files

- [x] 4.1 `env-doctor` checks `slangc`, the validation layers and the platform kits
- [x] 4.2 The built-in font is generated from a committed BDF, and `generate-check` compares it

## 5. Records

- [x] 5.1 Eight requirements mapped in `tools/roadmap/requirements-coverage.toml`; `Assertions and
      health` re-read and left open with what is missing
- [x] 5.2 Each fault put back once (`evidence/falsification.txt`)
