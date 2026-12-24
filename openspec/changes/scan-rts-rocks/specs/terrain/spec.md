## ADDED Requirements

### Requirement: Scanned rocks replace built ones without moving the game
A map source SHALL be able to name a set of scanned rocks for its rock props to be made of. A map that names none
SHALL be cooked with the built shapes, as before.

A scanned rock SHALL fill the bounds of the built shape it replaces, so nothing that is decided by a prop's bounds
changes with it. A rock set that is damaged, or that lacks a rock the props use, SHALL fail the cook with a reason.

#### Scenario: Taking up a rock set
- **WHEN** a map that has rock props names a rock set
- **THEN** each prop's bounds and first material SHALL be what they were, and its surface SHALL be the scan's

#### Scenario: A damaged set
- **WHEN** the named file is truncated, mistyped or refers past its own vertices
- **THEN** the cook SHALL fail and name the file
