# developer-workflow-and-just

## ADDED Requirements

### Requirement: Isolated build environments
The workflow SHALL support containerised or otherwise isolated environments for reproducing a build
exactly.

The environment's definition SHALL be committed, SHALL take its versions from the pins that
`Reproducible environments` requires rather than state its own, and SHALL be used by a continuous
integration job, so that a definition that no longer builds is found by CI and not by the person who
needed it.

#### Scenario: A machine with no toolchain builds the engine
- **WHEN** a developer with a container runtime and none of the pinned toolchains asks for a build
- **THEN** the build SHALL run in the committed environment and produce what the CI job that uses that
  environment produces

## MODIFIED Requirements

### Requirement: Reproducible environments
The workflow SHALL **pin the versions of the toolchains it depends on** and SHALL detect when the
local environment does not match: compiler, Rust toolchain, Swift toolchain, shader compiler, and
build tools.

Third-party dependency acquisition SHALL be reproducible, consistent with `thirdparty-dependencies`,
and a recipe SHALL be able to produce an identical dependency set from a clean checkout.

Continuous integration SHALL use the same pinned versions as developers. A ready-made environment that
carries them is `Isolated build environments`.

#### Scenario: A clean checkout builds identically
- **WHEN** a build is performed from a clean checkout with pinned versions
- **THEN** it SHALL produce the same artefacts as continuous integration
