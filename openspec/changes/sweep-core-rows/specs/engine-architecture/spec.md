## MODIFIED Requirements

### Requirement: C++20 as the implementation language
Engine code SHALL target **C++20** and SHALL make use of concepts for template constraints,
`std::span` for non-owning views, designated initializers for descriptor structs, `constexpr`
evaluation for compile-time tables, three-way comparison where ordering is needed, and
coroutines only where a subsystem explicitly documents their use.

The engine SHALL be compiled with **exceptions and RTTI disabled** (`-fno-exceptions`,
`-fno-rtti`); fallible operations SHALL return `cy::Expected<T, Error>` and programmer errors
SHALL use the assertion macros in `core/diagnostics`.

C++20 **modules** SHALL NOT be required: headers are the canonical interface form. The build
MAY offer an experimental modules path, and migrating to modules is an explicitly deferred
decision.

#### Scenario: Fallible call
- **WHEN** an operation can fail for reasons the caller must handle (file missing, device lost)
- **THEN** it SHALL return `cy::Expected<T, Error>` rather than throwing or returning a bare
  error code

#### Scenario: Programmer error
- **WHEN** an invariant that no correct caller can violate is broken
- **THEN** `CY_ASSERT` SHALL fire in debug and development builds, and the condition SHALL be
  documented as a precondition rather than checked in shipping builds

#### Scenario: Dropping the flags fails the build
- **WHEN** an engine translation unit is compiled with exceptions or RTTI enabled
- **THEN** a test translation unit compiled with the engine's own options SHALL refuse to compile,
  naming the contract that was lost, rather than the build passing with the flags silently gone
