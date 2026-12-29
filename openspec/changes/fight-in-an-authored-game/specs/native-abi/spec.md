# native-abi Spec Delta

## ADDED Requirements

### Requirement: Combat of an authored game through the ABI
ABI 1.25 SHALL append `combat_arm`, `combat_order` and `combat_state`. Arming SHALL be allowed with no phase set and in
a fixed step, and again for an entity that is armed, which keeps the harm it has taken. Orders SHALL be allowed in a
fixed step only, SHALL go to every named entity or, when one is not armed, to none, and SHALL pass over the dead.
Reading SHALL be allowed in every phase. A host without combat SHALL answer `CY_RESULT_UNAVAILABLE`.

#### Scenario: A bad order orders nobody
- **WHEN** one of the entities of an order is not armed
- **THEN** the call SHALL return `CY_RESULT_NOT_FOUND`, and nobody SHALL move

### Requirement: What a battle looks like through the ABI
ABI 1.26 SHALL append `combat_set_health`, `combat_show_side` and `fog_show`, and SHALL grow `CyCombatSpec` by a height
and by what one shoots. A module that passes the struct of 1.25 SHALL be served as before. Health SHALL be given with no
phase set and in a fixed step; what a picture shows SHALL be said in every phase and SHALL change nothing simulated.

#### Scenario: A module of 1.25
- **WHEN** a module arms an entity with the struct of 1.25
- **THEN** its hits SHALL land in the tick that they are made in
