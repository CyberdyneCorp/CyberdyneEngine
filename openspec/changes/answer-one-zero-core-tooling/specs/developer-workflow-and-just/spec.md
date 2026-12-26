## MODIFIED Requirements

### Requirement: Diagnostics are one command away
Capturing a profile, inspecting a trace, symbolicating and inspecting a crash artefact, and
collecting logs SHALL each be a recipe.

A developer reporting a defect SHALL be able to produce a **complete reproduction bundle** with one
command — build identity, configuration, logs, trace, crash artefact, and where applicable the
captured viewport view state and replay.

The bundle format SHALL be the one defined by `diagnostics-profiling-and-crash`.

#### Scenario: A report is complete by default
- **WHEN** a developer reports a defect using the recipe
- **THEN** the bundle SHALL contain everything needed to reproduce it

#### Scenario: A part that is missing says why
- **WHEN** a bundle is written for a session that has no replay, or no log line
- **THEN** its manifest SHALL list that part as absent with the reason, and SHALL list every present
  part with its size and digest

#### Scenario: Two files with one name are both in the bundle
- **WHEN** a bundle is given two logs that share a file name
- **THEN** it SHALL hold both, each under its own name in the manifest

#### Scenario: Another configuration's options are not packed
- **WHEN** a report names a build configuration this checkout has no build tree for
- **THEN** the manifest SHALL list the configuration as absent with that reason

#### Scenario: The newest report is found where the engine wrote it
- **WHEN** a crash recipe is run with no report named
- **THEN** it SHALL look in the directory the engine itself would write to in that environment

### Requirement: Environment diagnosis
The workflow SHALL provide a **`doctor` recipe** that checks the development environment and reports
what is missing or incompatible: compiler and standard library, CMake, Ninja, the Rust toolchain
version, the Swift toolchain, the shader compiler, graphics validation layers, platform software
development kits, and required tools.

The report SHALL state, for each item, whether it is present, its version, whether that version is
supported, and **how to install or correct it**.

A failure caused by a missing or wrong-version tool SHALL be diagnosed by `doctor` rather than
surfacing as a build error from a nested tool.

#### Scenario: A wrong toolchain is named
- **WHEN** the installed Rust toolchain is older than required
- **THEN** `doctor` SHALL report the found version, the required version, and the correction

#### Scenario: What is found on disk is diagnosed too
- **WHEN** the graphics validation layers, the shader compiler or a platform kit is missing or older
  than the engine needs
- **THEN** `doctor` SHALL report the found and required versions and the correction, as an advisory
  when the engine builds without it

### Requirement: Recipes are honest about their effects
A recipe that deletes, overwrites, rewrites history, publishes, or otherwise performs an irreversible
action SHALL **state what it will do and require confirmation**, unless explicitly invoked in a
non-interactive mode.

A destructive recipe SHALL name exactly what it will remove, and clean recipes SHALL be scoped —
cleaning one component SHALL NOT require rebuilding everything.

A recipe SHALL fail loudly on error rather than continuing with a partial result, and SHALL not mask
the exit status of the tool it invokes.

#### Scenario: A clean says what it removes
- **WHEN** a destructive recipe is invoked interactively
- **THEN** it SHALL name what will be removed and require confirmation

#### Scenario: Failures propagate
- **WHEN** an invoked tool fails
- **THEN** the recipe SHALL fail with the same status and SHALL not continue

#### Scenario: Nobody to ask is a refusal
- **WHEN** a destructive recipe runs with no terminal and without its non-interactive flag
- **THEN** it SHALL name what it would remove, remove nothing, and fail

### Requirement: The workflow is documented by itself
Recipe descriptions SHALL be the primary documentation of the developer workflow, and prose
documentation SHALL reference recipes rather than restating their commands.

Where a document describes a procedure that has a recipe, it SHALL name the recipe; a documented
sequence of raw commands with no recipe SHALL be treated as a missing recipe.

#### Scenario: Documentation cannot drift from commands
- **WHEN** documentation describes how to run the tests
- **THEN** it SHALL name the recipe rather than restating a command line

#### Scenario: Every recipe describes itself in the listing
- **WHEN** a recipe has no description, or the line `just --list` prints is the tail of a paragraph
- **THEN** the workflow check SHALL fail and name the recipe
