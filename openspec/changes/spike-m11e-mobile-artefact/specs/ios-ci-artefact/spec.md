## ADDED Requirements

### Requirement: Hosted iOS artefact

Continuous integration SHALL cross-compile the empty project for iOS on a hosted runner and publish
an unsigned device archive and a simulator archive as workflow artefacts. A JSON report SHALL sit
beside each archive and record its size, digest, build time, version and revision.

#### Scenario: Both archives are produced

- **WHEN** the mobile workflow runs on a push to `main` or by hand
- **THEN** it SHALL upload `CyberdyneEmpty-<version>-ios-arm64-development-unsigned.ipa` and
  `CyberdyneEmpty-<version>-iossimulator-arm64-development.zip`, each with its report

### Requirement: Archive verification

The packager SHALL verify the archive it wrote, unpacked again, rather than the build tree. An
archive SHALL be refused when its bundle is not where the target installs it, when `Info.plist`
is not an application's or holds an unexpanded build setting, when the named executable is
missing, or when any Mach-O slice is not arm64, targets an OS below iOS 17, or was built for a
different platform than the target.

#### Scenario: A simulator binary in a device archive

- **WHEN** the executable's build-version command names the iOS simulator and the target is the
  device
- **THEN** verification SHALL fail and name both platforms

### Requirement: Simulator launch report

The simulator archive SHALL be installed on an available iPhone simulator running iOS 17 or newer,
launched with no window server attached, and judged by the report it prints.

#### Scenario: The empty project runs and shuts down

- **WHEN** the application has run
- **THEN** it SHALL have printed the iOS display and platform, 120 frames, a non-zero tick count,
  and exit status 0
- **AND** a printed failure line, a missing report or any other value SHALL fail the launch
