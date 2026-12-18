## MODIFIED Requirements

### Requirement: Implementation status is recorded in one place
The project SHALL maintain exactly one authoritative record of per-capability implementation
status: the capability, its tier, the milestone that last advanced it, and the change that did so.

A change that implements or advances a capability SHALL update that record in the same change. A
change SHALL NOT claim a tier the record does not support.

Status SHALL be reported by a recipe rather than read by hand, and the recipe SHALL fail when the
record references a capability that does not exist, or omits a capability that does.

A summary of the record that the repository's documentation carries — the capability matrix's
lists, and the README's headline counts of capabilities, requirements, scenarios and rows at each
tier — SHALL be rendered from the record and the specifications, and the status recipe SHALL fail
while any of them disagrees.

#### Scenario: Status cannot drift from the specifications
- **WHEN** a capability is added or renamed
- **THEN** the status recipe SHALL fail until the record is updated

#### Scenario: A tier claim is traceable
- **WHEN** a capability is listed as Working
- **THEN** the record SHALL name the change that advanced it

#### Scenario: A summary of the record cannot drift
- **WHEN** a change moves a capability to Complete, or archives a requirement, without updating the
  README's headline counts
- **THEN** the status recipe SHALL fail naming each stale count, and SHALL rewrite them from the
  record when asked to regenerate its lists
