# `src/servers/physics/` — layer 2

`PhysicsServer`, the engine-owned physics interface; the **reference backend** that was written
before Jolt; the character controller; the fixed-step integration on M2's simulation clock; the
determinism probe; and the 2D API.

**Governed by**: `physics`. Section 4.2 of the M4 tasks.

## The order this was written in is the design

`design.md` §4, and `thirdparty-dependencies`: the interface and a trivial implementation come
**before** the library. M0 did it with `DisplayServer` before SDL3, M3 with the RHI before Vulkan.
`PhysicsServer` was defined and made green over `reference/` before a line of Jolt existed, and the
reference backend is retained — it is what proves at every build that the interface does not leak
the library, and it is why `-D CY_PHYSICS=OFF` still simulates.

## What is here

| | |
|---|---|
| `handles.h` | The five object families, as generational handles, and `UserData` |
| `types.h` | Motion types, materials, collision filtering and the project matrix, backend tuning, world description, capabilities, statistics |
| `shapes.h` | Nine shape kinds, the shared cache key, bounds and mass properties |
| `body.h` | Bodies and colliders, and the degree-of-freedom locks the 2D strategy is made of |
| `events.h` | Contact and trigger events, and the buffer a step fills |
| `queries.h` | Ray, shape cast, overlap and closest point, their one filter, and the mid-step guard |
| `constraints.h` | Ten joint kinds, limits, motors (including runtime swing-twist orientation drive) and break thresholds |
| `server.h` | The interface itself |
| `character.h` | The capsule controller, written over the interface's queries |
| `stepper.h` | One step per simulation tick, and the interpolation pair |
| `determinism.h` | The policy, the session validation, and the per-tick divergence probe |
| `components.h` | The ECS component layouts, as plain data |
| `physics2d.h` | The genuinely-2D API over the constrained 3D solver |
| `debug.h` | Debug visualisation, as a sink the caller implements |
| `reference/` | The backend with no library behind it |

## Decisions worth knowing

**The character controller is engine code, not a backend call.** Every solver has one, and every one
of them has different stair behaviour and a different answer at exactly the maximum slope. `physics`
requires that swapping the backend changes no gameplay — and a character that walks differently
after a swap has changed gameplay whether or not any code moved. So it is written once, over
`shape_cast` and `overlap`, and its suite is a conformance test for both backends.

**Nothing here knows about the ECS or the scene.** `PhysicsStepper` publishes into a `TransformSink`
the caller implements, because `cy::scene::LocalTransform` is layer 4 and this is layer 2. The
component *layouts* are here because they are written in physics' vocabulary; the registration and
the transform publication are a layer-4 bridge, and `components.h` says where it belongs.

**The module is not behind `CY_PHYSICS`.** That option gates the Jolt backend and the Jolt fetch.
An interface that exists in some configurations has a test suite that runs in some configurations —
which is M3's `CY_RENDERER_VULKAN` mistake with a longer tail.

**Buoyancy is an engine-owned force adapter.** `src/physics/buoyancy/` queries the authoritative
water system with body-local hull samples, then applies lift, drag and torque through this interface
before the fixed step. Both backends report the capability because both integrate the forces.

**Optional simulation is capability-gated.** The layer-4 `src/physics/ragdoll/` module generates
editable profiles from a finalized skeleton and drives full, powered and partial simulation through
this interface; runtime swing-twist orientation motors follow animation and hit impulses blend back.
Jolt supports cloth through `create_soft_body` and world-space `soft_body_vertices` readback, and
wheeled vehicles through a chassis body, suspension settings, differentials, driver input and
wheel-state readback. Destroying a chassis or world removes its vehicle constraint and step
listener. The reference backend reports cloth and vehicles unsupported and rejects ragdoll
activation through its unsupported constraints capability.

## Where events go

A step fills an `EventBuffer` of `ContactEvent` records. The bridge in `src/physics/` sends them into the
world's collision channel, and `CollisionDispatch` hands the same records to behaviours as
`onCollisionEnter`, `onTriggerEnter` and their siblings. A trigger's coming in and going out are each one
record, whatever ended the overlap. When a tick has more records than the channel holds, the ones that say
something is still inside are dropped first.

## What is not here yet

* **Constraint support in the reference backend.** Jolt maps all ten joint kinds, including
  motors, limits and break events. The reference backend reports constraints unsupported, so its
  capability-gated refusal remains explicit. The layer-4 ECS bridge lives in `src/physics/` and
  creates `Joint` components when the selected backend supports them.
* **Cross-platform determinism.** Not claimed and not tested; `determinism.h` says so at length and
  `validate_session()` rejects a configuration that assumes otherwise.
* **A `CharacterBody` component that moves anything.** The component is declared, but the bridge in
  `src/physics/` only counts it as deferred. A host drives a `CharacterController` itself.
  "Physics components" is `exempt:m11e` until a bridge system does it.

## Leaving a moving platform

`CharacterDescription::inherit_platform_velocity` decides what a character keeps when it leaves the
ground body it was standing on. `HorizontalOnly`, the default, and `Inherit` carry the platform's
horizontal velocity on every airborne step until the character lands. `Inherit` also adds the
platform's vertical velocity once, on the step the ground is lost. `Discard` keeps nothing. The
policy used to be written into a velocity that `move()` overwrote a few lines later, so every
policy behaved as `Discard`. `integration.physics_behaviour`'s "leaving a moving platform applies
the configured inherited-velocity policy" is the regression case.
