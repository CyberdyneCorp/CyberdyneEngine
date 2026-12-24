# input-and-actions — delta

## ADDED Requirements

### Requirement: A scripted run reads its script alone
While an input script drives a run, the platform input source SHALL read only the script's key,
pointer, text and gamepad events, and SHALL count the device events it turned away.

#### Scenario: A mouse nudged during a scripted run
- **WHEN** a person moves the mouse or presses a key while a script plays
- **THEN** the run SHALL end as it does with nobody at the desk

#### Scenario: A person plays
- **WHEN** a run has no input script
- **THEN** every device's events SHALL be read
