## ADDED Requirements

### Requirement: The 1.0 audit only trusts tier criteria it runs
The 1.0 audit SHALL count Complete tier criteria only from the M11.e evaluation plan,
including inherited permanent criteria. It SHALL NOT count criteria declared only by
later milestones or by an earlier milestone that has not joined the permanent set.

#### Scenario: A tier expectation exists only outside the M11.e plan
- **WHEN** a capability is recorded Complete and the only criterion expecting that tier is outside the M11.e evaluation plan
- **THEN** the 1.0 audit SHALL fail and name the capability as unevaluated
