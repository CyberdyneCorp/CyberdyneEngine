## MODIFIED Requirements

### Requirement: Environment diagnosis
The workflow SHALL provide a **`doctor` recipe** that checks the development environment and reports
what is missing or incompatible: compiler and standard library, CMake, Ninja, the Rust toolchain
version, the Swift toolchain, the shader compiler, graphics validation layers, platform software
development kits, and required tools.

The report SHALL state, for each item, whether it is present, its version, whether that version is
supported, and **how to install or correct it**.

A failure caused by a missing or wrong-version tool SHALL be diagnosed by `doctor` rather than
surfacing as a build error from a nested tool.

A tool that is present but fails when asked its version SHALL be reported as an item like any other,
and SHALL NOT end the diagnosis.

#### Scenario: A wrong toolchain is named
- **WHEN** the installed Rust toolchain is older than required
- **THEN** `doctor` SHALL report the found version, the required version, and the correction

#### Scenario: A toolchain that cannot report its version is named
- **WHEN** a `rustc` or `swiftc` on PATH exits non-zero on `--version`, as a rustup shim with no
  toolchain for the pin does
- **THEN** `doctor` SHALL report that item with the compiler's own first line of output and the
  correction, and SHALL go on to report every remaining item

### Requirement: Continuous integration uses the same recipes
Continuous integration SHALL invoke the **same recipes** developers invoke, rather than maintaining a
parallel script set.

A check that gates a change SHALL be runnable locally by one command, and the local and remote
invocations SHALL be the same code path.

Where continuous integration needs additional behaviour — artefact upload, caching, sharding — it
SHALL wrap the recipes rather than replace them.

Continuous integration SHALL refresh the system package index only through a recipe that sets aside
the hosted image's third-party package sources first, and SHALL NOT weaken signature checking or
ignore a failure of the distribution's own archives to do so.

#### Scenario: A failing check reproduces locally
- **WHEN** a continuous integration check fails
- **THEN** the developer SHALL be able to reproduce it with the same recipe locally

#### Scenario: A broken third-party source on the runner image does not fail the build
- **WHEN** the hosted image lists a third-party apt source that refuses the request or is unsigned
- **THEN** `just ci-apt-update` SHALL set that source aside and the index SHALL refresh from the
  Ubuntu archives, while a failure of those archives SHALL still fail the step
