# Proposal

## Why

`docs/ROADMAP.md` (M11.e) asks the sweep for "every remaining requirement, or an explicitly recorded
deferral with its re-entry point". The five core rows — `engine-architecture`, `core-jobs-and-concurrency`,
`core-memory-and-containers`, `core-assets-and-io` and `core-platform-abstraction` — arrived from
M11.d (its task 10.4a) with all 61 requirements answered,
but answered is not observed. Read clause by clause against the tree, with the bar task 6.1a set —
a mapping is done when deleting the behaviour its requirement names turns the named case red, and
only when the case observes the whole requirement:

- `engine-architecture` "Server architecture", "Module system" and "Build-time feature slicing"
  were mapped to evidence whose own notes said a scenario was NOT CLAIMED: no server runs on its own
  thread, no module registers a server backend, and the dedicated server has no null render or
  audio server.
- "C++20 as the implementation language" was exempted because nothing failed if `-fno-exceptions`
  or `-fno-rtti` were dropped, and "Deterministic startup and shutdown" had no case that failed a
  stage and watched the runtime unwind.
- `core-jobs-and-concurrency` "Priority classes, fairness, and deadlines" was exempted for want of
  one case — "Teleport beats prefetch" — while "Double buffering across thread boundaries" was
  mapped although none of the four consumers it names uses the primitive.
- `core-memory-and-containers` "Sequence containers" was answered by a case that could not tell a
  memcpy growth from a per-element one: only the non-relocatable half was observed.
- The coroutine case "a cell load reads as a sequence" never checked that the continuation waited
  for the read.
- `core-assets-and-io` "Package format" and "Hot reload" were mapped although their own README
  marks the encryption flags and LZ4 unimplemented and no reload notifies a dependent; "File and
  directory access" was described as POSIX-only although `file.cpp` carries a Win32 implementation
  CI runs. "Serialization formats" compared two texts with each other, so a text form that rounded
  every float would still pass.
- `core-platform-abstraction` "Platform services" claimed no crash report is observed; the
  `diagnostics-privacy` gate's `diagnostics.crash` observes one on Linux.

## What Changes

- `smoke.startup_order` gains "a stage that fails unwinds every stage entered, in reverse, and names
  itself": the startup probe's `--fail-servers` adds a Servers-level module that refuses to register,
  and the case requires the five entered stages left in exact reverse, the diagnostic naming
  `modules-servers`, and balanced module journals. The probe no longer calls `shutdown()` after a
  failed startup, so the journals it prints are the runtime's own unwind.
- `unit.runtime` gains "the engine is compiled without exceptions or RTTI, in C++20": its
  translation unit carries `#error` checks on `__cpp_exceptions`/`_CPPUNWIND` and
  `__cpp_rtti`/`_CPPRTTI`, so re-enabling either flag stops the build.
- `integration.jobs_system` gains "an urgent preparation is preferred over a speculative prefetch
  queued before it".
- `unit.memory`'s relocation case adds a type declared trivially relocatable that counts moves and
  destructions; growth must perform neither.
- `integration.jobs_coroutines`' cell-load case records what the coroutine saw on resuming after the
  read, and requires the whole file.
- `tools/roadmap/requirements-coverage.toml`: C++20, Priority classes and Deterministic startup point
  at the new cases; Server architecture, Module system, Build-time feature slicing and Double
  buffering become `exempt:m11e` with the missing clause and the case that would replace each;
  notes that understated their evidence (Main loop's interpolation, Layered architecture's editor
  gating, Virtual address reservation on Windows) are corrected.
- `unit.assets`' text-binary-text case also compares the values read back with the originals.
- `core-assets-and-io` "Package format" and "Hot reload" become `exempt:m11e` naming the unbuilt
  clause and its replacement case; "Platform services"' exemption note is corrected.
- `evidence/mutate.py` deletes the behaviour behind every kept `test:` mapping of the five rows and
  records which named case went red in `evidence/falsification.txt`.
- `src/core/memory/README.md` no longer says the Windows reservation has never been compiled; CI's
  windows-x86_64 leg builds it and runs `unit.memory`. `src/core/assets/README.md` marks Hot reload
  partial and File and directory access satisfied, for the reasons above.

Tiers do not move. All five rows stay Working, because Complete needs every requirement answered
by evidence that observes all of it, and each still has exemptions.

## Impact

- `src/runtime/probe/`, `src/runtime/tests/`, `tests/smoke/`, `src/core/jobs/tests/`,
  `src/core/memory/tests/`, `src/core/assets/tests/`, and the two modules' READMEs.
- `tools/roadmap/requirements-coverage.toml`, `openspec/changes/implement-m11e-ship/tasks.md`.
- No ABI, schema or format change. No engine behaviour changes.
