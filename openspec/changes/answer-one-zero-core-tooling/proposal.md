# Answer the 1.0 tooling requirements: crash reports, the defect bundle and honest recipes

## Why

Twenty-eight requirements in `developer-workflow-and-just`, `thirdparty-dependencies`,
`diagnostics-profiling-and-crash` and `core-platform-abstraction` were answered by `exempt:m11e`,
which 1.0 cannot carry. This change takes the eight that were partly built and that somebody making a
game meets first: a player's crash, a defect report, a broken machine, and a recipe that does what it
says.

Reading them against the tree found defects, not only missing tests:

- A failed assertion in a build with the crash handler and no open trace reached the report as a bare
  SIGABRT, naming neither the expression nor the site.
- The crash report had no log tail, trace tail, thread, or system information, and its name lookups
  took a mutex on the crash path.
- About twenty-six recipes showed the tail of a paragraph as their description in `just --list`.
- `CY_RESERVED_CORES` changed the job count and was reported nowhere.
- `maintenance-clean` refused, and the built-in font could not be regenerated to compare it.

## What changes

- **Assertions**: `CY_ENSURE` (reports once a site, recovers, in every profile) and
  `CY_FATAL_ASSERT` (stops in every profile). `kAssertionBehaviour` declares what each level does in
  each configuration, and a test compares the running build with it.
- **Crash reports**: thread, registers, system, module build ids, and the tails of the log and the
  trace, redacted under the capture's own policy. The tails are kept with no trace open, which is how
  a shipped game runs, and a failed assertion's report has its expression, site and message. `crash_inspect.py --symbols <archive>` turns a
  stripped binary's offsets into functions and lines.
- **Diagnostics recipes**: `diagnose-logs`, `diagnose-profile`, `diagnose-bundle`. With no report
  named they look where the engine writes one.
- **`env-doctor`** checks `slangc`, the Vulkan validation layers and the platform kits.
- **`maintenance-clean`** removes one named component after listing it and asking.
- **`test-named`** runs tests of any kind by name, so documents need no raw `ctest`.
- **`check_patterns.py`** checks the forbidden patterns that had no check, and
  **`test_recipe_effects.py`** runs recipes to see that they refuse, propagate a failure, report an
  override and build what CMake builds.

## Not in this change

- **Assertions and health stays open.** The assertion half is done here. The health model works and
  nothing in the engine reports to it: no subsystem outside its tests opens the rolling buffer or
  calls `health_report()`, so a session that behaves badly is reported nominal.
- **Graphics device diagnostics** needs the render graph's executor, which other work is changing.
- Telemetry, the capture index and `CY_USE_SYSTEM_*` belong to M14.

## Impact

The crash report gains sections and fields and keeps its first line, so a reader that looks for named
sections still works. No C ABI change. `src/core/base/assert.h` gains two macros.
