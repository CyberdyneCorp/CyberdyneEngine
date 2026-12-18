# Tasks

## 1. input-and-actions
- [x] 1.1 Forward SDL text-editing and text-input events to the text stream; split commits at code points.
- [x] 1.2 Toggle the window's text services on text-field focus in the play host and feed the toolkit; add `text`/`compose` script verbs.
- [x] 1.3 Cook `.cyinput` assets with an identity manifest through `tools/import` into `cooked.h`'s tables.
- [x] 1.4 Measure the stated population in `integration.input_scale`.

## 2. camera-system
- [x] 2.1 Motion reduction drives head motion and acceleration; auto-centre recentres orbits.
- [x] 2.2 Sensitivity applied once, measured across the input and camera servers (`integration.camera_input`).
- [x] 2.3 Measure four player rigs and thirty-two views (`integration.camera_scale`).
- [x] 2.4 Camera state off the wire, semantic state on it (`networking_session`), and replay reconstruction with a directed track (`integration.camera_replay`).
- [x] 2.5 `camerapose` layering check with a fixture, and waivers on the two existing sample calls.

## 3. physics
- [x] 3.1 `PhysicsBridge` drives `CharacterBody` entities through a `CharacterController`, with a step-climb case.
- [x] 3.2 ECS collision event channel read in the same tick's Simulation stage.
- [x] 3.3 Swift `onCollisionEnter` / `onTriggerEnter` through ABI 1.21 (`CyBehaviourVTable.collision`, `cy::game_backend::CollisionDispatch`), compared with a system's view of one contact.

## 4. Record
- [x] 4.1 Mutation proofs in `evidence/falsification.txt`.
- [x] 4.2 Coverage entries and tiers for `input-and-actions` and `camera-system`; regenerate the record.
- [x] 4.2a Input resolution resets only the action records written last tick, and the two timed scale suites run alone, so the input budget holds on CI runners.
- [x] 4.2b The end-of-tick pass republishes steady bindings instead of re-evaluating them; a device lifecycle change forces a full pass.
- [x] 4.3 Coverage entries and tier for `physics`; regenerate the record.
