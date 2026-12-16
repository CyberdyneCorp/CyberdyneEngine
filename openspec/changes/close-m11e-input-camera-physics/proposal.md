# Proposal

## Why

The 1.0 gate (`just roadmap-one-zero check`) names `input-and-actions`, `camera-system` and
`physics` as neither Complete nor deferred, with nine requirements still answered by `exempt:m11e`.
The approved M11.e triage builds all nine and defers none, because M12's game slice
(`implement-m12-the-game`) needs each: rebindable actions authored as an asset, text entry for its
menus, input that stays cheap with four players, cameras that respect motion reduction and stay off
the wire, and physics a gameplay system can read in the same tick.

## What Changes

### input-and-actions
- **Text entry.** `Sdl3InputSource` forwards SDL text-editing and text-input events to the input
  server's text stream, splitting a long commit only at code points (`input::utf8_prefix`). The
  play host turns the window's text services on while a text field has focus
  (`Sdl3DisplayServer::set_window_text_input`) and feeds the frame's text to the toolkit. The input
  script gains `text` and `compose`, and `Sdl3EventInjector::text` pushes them through SDL's queue.
- **Input cooking.** A `.cyinput` asset and its identity manifest cook through `tools/import`'s
  `InputImporter` into `cy/servers/input/cooked.h`'s tables (`AssetKind::Input`), under the one
  derivation key and the DDC. The manifest is read through the resolver, so assigning or renaming
  an action re-cooks the asset. `install_input_tables()` declares and registers the result.
- **Input performance.** `integration.input_scale` measures the stated population;
  `InputUser::bindings_evaluated()` makes "only active bindings" observable.

### camera-system
- **Accessibility.** Motion reduction scales head motion (`FirstPersonCamera::set_camera_settings`)
  and camera acceleration (every rig smoothing half-life but collision's) as well as shake;
  `auto_centre` recentres an orbit whenever the player is not looking around.
- **Performance, networking and replay** are measured by new integration cases.
- **Forbidden patterns.** `tools/layercheck` gains `camerapose`: a gameplay-layer call to
  `override_pose` (or its ABI and Swift spellings) fails the layering gate unless a reviewed
  `camera-pose-waiver:` sits above it. The two existing sample calls carry one.

### physics
- **Physics components.** `PhysicsBridge` creates and moves a `CharacterController` for each
  `CharacterBody` entity in the Physics stage and writes its `LocalTransform`.
- **Collision events.** An ECS event channel written in the Physics stage and read in the same
  tick's Simulation stage, and Swift `onCollisionEnter` / `onTriggerEnter` dispatched from the same
  records through the next ABI minor.

## Impact

- Rows: `input-and-actions`, `camera-system` and `physics` move to Complete in
  `docs/roadmap/status.yaml`; their nine entries in `tools/roadmap/requirements-coverage.toml`
  change from `exempt:m11e` to test or gate evidence.
- Code: `platform/desktop-sdl3`, `samples/play`, `src/servers/input`, `src/core/assets`
  (`AssetKind::Input`, appended), `tools/import`, `src/servers/camera`, `tools/layercheck`,
  `src/physics`, `src/ecs`, the ABI and the Swift overlay.
- Evidence: `evidence/falsification.txt` (written by `evidence/mutate.py`) holds the mutation that
  turns each mapped case red.
