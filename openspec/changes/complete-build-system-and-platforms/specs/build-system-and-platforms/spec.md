## MODIFIED Requirements

### Requirement: Cross-compilation and toolchains
The build SHALL support cross-compilation through CMake toolchain files, with a documented
toolchain per target, and SHALL not require the host and target to match.

#### Scenario: Cross-compiling for ARM64 Linux
- **WHEN** a toolchain file for ARM64 Linux is supplied
- **THEN** the engine SHALL cross-compile from an x86-64 host without source changes

#### Scenario: Every pull request cross-compiles
- **WHEN** a pull request changes any file
- **THEN** continuous integration SHALL cross-compile the engine for ARM64 Linux from an x86-64
  host and for the mobile target, and a pull request whose change breaks either SHALL fail before
  merge
