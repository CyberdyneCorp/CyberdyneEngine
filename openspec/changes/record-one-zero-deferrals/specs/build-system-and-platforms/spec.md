# build-system-and-platforms

## ADDED Requirements

### Requirement: Precompiled game Swift packages
Packaging a shipping game SHALL compile its Swift package ahead of time to a static archive that the
runtime links, so that the game opens no module when it starts.

#### Scenario: A shipped game has no module to open
- **WHEN** a game with Swift behaviours is packaged for shipping
- **THEN** its executable SHALL hold the behaviours, and the package SHALL carry no Swift module

### Requirement: Continuous integration of the remaining desktop targets
CI SHALL build and test macOS on x86-64 and Windows on ARM64 on every pull request, as `Continuous
integration` does for the other desktop targets.

#### Scenario: An architecture nobody develops on
- **WHEN** a change compiles on Windows x86-64 and not on Windows ARM64
- **THEN** the pull request SHALL fail before merge

### Requirement: Continuous integration of benchmarks
A nightly job SHALL run the performance benchmarks with regression detection.

#### Scenario: Performance regression
- **WHEN** a nightly benchmark regresses beyond a threshold
- **THEN** it SHALL be reported with the commit range, so the cause can be bisected

## MODIFIED Requirements

### Requirement: Swift toolchain integration
The build SHALL integrate Swift as a **consumer** of the engine, not a build dependency of the
core:

- The engine's C ABI headers SHALL be generated as a build artefact
- The `CyberdyneKit` Swift package SHALL be buildable with `swift build` against those headers
- Game Swift packages SHALL build to dynamic libraries and be loaded by the runtime; a shipping
  game's static archive is `Precompiled game Swift packages`
- The Swift toolchain version SHALL be pinned per engine release and verified in CI

Building the engine SHALL NOT require a Swift toolchain unless Swift support is enabled.

#### Scenario: Engine builds without Swift
- **WHEN** `CY_SCRIPTING=OFF`
- **THEN** the build SHALL succeed on a machine with no Swift toolchain installed

#### Scenario: Overlay regeneration
- **WHEN** the ABI changes
- **THEN** the overlay generation step SHALL run and CI SHALL verify the committed overlay matches

### Requirement: Continuous integration
CI SHALL, on every pull request: build Linux on x86-64 and ARM64, macOS on ARM64 and Windows on x86-64
in `Development` and `Shipping`, run the test suites, run static analysis and formatting checks,
verify the ABI baseline, verify generated code is current, and produce a licence report.

A nightly job SHALL additionally run sanitiser builds and longer test suites.

The other two supported desktop targets are `Continuous integration of the remaining desktop
targets`, and benchmarks are `Continuous integration of benchmarks`.

**The matrix SHALL compare its legs, not merely run them.** Independent legs answer "does it build
and pass here"; they cannot answer "does it produce the same result there", which is the question
`simulation-and-determinism` and `procedural-content-generation` both depend on. At least one job
SHALL publish one leg's digest and compare it against another leg's, and every cross-platform claim
SHALL be judged by that comparison rather than by two green ticks.

**A cross-compilation target that is built SHALL be built on every pull request**, so that a change
breaking a port fails before merge rather than at the next release.

#### Scenario: Cross-platform break is caught
- **WHEN** a change compiles on Linux but not macOS
- **THEN** the pull request SHALL fail before merge

#### Scenario: Two legs disagree
- **WHEN** two legs of the matrix produce different digests for a claim declared to be identical
  across platforms
- **THEN** the comparison job SHALL fail naming both legs and the digests, rather than each leg
  reporting success in isolation

#### Scenario: A claim no leg can judge
- **WHEN** a criterion's subject is hardware no runner in the matrix has
- **THEN** it SHALL report **not evaluated** with the reason, and SHALL NOT report a pass on the
  evidence of a machine that cannot judge it
