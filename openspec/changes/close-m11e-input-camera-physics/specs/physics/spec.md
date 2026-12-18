## MODIFIED Requirements

### Requirement: Physics components
Physics SHALL be expressed as ECS components:

| Component | Meaning |
|---|---|
| `RigidBody` | Dynamic body: mass, centre of mass, inertia, damping, gravity scale, sleep settings |
| `StaticBody` | Non-moving collision geometry |
| `KinematicBody` | Moved by code or animation; pushes dynamic bodies but is not pushed |
| `Collider` | A shape with a local transform, material, and layer/mask; several may attach to one body |
| `CharacterController` | Capsule-based movement controller (see below) |
| `Constraint` | A joint between two bodies |
| `Trigger` | A non-solid volume reporting overlap events |
| `PhysicsMaterial` | Friction, restitution, and their combine modes |

Shapes SHALL include: sphere, box, capsule, cylinder, convex hull, triangle mesh (static only),
height field, and compound.

A character entity (`CharacterBody`, the controller's authored description) SHALL be driven by the
physics bridge: the bridge owns one controller per such entity, moves it once per fixed step in
the `Physics` stage from the entity's `CharacterMotion` (desired velocity and jump), writes the
resulting placement into `LocalTransform`, and writes the controller's outcome (velocity, ground
state, step-up) back into `CharacterMotion`.

#### Scenario: Multiple colliders per body
- **WHEN** a body has several colliders
- **THEN** they SHALL form a compound shape with a combined mass distribution computed from their
  volumes and the body's density or explicit mass

#### Scenario: Triangle mesh on a dynamic body
- **WHEN** a triangle mesh collider is placed on a dynamic body
- **THEN** it SHALL be rejected with a diagnostic recommending convex decomposition, since
  concave dynamic bodies are not supported

#### Scenario: A character entity climbs a step
- **WHEN** an entity with a `CharacterBody` and a `CharacterMotion` asking to walk forward meets a
  step below the step offset, with only the `Physics` stage running
- **THEN** its `LocalTransform` SHALL rise onto the step, and `CharacterMotion` SHALL report the
  step-up and a grounded character

### Requirement: Collision events
Collision and trigger events SHALL be delivered as ECS event channels: `CollisionEnter`,
`CollisionStay`, `CollisionExit`, `TriggerEnter`, `TriggerStay`, `TriggerExit`, each carrying the
entity pair, contact points, normals, and impulses where applicable. The six MAY be carried as one
channel whose records name their phase and whether a trigger was involved.

Events SHALL be written during the physics step and readable in the same tick's `Simulation`
stage.

Behaviours SHALL additionally receive callback forms (`onCollisionEnter`, `onTriggerEnter`) for
ergonomic scripting, dispatched from the same event data.

#### Scenario: Systems and behaviours see the same events
- **WHEN** a collision occurs
- **THEN** both a system reading the channel and a behaviour receiving the callback SHALL observe
  identical data in the same tick

#### Scenario: Contact filtering
- **WHEN** a body enables contact reporting only above an impulse threshold
- **THEN** events below the threshold SHALL not be generated, avoiding event floods on resting
  contacts

#### Scenario: No stale events
- **WHEN** a tick's `Simulation` stage reads the channel
- **THEN** it SHALL see only the records the same tick's physics step wrote
