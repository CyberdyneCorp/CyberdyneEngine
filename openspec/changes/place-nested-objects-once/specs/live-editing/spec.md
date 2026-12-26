## ADDED Requirements

### Requirement: Play keeps an object on its parent
A play session, in the editor and in a package, SHALL publish placements that put every object where it is
simulated once its authored parents' placements are applied, and SHALL apply no parent twice. An object
that stays on its parent SHALL keep its stored placement unchanged while only the parent moves.

This SHALL hold for an object that a behaviour has put on another parent or on none, and for one whose
container has no placement of its own to publish. An object built again during play SHALL be on the parent
it was authored on.

#### Scenario: Play begins
- **WHEN** play begins in a world where an object is below one that is moved, turned and stretched
- **THEN** the object SHALL be drawn where it was in the edit view, and no temporal history SHALL be dropped

#### Scenario: A behaviour moves the parent
- **WHEN** a behaviour moves an object that has others below it
- **THEN** those SHALL move with it once

#### Scenario: Play stops
- **WHEN** play stops
- **THEN** the document SHALL be byte for byte what it was
