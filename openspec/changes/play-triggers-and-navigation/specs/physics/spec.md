# physics Spec Delta

## MODIFIED Requirements

### Requirement: Collision events
Collision and trigger events SHALL be delivered as ECS event channels: `CollisionEnter`,
`CollisionStay`, `CollisionExit`, `TriggerEnter`, `TriggerStay`, `TriggerExit`, each carrying the
entity pair, contact points, normals, and impulses where applicable.

Events SHALL be written during the physics step and readable in the same tick's `Simulation`
stage.

Behaviours SHALL additionally receive callback forms (`onCollisionEnter`, `onTriggerEnter`) for
ergonomic scripting, dispatched from the same event data.

An overlap with a trigger SHALL begin once and end once. It SHALL end when either entity leaves, is
destroyed, is disabled or is moved away, and SHALL NOT end because a body in it came to rest. A disabled
entity's body SHALL take no part in the simulation until it is enabled again. When a tick has more events
than its channel holds, beginnings and ends SHALL be kept before continuations.

#### Scenario: Systems and behaviours see the same events
- **WHEN** a collision occurs
- **THEN** both a system reading the channel and a behaviour receiving the callback SHALL observe
  identical data in the same tick

#### Scenario: Contact filtering
- **WHEN** a body enables contact reporting only above an impulse threshold
- **THEN** events below the threshold SHALL not be generated, avoiding event floods on resting
  contacts

#### Scenario: A visitor is destroyed inside
- **WHEN** an entity inside a trigger is destroyed, disabled or put elsewhere by a behaviour
- **THEN** the trigger's behaviour SHALL receive one `onTriggerExit` in the next tick

#### Scenario: A visitor comes to rest inside
- **WHEN** a body falls asleep inside a box, sphere, capsule or cylinder trigger
- **THEN** no `onTriggerExit` SHALL be delivered until it leaves

#### Scenario: Play stops with a visitor inside
- **WHEN** a session ends while an overlap is going on
- **THEN** nothing SHALL be delivered after it, and the next session SHALL deliver its own beginning

## ADDED Requirements

### Requirement: Authored triggers
A `Collider` in an authored world SHALL carry whether it is a trigger. A trigger SHALL stop nothing, and
SHALL need no body: without one it stands where its node does.

#### Scenario: A volume with no body
- **WHEN** a world has a node with a `Collider` whose `trigger` is true and no body component
- **THEN** a character that walks through it SHALL not be stopped, and the node's behaviour SHALL receive
  one `onTriggerEnter` and one `onTriggerExit`
