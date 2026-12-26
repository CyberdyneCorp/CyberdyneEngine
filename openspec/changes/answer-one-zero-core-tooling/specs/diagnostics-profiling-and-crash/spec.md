## MODIFIED Requirements

### Requirement: Assertions and health
The engine SHALL define assertion levels with distinct behaviour — checked, ensured, verified, and
fatal — and their behaviour per build configuration SHALL be declared rather than assumed.

The engine SHALL maintain a **health model** with severity levels, aggregating conditions that
subsystems report: frame and tick budget overruns, GPU overruns, memory pressure, streaming deadline
misses, packet loss, rollback frequency, task starvation, and determinism divergence.

Health SHALL be observable in one place, in every build type, so that "something is wrong" is
answerable without attaching a tool.

#### Scenario: One place to look
- **WHEN** a session behaves badly
- **THEN** the health model SHALL report which conditions are active and since when

#### Scenario: Assertion behaviour is declared
- **WHEN** a build configuration is chosen
- **THEN** the behaviour of each assertion level in it SHALL be documented rather than discovered

#### Scenario: An ensured condition recovers in every build
- **WHEN** an ensured condition is false, in any build configuration
- **THEN** the caller SHALL be told so and continue, and the site SHALL be reported once

### Requirement: Crash artefacts
On a crash, fatal assertion, or unrecoverable fault, the engine SHALL write a **crash artefact**
containing: build identity, platform and system information, process and thread state, the
exception or signal, a stack trace with module identities and offsets, the module list, the trace
tail, breadcrumbs, the log tail, health state, and a reference to any reproduction artefact.

The artefact SHALL be **self-contained and symbol-independent**: it SHALL be usable on a machine with
no symbols, and symbolication SHALL occur later against the symbols archived by the build system.

Crash capture SHALL NOT require the editor, a network connection, or a debugger to be present.

The capture path SHALL be defensive: it SHALL assume the process is damaged and SHALL avoid
allocation, locks, and subsystem re-entry where possible.

#### Scenario: A player's crash is diagnosable
- **WHEN** a shipping build crashes on a player's machine
- **THEN** the artefact SHALL identify the build and carry offsets that symbolicate against archived
  symbols

#### Scenario: No editor required
- **WHEN** a dedicated server crashes
- **THEN** the artefact SHALL be written without any tool attached

#### Scenario: A crash report withholds what a capture would
- **WHEN** a log record in the crash report's tail carries a field classified above the capture policy
- **THEN** the report SHALL write a redaction marker in place of the value

#### Scenario: A failed assertion names itself with no trace open
- **WHEN** a fatal assertion fails in a build that installed the crash handler and opened no trace
- **THEN** the report SHALL carry the expression, its site and its message rather than only the signal

#### Scenario: The tails do not need a trace
- **WHEN** a build that installed the crash handler and never opened a trace crashes
- **THEN** the report SHALL hold the last log lines, and the last trace records of the critical and
  important channels, that the process emitted before the crash
