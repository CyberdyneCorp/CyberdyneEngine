## ADDED Requirements

### Requirement: Collision callbacks through the ABI
ABI 1.21 SHALL append `CyCollisionEvent`, `CyCollisionPhase` and `CyBehaviourVTable.collision`. The
embedder SHALL dispatch each record of the physics bridge's collision channel to the behaviours of
both entities, during `CY_PHASE_FIXED_UPDATE` of the tick the step produced it, each from its own
point of view: `entity` the receiver, `other` the entity touched, and the normal pointing from
`other` towards `entity`. A module compiled before 1.21 SHALL receive no collision callback and
SHALL NOT be read past its vtable. The Swift overlay SHALL deliver the records to
`onCollisionEnter`, `onCollisionStay`, `onCollisionExit`, `onTriggerEnter`, `onTriggerStay` and
`onTriggerExit` by phase and trigger flag, and SHALL register the vtable entry only for a class
that wrote one of them.

#### Scenario: A system and a behaviour see one contact
- **WHEN** a crate lands on a floor and both carry a behaviour taking collisions
- **THEN** each behaviour SHALL receive the record a Simulation-stage system reads in the same tick,
  with the same pair, point and impulse and the normal signed for the receiver

#### Scenario: An older module takes no collision
- **WHEN** a module registered a vtable shorter than 1.21's
- **THEN** a contact of its entity SHALL make no call into it
