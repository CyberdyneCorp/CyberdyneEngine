# `src/abi/` — layer 6

The stable flat C ABI exported to scripting languages and extensions. Symbols are `cy_*`; the ABI is
the boundary at which C++ types stop.

**Governed by**: `native-abi`. Landed at M4.

## The one exported symbol

```c
const CyInterface* cy_get_interface(uint32_t requested_major, uint32_t requested_minor);
```

Everything else is reached through the returned table. A module is a shared library exporting
`cy_module_entry`, described by a `module.toml`; the loader is `cy/abi/module.h`.

## What is here

| | |
|---|---|
| `include/cy/abi/cy_abi.h` | **The ABI.** Pure C. Opaque handles, POD structs, function-pointer table, `CyResult` codes. The only file a Swift, Rust or C consumer needs. |
| `include/cy/abi/errors.h` | `cy::Expected<T, Error>` → `(CyResult, out-parameter)`, and the thread-local last error |
| `include/cy/abi/host.h` | What is behind `CyEngine`, `CyWorld` and `CyBehaviourType` |
| `include/cy/abi/var.h` | `CyVar` marshalling: the reference-counted heap payload and the inline constructors |
| `include/cy/abi/module.h` | Manifests, images, **generations**, and the reload sequence |
| `include/cy/abi/live_reload.h` | Performing that sequence against a runtime that is still ticking |
| `abi_baseline.json` | The committed machine-readable description. The gate diffs against it; the Swift overlay and the Rust SDK are generated from it. |
| `abi_approvals.toml` | Reviewed, recorded exceptions to the gate. Empty, and meant to stay that way. |

## What ABI 1.1 added, and why

M5's task 1.2. The table had 31 entries and no way to look at a component the *engine* registered,
no way to read a chunk, and no `CyStage` or `CySeverity` — so two Swift enums were hand-copied from
engine enums with nothing to check them against, and **one of them was wrong**: `Severity` carried
six enumerators against the engine's three, `Log.info` put 2 on the wire, and every informational
line from a Swift behaviour arrived in the engine's log as `[error]` on a run that reported green.

| Added | Why |
|---|---|
| `CySeverity`, `CyStage` | The two enums the overlay copied by hand. Generated now, and `src/interface.cpp` asserts every value — and the stage *count* — against `cy::DiagnosticSeverity` and `cy::ecs::Stage`. |
| `CY_VAR_I8` … `CY_VAR_U64` | One integer width was not enough: every reflected engine component disagrees with it. The payload is always the widened value in `as_i64`; the tag is the storage width, and a write that does not fit is refused rather than truncated. |
| `world_component_count`, `world_component_info`, `world_component_field` | A generated inspector is "enumerate what is there, describe each field, read it, write it". Two of those four did not exist. |
| `world_parent`, `world_set_parent`, `world_child_count`, `world_child` | An outliner. |
| `world_chunks`, `CyChunk` | The bulk read. `Systems.swift` said it plainly: at 1.0 "NONE of them hands a module a chunk". |
| `service_open` … `service_poll`, `CyServiceRequest`, `CyServiceEvent` | ABI 1.2's asynchronous, cancellable editor-service envelope. Payload schemas remain independently versioned. |
| `vfx_effect_parameter_set`, `vfx_effect_parameter_get` | ABI 1.4's typed access to an exposed parameter on one playing scene effect entity. The runtime binds the VFX owner to the host; a build without VFX reports `UNAVAILABLE`. |

**A component the engine registered is now reachable through every existing entry**, not only
through the three above. `CyWorld_T::record_or_import` turns the engine's `reflect::TypeInfo` into
the same `ComponentRecord` a module registration produces, once, on first use — so
`component_get_var`, the typed fast paths and `world_borrow_component` all work on a scene's
`LocalTransform` without thirteen thunks learning about a second kind of component. See
`include/cy/abi/host.h`.

## What ABI 1.3 adds, and why

`add-swift-game-api`. Up to 1.2 a Swift game reached input, physics, cameras and audio only through
components a C++ host carried for it (`samples/04-character/game/Contract.swift`). An RTS needs the
verbs themselves, so 1.3 appends 38 entries — time, input, camera, physics queries, navigation,
audio, spawning — and `CyBehaviourVTable.frame_update`. The per-entry reference (phases,
determinism, ownership, errors) is `openspec/changes/add-swift-game-api/design.md`; the header states
the shared rules once, above `CyPhase`.

| | |
|---|---|
| Phases | `CyPhase`: none, fixed update, frame update. Each entry lists `[N F U]`; any other phase is `CY_RESULT_PERMISSION_DENIED`, in every build. |
| Determinism | Everything allowed in a fixed step answers from simulation state with a total order on every list. The pointer, the modifier keys and camera reads are frame-update only. |
| Ownership | Values, caller-owned structs, caller buffers with `world_chunks`' sizing pattern. Service handles are integers, never engine addresses. |
| The seam | Thunks in `src/abi/src/game/`, one file per group; each calls an abstract backend (`include/cy/abi/game/`) bound on `CyEngine_T::game`. `cy_abi` names no server. The adapters are `src/game_backend/`. |

Every 1.3 entry is implemented; none answers `CY_RESULT_NOT_IMPLEMENTED`. `unit.abi` covers the
table shape, the phase rule, `struct_size` in both directions and the 1.3 layouts
(`test_game_services.cpp`), then each group against fake backends.

### Input and camera

| Entries | Phases | Behind them | Notes |
|---|---|---|---|
| `input_find_action`, `input_action_state`, `input_action_state_by_name` | N F U | `cy::game_backend::InputAdapter` over `InputServer` | The state is the record `resolve_tick` wrote for the last tick, never a device: a press and a release inside one tick read `press_count` 1 and `release_count` 1, and a replay fed the same events reads the same bytes. An action index the user lacks is NOT_FOUND; a user the server lacks is OUT_OF_RANGE. |
| `input_pointer`, `input_modifiers` | N U | the mouse and keyboard the server routes to that user | Device state. Position and held buttons are the devices' as of the last resolved tick; the edges (buttons pressed and released, motion, wheel) are "since the previous frame update", which the server does not keep, so the host calls `InputAdapter::observe_pending()` before every `resolve_tick` and `begin_frame()` once per frame. `IN_WINDOW` and `OVER_UI` are the host's (`set_pointer_focus`). No pointing device is OK with `PRESENT` clear. The engine has no Super key, so `CY_INPUT_MOD_SUPER` is never set. |
| `input_find_context`, `input_push_context`, `input_pop_context` | N F U | the server's registered `MappingContext`s and each user's stack | A handle is the server's `ContextHandle` bits. A push marks the user's table dirty and is resolved at the next tick, never mid-tick. ALREADY_EXISTS for a context already on the stack, OUT_OF_RANGE for a full one. |
| `camera_active`, `camera_view`, `camera_screen_to_ray`, `camera_world_to_screen` | N U | `cy::game_backend::CameraAdapter` over `CameraServer` and the `cy::camera` projections | A camera is a `RigHandle`'s bits; a destroyed rig is NOT_FOUND. The host names the primary view (`set_primary_view(rig, RenderViewRequest)`); reads produce that view from the rig's last evaluation. The pick ray starts on the near plane and `max_distance` reaches the far plane (an infinite far plane is `screen_rect_to_frustum`'s 10^6 m stand-in). `ON_SCREEN` also requires the point to be in front of the near plane. |
| `camera_set_target`, `camera_set_pose`, `camera_clear_pose` | N F U | the rig: `set_target`, `override_pose`, `clear_pose_override` | Presentation: OK and nothing while `CY_TIME_RESIMULATING` is set. `set_target` binds the focus (an entity by its `CyEntity` value, which the host samples like every binding), cuts when `blend_seconds` is zero, and records yaw, pitch and distance as the rig's `CameraAdapter::Framing`: the server has orbit intents (look deltas, zoom) and no absolute orbit, so the host's rig reads it. A rig whose definition has no Target node refuses a target (INVALID_ARGUMENT). An all-zero quaternion is the identity. |

Tests: `unit.abi` (`test_game_input.cpp`, `test_game_camera.cpp`, against fake backends) and
`integration.game_backend_input` (a real `InputServer`, live and replayed) /
`integration.game_backend_camera` (a real rig; a world point projected and cast back lies on the ray,
and a resimulated `camera_set_target` changes nothing).

### Time, audio and spawning

| Entries | Phases | Behind them | Notes |
|---|---|---|---|
| `time_get` | N F U | the host clock (`GameServices::clock`), no backend | `frame_delta` and `interpolation` are zero in F. `BehaviourRuntime::fixed_update` runs in F and the new `frame_update` in U, each under a `PhaseScope`. |
| `audio_find_cue`, `audio_play`, `audio_stop`, `audio_voice_playing`, `audio_find_bus`, `audio_set_bus_volume` | N F U | `cy::game_backend::AudioAdapter` over `AudioServer` and its `BusGraph` | Presentation: `play`, `stop` and `set_bus_volume` are OK and do nothing while `CY_TIME_RESIMULATING` is set. Handles carry the server's generations, so a stale voice stops nobody. Fades, fade-ins and attached voices are advanced by `AudioAdapter::update`, once per frame. No free voice is OK with a null voice. |
| `spawn_resolve` | N F U (loads only in N) | `cy::game_backend::SpawnAdapter` over `SceneTree` | A prefab is a `SceneDescription` (node 0 the root). Outside N a prefab that is not resident is UNAVAILABLE. |
| `spawn_instantiate`, `spawn_instantiate_many`, `spawn_destroy` | N F | as above | Structural: each success bumps the world's epoch. A batch is all or nothing and writes the caller's roots only on success; destroy runs the destroy callbacks child first. A null parent attaches under the tree's root. |

Tests: `unit.abi` (`test_game_time.cpp`, `test_game_audio.cpp`, `test_game_spawn.cpp`, against fake
backends) and `integration.game_backend_audio` / `integration.game_backend_spawn` against the real
servers.

### Physics queries and navigation

| Entries | Phases | Behind them | Notes |
|---|---|---|---|
| `physics_raycast`, `physics_raycast_all`, `physics_shape_cast`, `physics_overlap` | N F U | `cy::game_backend::PhysicsQueryAdapter` over `PhysicsServer`'s const queries | A null filter is layer 0, every layer, nothing ignored. Lists are ordered by distance, then entity, then body handle (overlaps by entity, each once), and the single raycast is the head of that order, so a fixed step gets the same answer on every run. The ignore list's entities become bodies through the embedder's `EntityBodies`. UNAVAILABLE while the step runs, in every build. Shapes are cached by their `CyShape`; the first use of a new shape creates it, so do it on the game thread or `prewarm()` it. Safe from a job worker. |
| `nav_find_path` | N F U | `cy::game_backend::NavigationAdapter`: `find_path` + `straighten` over the world's mesh | No path is OK with `CY_NAV_PATH_FOUND` clear. Per-call scratch, so safe from a job worker. An unbound world is NOT_FOUND. |
| `nav_request_path`, `nav_poll_path`, `nav_cancel_path` | F | the world's `PathQueue` | Delivered on a tick set by what was queued before it, never by the load: the queue's latency after submission, or later when its host spreads a crowd's searches over updates. A query id is the world in the high 32 bits and the queue id plus one in the low. A READY path that does not fit is held, not lost: BUFFER_TOO_SMALL with `point_count`, and a larger buffer takes it. A cancelled query polls CANCELLED once, then NOT_FOUND. |
| `nav_agent_configure` | N F | `NavAgent` component + the world's `Crowd` | Structural the first time (adds `NavAgent`, bumps the epoch). |
| `nav_agent_move_to`, `nav_agent_stop` | F | `NavigationAdapter::update` | Recorded at the call and applied in the tick's navigation update, in entity order, so script order within a tick cannot matter. The adapter is the agent system for configured agents: it steps the queue, takes paths, steers through the crowd and moves agents (through `AgentMotion` when the host binds one). |
| `nav_agent_state` | N F U | `NavAgent` + the crowd | `CY_NAV_AGENT_EVENT` is set by the update that arrived or failed and cleared by the next: exactly one tick. |

Tests: `unit.abi` (`test_game_physics.cpp`, `test_game_navigation.cpp`, against fake backends) and
`integration.game_backend_physics` (reference server) / `integration.game_backend_navigation` (a real
mesh, queue and crowd).

## What ABI 1.5 adds, and why

`add-swift-m12-gaps`. M12's RTS needs three things 1.4 could not give a Swift game: systems the
engine schedules, the tree callbacks and `@Node`, and physics beyond queries. 1.5 appends eleven
entries and five `CyBehaviourVTable` members; the per-entry reference is
`openspec/changes/add-swift-m12-gaps/design.md`.

| Entries | Phases | Behind them | Notes |
|---|---|---|---|
| `register_system` | N | the host's system registry; `cy::abi::ScriptSystems` (`include/cy/abi/systems.h`) | One record per name per generation. `ScriptSystems::install(schedule)` adds one `ecs::Schedule` entry per name with the declared access, so the scheduler orders it against native systems by `jobs::AccessSet`'s rules; the entry resolves the current generation's record on every run, so a reload changes what runs without touching the schedule. A later generation that changes a system's stage or access is refused (UNSUPPORTED) and so is its reload (`ReloadFailure::SystemChanged`). `ScriptSystems::run` sets the stage's phase once; the world is held iterating while a body runs. |
| `node_find` | N F U | `cy::abi::game::SceneBackend`, implemented by `cy::game_backend::ScriptSceneBridge` over `SceneTree` | Relative to a node, or absolute. NOT_FOUND leaves the output alone. |
| `physics_apply_force`, `physics_apply_impulse`, `physics_apply_torque`, `physics_set_velocity` | N F | `PhysicsBodyBackend`, implemented by `PhysicsBodyAdapter` | A body that cannot move is INVALID_ARGUMENT rather than silently ignored; force and torque wake the body; UNAVAILABLE during the step. |
| `physics_get_velocity` | N F U | as above | Either output may be null. |
| `character_create`, `character_destroy` | N F | `CharacterBackend`, implemented by `CharacterAdapter` over `cy::physics::CharacterController` | One per entity; zero fields are the description's defaults; the body carries the entity. |
| `character_move` | F | as above | One step of the clock's fixed delta, applied at the call. |
| `character_state` | N F U | as above | `struct_size` both ways. |
| vtable `enter_tree`, `ready`, `enable`, `disable`, `exit_tree` | the pump's | `BehaviourRuntime::tree_callback`, called by `ScriptSceneBridge` from the scene tree's pump | Through the creating generation's vtable; null for a module compiled before 1.5. |

Tests: `unit.abi` (`test_game_systems.cpp`, `test_game_scene.cpp`, `test_game_bodies.cpp`,
`test_game_character.cpp`, the 1.5 layouts and table shape), `integration.abi_reload` (a C module's
system run through the scheduler, rebound by a reload, and a reload that moves it refused), and
`integration.game_backend_bodies` / `_character` / `_scene` against the real servers and tree.

## What ABI 1.6 adds, and why

`add-swift-ui-bindings`, issue #91's follow-up to #102. CyberUI reached the screen with no way for a
module to touch it: the strategy HUD was C++ game code because nothing else could build it. 1.6
appends fourteen `ui_*` entries and one `CyBehaviourVTable` member; the reference is
`openspec/changes/add-swift-ui-bindings/design.md`.

| Entries | Phases | Behind them | Notes |
|---|---|---|---|
| `ui_root`, `ui_create`, `ui_destroy` | N U | `cy::abi::game::UiBackend` (`include/cy/abi/game/ui.h`), implemented by `cy::game_backend::UiAdapter` (`cy::game-backend-ui`, behind `CY_UI`) over the embedder's `ElementStore` | Five kinds: panel, label, image, progress bar, button. `CyUiElement` is the store's `ElementId` flat, generation high, so a destroyed element's handle is NOT_FOUND rather than its slot's next occupant. A module reaches the root and the elements it created; the embedder's own (the developer console) are NOT_FOUND. |
| `ui_set_layout`, `ui_set_style`, `ui_set_text`, `ui_set_image`, `ui_set_progress`, `ui_set_visibility`, `ui_set_opacity` | N U | as above | `CyUiLayout` and `CyUiStyle` read zero as each field's default, so a zeroed layout is the engine's (a content-sized, stretching flex child). A write the kind does not take, a NaN, or an opacity outside [0, 1] is INVALID_ARGUMENT; a progress fraction is clamped. Each marks the dirty state `samples/13-rts-selection/hud.cpp` marks for the same change. |
| `ui_element_rect`, `ui_hit_test`, `ui_focus`, `ui_set_focus` | N U | as above | A hit is the topmost element under the point, or its nearest ancestor the module created; over the world it is null, not a failure. Only a button takes focus. |
| vtable `ui_event` | U | `BehaviourRuntime::ui_event`, called by the embedder with what `UiAdapter::route_pointer` queued | A press and a release of the left button over one button is a CLICK; a focus change is BLUR then FOCUS. Delivered to every live instance on the element's owner, through the creating generation's vtable; null for a module compiled before 1.6. |

**The interface is presentation**: a fixed step is refused, so nothing in the simulation can depend
on an element and a resimulated tick cannot build one twice. A click arrives in the frame; a game
acts on it in the next fixed step, as with a key.

Tests: `unit.abi` (`test_game_ui.cpp`: the phase rule, the unbound backend, each entry's checks, the
table shape, `ui_event` dispatch and the pre-1.6 prefix; `test_layout.cpp`: the 1.6 layouts),
`integration.game_backend_ui` (the adapter over a real store), and `render.rts_api_hud` (a Swift HUD
against the C++ one).

## What ABI 1.7 adds, and why

`add-swift-animation-api`, issue #76 stage 4. The RTS's units must animate from Swift, and until
1.7 nothing of `cy::animation` crossed the boundary. 1.7 appends fourteen entries, all reaching
`cy::animation::AnimationSystem` through `cy::abi::game::AnimationBackend`
(`include/cy/abi/game/animation.h`), implemented by `cy::game_backend::AnimationAdapter` in
`src/game_backend/animation/` — a module of its own, built only with `CY_ANIMATION`.

| Entries | Phases | Notes |
|---|---|---|
| `animation_attach`, `animation_detach` | N F | Structural: each success bumps the world's epoch. The rig is a name the host registered; the instance exists when attach returns. ALREADY_EXISTS for a second animator. |
| `animation_play`, `animation_stop` | N F | A requested crossfade to any state of the program (`graph::pose::request_state`), or back to its entry state; zero seconds is a cut; it runs to completion and the program is consulted again where it lands. The entered state's clips start at zero. |
| `animation_set_float`, `animation_set_bool`, `animation_fire_trigger` | N F | Program parameters. A trigger reads 1 for exactly the next tick's advance. |
| `animation_get_float`, `animation_state`, `animation_root_motion` | N F U | `CyAnimatorState` names its states by `CY_NAME_HASH`. |
| `animation_events` | N U | The events of the ticks since the previous frame, once per frame (`AnimationAdapter::begin_frame`), with `world_chunks`' sizing pattern. |
| `animation_take_root_motion` | F | Only from an animator in `CY_ROOT_MOTION_ACCUMULATE`. |
| `animation_set_root_motion` | N F | `CY_ROOT_MOTION_CHARACTER` feeds the entity's character controller every tick (`AnimationAdapter::update`), and needs one. |
| `animation_joint_pose` | N U | A joint's world placement from the evaluated pose. |

NAMES ARE HASHED. A 1.3 entry hands back no engine pointer, so a state or an event name crosses as
`CY_NAME_HASH` — FNV-1a, 64 bits, over the UTF-8 bytes, with the offset basis and prime the header
defines — computed by `cy::abi::game::name_hash` here and `AnimationName` in CyberdyneKit, and held
to the published FNV-1a vectors on both sides.

Tests: `unit.abi` (`test_game_animation.cpp`, the phases, the argument checks, `struct_size`, the
events' sizing pattern, the epoch and the hash, and the 1.7 table shape), and
`integration.game_backend_animation` against a real `AnimationSystem` in a `runtime::Simulation`.

## What ABI 1.8 adds, and why

`openspec/changes/add-deterministic-math` stage 8 (design §13). A `Lockstep` session's state is
`cy::detmath::Fixed`, and until 1.8 a module could neither carry one across the boundary without a
float in between, nor evaluate the engine's transcendentals, nor give a lockstep session an order.
1.8 appends 21 entries and the types they need.

| Added | Phases | Notes |
|---|---|---|
| `CyFixed` (`int64_t`, Q32.32), `CyAngle` (`uint32_t`, a binary angle), `CyFixedVec2`, `CyFixedVec3`, `CyFixedQuat` | | Raw integers, never converted through floating point |
| `CY_VAR_FIXED` | | The raw value in `as_i64`; the tag names the format, as 1.1's integer tags name a width |
| `component_get_fixed`, `component_set_fixed` | N F U | The typed fast path for a `CY_VAR_FIXED` field |
| `detmath_kernel_version`, `detmath_sqrt` … `detmath_pow` | (pure) | One call into `cy::detmath` each, raw in and raw out (`src/game/detmath_thunks.cpp`); no engine handle, no phase, no failure: every function is defined for every input |
| `detmath_evaluate` | (pure) | A `CyDetmathFunction` over spans of `CyFixed`; angles in the low 32 bits |
| `lockstep_enlist` | N | A unit joins the session before its first tick; its index is its identity, its entity only presentation |
| `lockstep_order` | F U | A move or stop order for a group, recorded into the session's command stream for its next tick, payload raw `CyFixed` |
| `lockstep_unit`, `lockstep_status` | N F U | A unit's authoritative state (`CY_LOCKSTEP_UNIT_MOVING`, the one-tick `CY_LOCKSTEP_UNIT_ARRIVED`); the session's tick, log, hash, digest and peer disagreements |

THE FLOAT BOUNDARY HOLDS AT THE ABI (task 8.2). `CyWorld_T::set_determinism_profile` is the
embedder's statement of its session's profile; under `CrossPlatform` or `Lockstep`,
`component_set_f32`, `component_set_vec3` and `component_set_var` with a float kind refuse a
`CY_VAR_FIXED` field with `CY_RESULT_PERMISSION_DENIED`, naming it. Below those profiles the same
write is the ordinary type mismatch.

`cy::core-detmath` is a PRIVATE dependency of this module: it defines `CY_DETERMINISM_MATH` for
whatever links it publicly, and every consumer of the ABI is not a deterministic-math session. The
lockstep path's session lives in `cy::game-backend-lockstep` (`src/game_backend/lockstep/`), which
does link it.

Tests: `unit.abi` (`test_game_detmath.cpp`: every entry against the kernel's function, the span
entry, the raw round trip of a fixed field and the profile refusal; `test_game_lockstep.cpp`: the
phases, the argument checks and `struct_size` against a fake backend; the 1.8 table shape and
layouts) and `integration.game_backend_lockstep` (two peers driven through the table agree on every
tick; a peer that misses an order diverges).

## What ABI 1.9 adds, and why

Issue #35's API for a game. CyberGI could be tuned, given volumes, told what moves and asked what
lit a point only from C++; a Swift game could do none of it. 1.9 appends ten `gi_*` entries, all
reaching `cy::rendering::gi::IlluminationSystem` through `cy::abi::game::IlluminationBackend`
(`include/cy/abi/game/illumination.h`), implemented by `cy::game_backend::IlluminationAdapter` in
`src/game_backend/illumination/` — a module of its own, because it links CyberGI.

| Entries | Phases | Notes |
|---|---|---|
| `gi_get_settings`, `gi_set_settings` | N U | `CyGiSettings`: mode, global quality and tier, `CY_GI_HARDWARE_RAY_TRACING`, the budget. A quality or tier change is recorded on every live probe in place; the hardware switch keeps its structures. A short struct reads its budget as zero and is refused |
| `gi_volume_create`, `gi_volume_update`, `gi_volume_destroy` | N U | `CyGiVolumeDesc`: a box, priority, blend, weight, and the parameters `sets` names (`CY_GI_VOLUME_SETS_*`); a field whose bit is clear is ignored, never refused. A handle is a counter, never reused |
| `gi_object_set_class`, `gi_object_class` | N U | `CyGiClass`; `AUTOMATIC` gives the class back to mobility and size. An entity the host did not bind with `bind_object` is NOT_FOUND |
| `gi_emission_set` | N U | `CyGiEmission` for an entity, a material (`CY_NAME_HASH` of its name, registered with `add_material`) or both; the most specific rule wins and `AUTOMATIC` removes the pair's rule. Applied in place: a lamp put out darkens what it lit and nothing else of its cell |
| `gi_sample_irradiance` | N U | `CyGiIrradiance`: `indirect_diffuse` at the point, or with a null normal the six-direction mean a body receives (`CY_GI_SAMPLE_OMNIDIRECTIONAL`) |
| `gi_status` | N U | `CyGiStatus`: the tier, convergence, cost and allocation, volumes, objects, promoted lights and emitters of the last frame |

ILLUMINATION IS PRESENTATION: every entry refuses a fixed step, so the simulation never depends on
the light and a resimulated tick never changes it twice. A game that reacts to the light samples it
in its frame update and acts in the next fixed step, as it acts on a click. The enumerations are the
engine's value for value, asserted where both are named — the adapter.

Tests: `unit.abi` (`test_game_illumination.cpp`: the phase rule, UNAVAILABLE with no GI, every
enumerator and pointer check, `struct_size` both ways; `test_layout.cpp`: the 1.9 layouts; the 1.9
table shape), `integration.game_backend_illumination` (the adapter over the GI suites' room: settings,
volumes, classes, a lamp put out by entity and by material, the sample bit for bit the resolve's),
and `integration.swift_illumination` (a real Swift module doing all of it through CyberdyneKit).

## What ABI 1.10 adds, and why

Fog of war for a game. `cy::gameplay::fog::FogOfWar` keeps what each team sees as lockstep state;
a Swift game could not give a unit sight or ask what its player may be shown. 1.10 appends five
`fog_*` entries, reaching the grid through `cy::abi::game::FogBackend`
(`include/cy/abi/game/fog.h`), implemented by `cy::game_backend::FogAdapter` in
`src/game_backend/fog/` — a module of its own, because it links `cy::gameplay-fog`.

| Entries | Phases | Notes |
|---|---|---|
| `fog_set_vision` | N F | `CyFogVision`: the team (1 to 32; 0 gives no sight), the reveal radius as a `CyFixed`, `CY_FOG_LEAVES_GHOST`. Refused in a frame update: giving sight is simulation. A team past 32, a negative radius, an unknown flag or a nonzero `reserved` is INVALID_ARGUMENT; an entity the host does not place is NOT_FOUND |
| `fog_get_vision` | N F U | the vision an entity was given, NOT_FOUND for one never given |
| `fog_cell` | N F U | `CyFogCell` of the cell holding a `CyFixedVec2` (`y` is world Z) for a team; off the grid is UNEXPLORED |
| `fog_sight` | N F U | `CyFogSight` of an entity for a team: HIDDEN, GHOST (a structure, where last seen) or VISIBLE |
| `fog_status` | N F U | `CyFogStatus`: the grid's size, the units placed, the tick, visible cells, ghosts and the digest |

The adapter keeps its visions ordered by entity, so the grid sees one order whatever order a game
gave them in, and the digest is the state's. Positions are the host's to supply (`FogPlacer`),
in Q32.32 metres. Tests: `unit.abi` (`test_game_fog.cpp`: the phase rule, UNAVAILABLE with no fog,
every range check, `struct_size` both ways; `test_layout.cpp`: the 1.10 layouts; the 1.10 table
shape) and `integration.game_backend_fog` (the adapter through the table: visions, cells, sight,
ghosts, the phase rule, and the digest independent of the order visions were given in).

## What ABI 1.11 adds, and why

Lights a game makes for a moment. A muzzle flash, a spark or an explosion's fireball is a light
that lives a few frames; a Swift game could only light the world through authored entities. 1.11
appends five `light_*` entries over `cy::rendering::TransientLights`, a fixed pool with generational
handles, through `cy::abi::game::LightsBackend` (`include/cy/abi/game/lights.h`), implemented by
`cy::game_backend::LightsAdapter` in `src/game_backend/lights/` — a module of its own, because it
links `cy::rendering-lighting`.

| Entries | Phases | Notes |
|---|---|---|
| `light_spawn` | N U | `CyLightDesc`: the kind (`CY_LIGHT_POINT`, `SPOT`, `RECT`, `DISC`, `SPHERE`, `TUBE`), a `CyPose`, colour, intensity (candela, or nits for an area light), range, cone, `size[2]` in metres, lifetime in seconds (zero: until destroyed), `CyLightFade`, `CY_LIGHT_TWO_SIDED`, a layer mask. A full pool is OUT_OF_RANGE; a negative number, an unknown kind, fade or flag, or a nonzero `reserved` is INVALID_ARGUMENT |
| `light_update` | N U | a new description for a live light, keeping its age, lifetime and fade; NOT_FOUND for one that ended |
| `light_destroy` | N U | end it now; NOT_FOUND for one that ended |
| `light_alive` | N U | 1 while it lives, 0 after its lifetime or its destruction |
| `light_status` | N U | `CyLightStatus`: live, capacity, spawned, expired, refused |

Every entry is refused in a fixed update (PERMISSION_DENIED): a light is presentation, and a
resimulated tick would spawn its flash again. With no pool bound every entry is UNAVAILABLE. The
host owns the pool's clock: `LightsAdapter::advance` with the frame's delta, and
`LightsAdapter::append_to` the frame's lights. Tests: `unit.abi` (`test_game_lights.cpp`: the
phase rule, UNAVAILABLE with no pool, every range check, `struct_size` both ways; `test_layout.cpp`:
the 1.11 layouts; the 1.11 table shape) and `integration.game_backend_lights` (the adapter through
the table: spawn, move, fade, expiry, stale handles, a full pool).

## What ABI 1.12 adds, and why

Issue #91, stages 4 and 5: CyberUI's widget toolkit (`cy::ui-toolkit`) for a module. 1.6 gave a
game five element kinds set one write at a time; 1.12 appends sixteen `ui_*` entries that reach a
`cy::ui::Toolkit` the embedder attached to the same `UiBackend` — `cy::game_backend::UiAdapter`,
through non-pure virtuals cy/abi/game/ui.h appends, which answer UNAVAILABLE for a backend with no
toolkit. Every one is [N U], as 1.6's are.

| Entries | Notes |
|---|---|
| `ui_load_document`, `ui_load_stylesheet` | `CyUiDocumentDesc`: a `.cyui` document's text with its byte count, or — text null — a path the embedder reads through its VFS and reloads on a save. INVALID_ARGUMENT for a document with a mistake, naming its line, having made nothing. A sheet is `.cyss` over the built-in theme |
| `ui_find`, `ui_create_widget` | `CyUiWidgetDesc`: `CyUiWidgetKind` (`cy::ui::WidgetKind` value for value; `IMAGE` is a document's only), strings borrowed and copied, `maximum` zero read as one, `row_height` zero as the default, `CY_UI_WIDGET_CHECKED`/`DISABLED`, and the owner whose behaviours receive the events. `ui_find` with a null scope searches everything this module made |
| `ui_widget_set_text`, `ui_widget_text` | the text is copied NUL-terminated and cut at a code point; a null buffer asks the size |
| `ui_widget_set_value`, `ui_widget_value`, `ui_widget_set_selected`, `ui_widget_selected`, `ui_widget_set_items` | a toggle's or a checkbox's value is its state, on at 0.5; a selection on a widget with none is INVALID_ARGUMENT. No CHANGED event: the game set it |
| `ui_widget_set_enabled`, `ui_widget_set_classes`, `ui_widget_open` | a dialog opens modal and returns focus where it was when it closes |
| `ui_widget_animate` | `CyUiAnimation`: one of `CyUiAnimatedProperty` (paint only — no relayout), a `CyUiEasing`, finite non-negative times, `CY_UI_ANIMATION_STATE_FEEDBACK` to play under reduced motion |
| `ui_navigate` | a `CyUiAction` (`cy::ui::UiAction` value for value); `*out_consumed` says whether the interface took it |

`CyUiEventKind` gains CHANGED (`position[0]` the value, `button` the index), SUBMITTED, OPENED and
CLOSED, delivered through the same vtable `ui_event` as a click. A widget a module made, or a widget
under one, or a widget of a document it loaded, is the module's; the embedder's own widgets answer
NOT_FOUND. 1.6's `ui_destroy`, `ui_set_visibility`, `ui_element_rect`, `ui_focus` and
`ui_set_focus` take a module's widget as they take an element.

Tests: `unit.abi` (`test_game_toolkit.cpp`: the phase rule, UNAVAILABLE with no toolkit, every
pointer, `struct_size`, enumerator and float check, the code-point cut; `test_layout.cpp`: the 1.12
layouts; the 1.12 table shape) and `integration.game_backend_ui` (`test_ui_toolkit_backend.cpp`: a
real toolkit through the table — widgets, documents by text and by path with a reload, events to
their owners, navigation, animation by time, and the embedder's widgets out of reach).

## What ABI 1.13 adds, and why

`camera-system`'s "one camera, several views": a first-person camera's behaviours and the weapon view
drawn beside it, for a game written in Swift. Eight entries over `cy::abi::game::FirstPersonBackend`,
implemented by `cy::game_backend::FirstPersonAdapter` (`src/game_backend/first_person/`), which links
`cy::servers-camera` and `cy::rendering-viewmodel`. Every one is [N U]: the camera is presentation.
A camera is named by its rig's `CyCamera`; a null one is INVALID_ARGUMENT, one with no behaviours
NOT_FOUND.

| Entries | Notes |
|---|---|
| `first_person_configure` | `CyFirstPersonDesc`: the look's sensitivity and its multiplier with the sights up, the pitch limit, both lenses from the hip and with the sights up, the sights' half-life, the bob, the recoil spring and the view's share of it, `motion_reduction`, the weapon's offsets; `CY_FIRST_PERSON_INVERT_Y`. Every number checked against its range. A camera already configured keeps its state. OUT_OF_RANGE with every slot taken |
| `first_person_input` | `CyFirstPersonInput`: the device's deltas (no sensitivity — it is applied once, in the camera), the speed, `CY_FIRST_PERSON_AIMING` and `CY_FIRST_PERSON_AIRBORNE`. Inputs between two frames add their look; the host applies them in `FirstPersonAdapter::advance` |
| `first_person_kick`, `first_person_reset` | an impulse into the recoil spring; a cut |
| `first_person_state` | `CyFirstPersonState`: the control look, the recoil, the sights, both lenses now, the bob, the weapon in the eye's space, the view and weapon aims |
| `first_person_release` | the behaviours and the weapon view taken away |
| `viewmodel_configure`, `viewmodel_get` | `CyViewmodelDesc`: the layers (zero is off), the lens (`fov` zero follows the sights), the near and far planes, the depth fraction, and `CY_VIEWMODEL_IGNORE_SHADOWS` / `CAST_SHADOWS` / `CONTACT_SHADOWS` |

Tests: `unit.abi` (`test_game_first_person.cpp` against a fake backend: the phase rule, UNAVAILABLE,
every range and flag, `struct_size` both ways; `test_layout.cpp`: the 1.13 layouts; the 1.13 table
shape) and `integration.game_backend_first_person` (the real behaviours through the table). See
[the guide](../../docs/guides/first-person-weapon-view.md).

## What ABI 1.14 adds, and why

Issue #92: a character's foot placement and aim. A blend space needs nothing new — its axes are
program parameters a behaviour sets with `animation_set_float` — but an aim's target is a point in
the character's MODEL space, which a game does not have, and what the feet stood on is a frame's
answer. 1.14 appends two entries through non-pure virtuals `cy/abi/game/animation.h` appends, which
answer UNAVAILABLE for a backend written against 1.13.

| Entries | Phases | Notes |
|---|---|---|
| `animation_aim_at` | N F | a world point (`const float*`, three finite floats) taken into model space through the entity's placement as the scene last propagated it, written to the program's `<target>.x`, `.y`, `.z`. NOT_FOUND for no animator or a program without all three, having written none; INVALID_ARGUMENT for a non-finite point |
| `animation_foot_placement` | N U | `CyFootPlacement` (68 bytes): `CY_FOOT_PLACEMENT_SOLVED`, `_LEFT_GROUND`, `_RIGHT_GROUND`, `_LEFT_REACHED`, `_RIGHT_REACHED`; the hips' and each foot's offset along the character's up; each foot's ground point and normal in the world. `index` is the program's foot placement in graph order; NOT_FOUND past the last |

The ground itself is the host's: `AnimationSystem::set_ground_probe` with a
`cy::animation::PhysicsGroundProbe` or `TerrainGroundProbe` (`src/animation/ground/`). Tests:
`unit.abi` (`test_game_animation.cpp`: the phases, the refusals before the backend, `struct_size`
both ways, a 1.13 backend answering UNAVAILABLE; `test_layout.cpp`: the 1.14 layout; the 1.14 table
shape) and `integration.game_backend_animation` ('animation abi: an aim takes a world point into the
character, and feet report': a character two metres out and turned a quarter, on a step).

## What ABI 1.15 adds, and why

What a shot leaves behind (`add-first-person-demo`): a burst of particles where it left the muzzle
and where it landed, and a mark on what it struck. Up to 1.14 a Swift game could light the moment
(1.11) but could not play a VFX system or leave a decal; the only way was a component the host's
renderer read, which is the host deciding presentation from game data — the shape 1.3 replaced. Five
entries over two backends, each a module of its own: `cy::abi::game::EffectsBackend`, implemented
by `cy::game_backend::EffectsAdapter` (`src/game_backend/effects/`, over `cy::vfx::SimulationWorld`,
absent with `-D CY_VFX=OFF`), and `cy::abi::game::DecalsBackend`, implemented by
`cy::game_backend::DecalsAdapter` (`src/game_backend/decals/`, over `cy::rendering::DecalBudget`).
The host registers what a game may play by NAME, as it registers an audio cue.

| Entries | Phases | Notes |
|---|---|---|
| `effect_find` | N F U | the effect the host registered under a name (`EffectsAdapter::add_effect`, with the seconds one play spawns for); NOT_FOUND otherwise |
| `effect_play` | N U | `CyEffectPlay` (64 bytes): a world position, a scale, and up to eight floats overriding the effect's declared parameters in declaration order, four a parameter — a direction to spray along, a floor to bounce on. Fire-and-forget: the instance stops spawning after its registered seconds and releases itself when its last particle dies. INVALID_ARGUMENT for a count past eight, a scale that is not positive, a number that is not finite or a nonzero reserved word; OUT_OF_RANGE with the world full |
| `decal_find_material` | N F U | the decal material the host registered under a name (`DecalsAdapter::add_material`: its index in the frame's decal table, and whether it emits) |
| `decal_spawn` | N U | `CyDecalDesc` (88 bytes): the material, a world pose whose local +Z is the struck surface's normal (the box projects along −Z), half extents, importance, sort order, and the angle and distance fades (zeros are the engine's 60°, 20 m and 40 m). Into the budget the host sized: a full budget evicts the least worth keeping by age, importance and coverage, deterministically — the new mark included, which answers OK and CY_DECAL_NULL |
| `decal_status` | N U | `CyDecalStatus`: live, capacity, spawned and evicted |

Playing and spawning are refused in a fixed step because a resimulated tick would play its burst and
leave its mark again; resolving a name is not, so a fixed step may hold the handle a frame update
plays. Tests: `unit.abi` (`test_game_effects.cpp` and `test_game_decals.cpp` against fake backends:
the phase rule both ways, UNAVAILABLE, every range and reserved word, `struct_size` both ways;
`test_layout.cpp`: the 1.15 layouts; the 1.15 table shape), `integration.game_backend_effects` (a
real world: where and how large a play lands, a parameter overridden and the rest authored, a burst
released without a stop, a full world refusing) and `integration.game_backend_decals` (a real budget:
the box's axes from the pose, the fades' defaults, the time a mark is stamped with, eviction).
samples/15-first-person plays both from Swift; [the guide](../../docs/guides/first-person-demo.md).

## What ABI 1.16 adds, and why

Combat in the lockstep path (`add-rts-combat-and-minimap`). Up to 1.15 the lockstep session (1.8)
only moved units: a Swift RTS had no deterministic way to deal damage, fire a projectile, kill a
unit or knock a building down, and nothing that would put a battle in the session's hash for a
follower peer — or another architecture — to agree with. Six entries over the same
`cy::abi::game::LockstepBackend`, implemented by `cy::game_backend::LockstepAdapter`
(`src/game_backend/lockstep/`, the battle itself in `lockstep_combat.h`), and two order kinds. The
backend's six new members have defaults that answer UNSUPPORTED, so a 1.8 backend still compiles and
says what it lacks.

| Entries | Phases | Notes |
|---|---|---|
| `lockstep_arm` | N | `CyLockstepCombatDesc` (64 bytes): team, health, armour, a melee or ranged weapon, its damage, cooldown in ticks, reach and sight (gaps between footprints, raw `CyFixed`), a ranged weapon's projectile speed and splash. Before the first tick: PERMISSION_DENIED after it; NOT_FOUND for a unit never enlisted; INVALID_ARGUMENT for no health, damage or cooldown, a negative reach, an unknown weapon, a ranged weapon with no speed or a nonzero reserved word |
| `lockstep_fortify` | N | `CyLockstepStructureDesc` (48 bytes): a building's team, position, footprint radius, health and armour — a static target, and an obstacle the mover pushes units out of. Its index is its identity |
| `lockstep_combatant` | N F U | `CyLockstepCombatant` (48 bytes): flags (armed, alive, engaged, chasing), health, armour, cooldown, kills, stance, target |
| `lockstep_structure` | N F U | `CyLockstepStructure` (48 bytes): health and the rest of its spec |
| `lockstep_events` | N F U | `CyLockstepEvent` (80 bytes, in arrays): strike, launch, impact, damage, death, destroyed — numbered from zero in the order the session made them; from a caller's cursor, oldest first, out of a bounded history (`LockstepAdapter::kEventHistory`, 4096) the adapter keeps after every tick. A null buffer with zero capacity asks for the count |
| `lockstep_projectiles` | N F U | `CyLockstepProjectile` (80 bytes, in arrays): what is in flight, its origin, position and aim |
| `CY_LOCKSTEP_ORDER_ATTACK_MOVE`, `CY_LOCKSTEP_ORDER_ATTACK` | F U (`lockstep_order`) | go to a point fighting what comes within sight; go for the enemy standing nearest a point (an attack-move when none stands within 3 m of it) — the same payload as a move, so an attack names a point, as a click does |

The battle is decided by the session in integers and `Fixed`, and folded into the state and world
hashes whenever anything is armed — a session nothing is armed in hashes as before, which
`determinism.cross_leg`'s company digest holds on every leg. What a game draws is READ: events are
presentation's input, never fed back. Tests: `unit.abi` (`test_game_lockstep_combat.cpp` against a
fake backend: arming and fortifying configuration-only, the argument checks, `struct_size` both
ways, the lists' sizing pattern, UNSUPPORTED and UNAVAILABLE; `test_layout.cpp`: the 1.16 layouts;
the 1.16 table shape), `integration.game_backend_lockstep` (a real session: every number of a duel,
a flight, a homing shot, a splash, a building, the two orders, two peers, the history outrun) and
`determinism.cross_leg` (`detmath-battle-digest`). samples/13-rts-api's `--battle` fights one from
Swift; [the guide](../../docs/guides/rts-combat.md).

## What ABI 1.17 adds, and why

What a game's menus need beyond the 1.12 toolkit: a settings screen that rebinds an action, changes
the display and keeps the player's choices. Thirteen entries, every one [N U] — menus, display and
files are not the simulation's. Each reaches a backend the embedder binds and answers UNAVAILABLE
without one, or with a backend written against 1.16 (the input and interface backends gain
non-pure virtuals with that default).

| Entries | Behind them | Notes |
|---|---|---|
| `input_rebind_begin`, `input_rebind_poll`, `input_rebind_cancel` | the 1.3 `InputBackend`, implemented by `cy::game_backend::InputAdapter` over `cy::input::RebindOperation` | the ENGINE listens for the next control on `CyInputScheme` and settles a conflict by `CyInputConflict`; `CyInputRebind` says where it is (`CY_INPUT_REBIND_*`) |
| `input_binding`, `input_profile_save`, `input_profile_load`, `input_profile_reset` | as above | the control in effect, and the player's overrides as text, over the authored bindings, which stay immutable. Sized reads: a null buffer asks the size |
| `video_get_settings`, `video_set_settings`, `video_modes` | `cy::abi::game::VideoBackend` (`include/cy/abi/game/menus.h`), implemented by `cy::game_backend::VideoSettingsAdapter` | `CyVideoSettings`: resolution, `CyVideoQuality`, `CyVideoUpscale`, `CY_VIDEO_FULLSCREEN`, `CY_VIDEO_VSYNC`. NOT_FOUND for a resolution `video_modes` does not list |
| `user_data_write`, `user_data_read` | `cy::abi::game::UserDataBackend`, implemented by `cy::game_backend::UserDataDirectory` | one plain file name, written whole and atomically; a sized read |
| `ui_widget_set_tooltip` | the 1.6 `UiBackend`, through the toolkit | null or empty removes it |

Tests: `unit.abi` (`test_game_menus.cpp` against fake backends: the phase rule, UNAVAILABLE with no
backend or a 1.16 one, every range and sized read; `test_layout.cpp`: the 1.17 layouts; the 1.17
table shape) and `integration.game_backend_menu` (rebinding through a real input server, the
profile, the display settings and the player's files). `samples/16-menus` drives all of it from
Swift; [the UI guide](../../docs/guides/ui.md) has the walkthrough.

## What ABI 1.18 adds, and why

Streamed music and ambience (`add-audio-streaming-import`, issue #87). Up to 1.17 a Swift game could
play cues — short sounds decoded in memory — and set bus volumes, and could not play a music track at
all: there was no decoder, no streaming and no verb for it. Six entries over the same
`cy::abi::game::AudioBackend`, whose six new members default to UNAVAILABLE so a 1.3 backend still
compiles and says what it lacks; `cy::game_backend::AudioAdapter` answers them over a bound
`cy::audio::StreamPlayer` (`bind_streams`, `add_track`).

| Entries | Phases | Notes |
|---|---|---|
| `audio_find_track` | N F U | a track the host registered by name; NOT_FOUND. `CyAudioTrack` is its place in the adapter's table plus one |
| `audio_stream_play` | N F U | `CyAudioStreamPlay` (48 bytes): track, bus (zero: Master), `crossfade_from` (a playing stream to fade out over the same length), volume (zero: as authored), fade, start in seconds; `CY_AUDIO_STREAM_RAW_LEVEL` ignores the importer's loudness gain. `CyAudioStream` is the player's `StreamId`, never reused. A null stream during a resimulated tick |
| `audio_stream_stop` | N F U | fade out and end; idempotent |
| `audio_stream_seek` | N F U | flush, refill from the new position, ramp in; NOT_FOUND for an ended stream, OUT_OF_RANGE past the end |
| `audio_stream_set_volume` | N F U | a linear ramp of the stream's gain |
| `audio_stream_state` | N F U | `CyAudioStreamState` (32 bytes): playing and looping flags, position, one pass's length, gain, underruns; NOT_FOUND once ended |

Like every audio entry, the writes answer OK and do nothing while the tick is a resimulation, and a
stream handle is not simulation state. Bus volumes stay 1.3's `audio_set_bus_volume`. Tests:
`unit.abi` (`test_game_audio_streams.cpp`: the argument checks, `struct_size` both ways, the
resimulation drop, a pre-1.18 backend's UNAVAILABLE; `test_layout.cpp`: the 1.18 layouts; the table
shape), `integration.game_backend_audio_streams` (a real player: play, crossfade, seek, volume, state,
stop). samples/14-third-person streams its wind from Swift;
[the guide](../../docs/guides/audio-streaming.md).

## What ABI 1.19 adds, and why

Online play (`add-online-play-prediction`, issue #82). Up to 1.18 a Swift game had no way to host,
join or play a session: CyberNet's transport, replication and hosts were C++ only, and nothing
predicted, interpolated or rewound. Thirteen entries over `cy::abi::game::NetworkBackend`
(`include/cy/abi/game/network.h`), which `cy::game_backend::NetplayAdapter`
(src/game_backend/netplay/) answers over a `cy::netplay::NetplaySession`.

| Entries | Phases | Notes |
|---|---|---|
| `net_launch` | N F U | `CyNetLaunch` (112 bytes): what the embedder was started to do — host on a port, join an address with a key, or neither |
| `net_replicate` | N | fields of a component the module registered, by name, each to `CY_NET_TO_EVERYONE`, `_OWNER` or `_OTHERS`; before hosting or joining (PERMISSION_DENIED after); an entity field is INVALID_ARGUMENT |
| `net_host`, `net_join`, `net_leave` | N | `CyNetSessionDesc` (104 bytes): the local avatar, the players, the capsule, the layers, the interpolation delay, the rewind window, the spawns, the port, the address and key; zero is every default |
| `net_status`, `net_players` | N F U | `CyNetStatus` (120 bytes): role, phase, local player, round trip, refusal, counters, the host's key; `CyNetPlayerInfo` (48 bytes): each player where this end draws it |
| `net_submit` | F | `CyNetInput` (64 bytes): the walk, the jump, the crouch's height, the aim, eight buttons; the engine moves the local character with it |
| `net_input` | F | the server: what it applied for a player at its last tick; NOT_FOUND when nothing was |
| `net_hitscan` | F | `CyNetShot` → `CyNetHit` (56 bytes): along the shooter's last aim, lag compensated on the server, at the client's own view on a client (its own player only: PERMISSION_DENIED otherwise) |
| `net_send`, `net_events` | N F U | `CyNetEvent` (64 bytes): a type and eight numbers, reliable and in order, numbered as received |
| `net_control` | F | the server: `CY_NET_CONTROL_TELEPORT` and `CY_NET_CONTROL_INACTIVE` |

The three writes answer OK and do nothing while the tick is a resimulation. Tests: `unit.abi`
(`test_game_network.cpp`: phases, argument checks, `struct_size` both ways, the resimulation drop,
UNAVAILABLE unbound; `test_layout.cpp`: the 1.19 layouts; the table shape),
`integration.game_backend_netplay` (`test_netplay_backend.cpp`: two ends through the table, and a
refusal for another capsule); [the guide](../../docs/guides/online-play.md).

## What ABI 1.20 adds, and why

Online lockstep (`add-online-rts-lockstep`, issue #82). A lockstep game sends orders, not state,
and up to 1.19 a Swift game had no way to know it was playing online, whose army was its own, or
that the match had paused or diverged. Eight entries over `cy::abi::game::NetMatchBackend`,
answered by `cy::game_backend::OnlineLockstep` (`src/game_backend/net_lockstep/`) over a
`cy::net::LockstepMatch`. With a match bound, 1.8's `lockstep_order` is routed to the match
(`LockstepAdapter::set_order_sink`): the order runs a turn delay later on every peer, and an order
for another slot's unit is refused PERMISSION_DENIED.

| Entries | Phases | Notes |
|---|---|---|
| `net_match_status` | N F U | `CyNetMatchStatus` (96 bytes): role, phase, end, flags (desync, narrowed, can start), local slot and team, slot count, the turn delay, the round trip, who paused, the tick rate, the tick and the frontier, the seed, bytes in and out, a command's mean and worst wait. UNAVAILABLE offline |
| `net_match_slot` | N F U | `CyNetMatchSlot` (44 bytes): kind, team, flags (ready, connected, dropped, played by the host, local), round trip, name; OUT_OF_RANGE past the slots |
| `net_match_set_ready`, `net_match_start`, `net_match_pause`, `net_match_leave` | N U | a person's requests; start is the host's (PERMISSION_DENIED on a client), UNAVAILABLE until every seat is ready |
| `net_match_desync` | N F U | `CyNetDesyncReport` (136 bytes): the tick, the diverged slot and the one it was compared with, entity, component and field with their names, both hashes and both values, the probes; NOT_FOUND while the peers agree |
| `net_match_unit_owner` | N F U | the slot that may order a lockstep unit; `CY_NET_NO_SLOT` for an unarmed one |

Tests: `unit.abi` (`test_game_net_match.cpp`: UNAVAILABLE offline, the phase rule, `struct_size`
both ways, every entry's routing; `test_layout.cpp`: the 1.20 layouts; the table shape),
`integration.game_backend_net_lockstep` (the real backend over a running match). samples/13-rts-api
plays online through it; [the guide](../../docs/guides/online-rts.md).

## What ABI 1.21 adds, and why

Collision callbacks (`close-m11e-input-camera-physics`). `physics` asks that a system reading the
collision channel and a behaviour receiving `onCollisionEnter` see one contact identically in one
tick. The physics bridge sends each step's `ContactEvent`s into the world's collision channel
(`cy/ecs/events.h`, `kCollisionChannelName`); `cy::game_backend::CollisionDispatch`, a
Simulation-stage system that declares a read of that channel, hands the same records to
`BehaviourRuntime::collision`, once per entity.

| Addition | Notes |
|---|---|
| `CyCollisionEvent` (64 bytes) | phase, `entity` (the receiver), `other`, trigger flag, point count, the first point, the normal from `other` towards `entity`, the pair's impulse |
| `CyCollisionPhase` | ENTER, STAY, EXIT |
| `CyBehaviourVTable.collision` | appended after `ui_event`; called in CY_PHASE_FIXED_UPDATE; null for a module compiled before 1.21 |

No interface entry is added: the record arrives through the vtable. Tests: `unit.abi`
(`test_game_collision.cpp`: delivery to the entity's instances in the fixed phase, the pre-1.21
vtable; `test_layout.cpp`: the 1.21 layout), `integration.game_backend_collisions` (a system and two
behaviours over the real bridge), and `CyberdyneKitTests.CollisionTests`.

## What ABI 1.22 adds, and why

Exported properties and the shipping build (`complete-swift-scripting`). `swift-scripting` asks that
the editor list a behaviour's `@Export` properties with their types and constraints, that a
per-instance override save with the scene and load back, and that a shipping build register its
behaviours at startup with no library loaded.

| Addition | Notes |
|---|---|
| `CyExportDesc` (40 bytes) | name, the `CyVarType` the property crosses as, flags, range min and max |
| `CyExportFlags` | `CY_EXPORT_RANGE`: the range fields are meaningful |
| `CyBehaviourVTable.export_count`, `exports` | appended after `collision`; the array is COPIED by `register_behaviour`, so a module may build it for the call only, but each `name` must outlive the registration, as the type's own name does. Validated: a name, a known type, `min <= max`, and both entries below when there is any export |
| `CyBehaviourVTable.get_export`, `set_export` | read or write export `index` of one instance. A string read is owned by the caller (`var_release`) |
| `behaviour_export_count`, `behaviour_export` | the interface entries an embedding editor reads the descriptions through; `behaviour_export` copies by the caller's `struct_size` prefix |

`BehaviourRuntime::exports`, `get_export` and `set_export` address an export BY NAME through the
generation that created the instance. `set_export` converts first — any integer width to the
declared integer, f32 and f64 to each other, nothing else — and checks the declared range BEFORE the
module is called, so an out-of-range override is refused by the engine whatever the module does.
The hosted editor applies a `ScriptBehaviour`'s authored overrides this way at Play
(`samples/05b-editor-window/runtime/script_runtime.cpp`), replacing a hand-built state blob that had
no range check.

`BehaviourRuntime::load_static(manifest, entry, shutdown)` is the shipping configuration: the
module is linked into the executable and brought up from its entry function with no library
opened; `reload` refuses it (`PermissionDenied`). `cy_swift_module.py --static-archive` builds a
Swift game as `libCyGame.a` plus `libCyGame.link`, the response file that carries the rest of the
link (the entry symbols as undefined, `swiftrt.o` on Linux, the runtime directories and the
libraries the objects autolink).

Tests: `unit.abi` (layout, table order), `unit.abi_static` (a C module linked statically: listing,
conversion, range refusal, the copy at registration, the pre-1.22 vtable), `integration.swift_static`
(the Swift fixture as a static archive in a C++ executable), `integration.editor_window_behaviour_exports`
(the inspector's listing and an override through a world save and load into Play), and
`CyberdyneKitTests.ExportDescriptionTests`.

## What ABI 1.23 adds, and why

One order for a group of agents (`order-an-army-in-an-authored-game`). `nav_agent_move_to` searches a path for each
agent it is given one at a time, which is not how an army is moved.

| Addition | Notes |
|---|---|
| `nav_group_move_to` | the agents, how many, the target and the spacing. `CY_PHASE_FIXED_UPDATE` only. All or none: an entity that is not an agent refuses the order before anybody is sent |

Tests: `unit.abi` (the phase, the refusals, the table's order), `integration.game_backend_navigation` (two hundred
agents round a wall on one field), and `CyberdyneKitTests.NavigationTests`.

## What ABI 1.24 adds, and why

A project's world holds no prefab assets, so a game played from one had nothing to give `spawn_instantiate`
(`gather-and-build-in-an-authored-game`).

| Addition | Notes |
|---|---|
| `spawn_prefab_of` | the prefab an authored node is, for the `spawn_*` entries of 1.3 to make more of. A lookup, so callable in every phase. `SpawnBackend::prefab_of` has a default that answers UNAVAILABLE, so a host with only named prefabs is unchanged |
| `CY_NAV_PRIORITY_UNYIELDING` | a `CyNavAgentParams::priority` for one that steers round nobody. A worker with a load was stopped by the first army that stood across its way: avoidance finds no gap, and the mesh does not know of who stands |

Tests: `unit.abi` (the phases, the refusals, the table's order), `integration.authored_play` (what a copy is),
`integration.game_backend_navigation` (one that yields to nobody), and `CyberdyneKitTests`' `SpawnTests` and
`NavigationTests`.

## What ABI 1.25 adds, and why

Combat was the lockstep session's (1.16): fixed point, everybody enlisted before the first tick. A game made in the
editor walks on agents, trains units and puts buildings up while it runs, and had none
(`fight-in-an-authored-game`).

| Addition | Notes |
|---|---|
| `combat_arm` | an entity's side, health, armour, damage, cooldown, range and sight; for a structure, half its footprint. With no phase set or in `CY_PHASE_FIXED_UPDATE`. Again for one that is armed: new numbers, and it keeps the harm it has taken. A unit is a `nav_agent` first |
| `combat_order` | move, attack-move, attack, stop or hold, for a group. `CY_PHASE_FIXED_UPDATE` only. All or none, as `nav_group_move_to`; the dead are passed over |
| `combat_state` | health, stance, target, cooldown, kills, and flags for alive, engaged, chasing and struck. Every phase |

Tests: `unit.abi` (the phases, the refusals, the layouts, the table's order), `integration.game_backend_combat` (what
the numbers and orders mean), and `CyberdyneKitTests.CombatTests`.

## What ABI 1.26 adds, and why

A battle was fought and not seen: a shot landed in the tick it was shot in, nobody's health could be read off the
picture, and the fog of war of 1.10 was a host's to draw (`fight-in-an-authored-game`).

| Addition | Notes |
|---|---|
| `CyCombatSpec` | grows by `height` and four fields of what it shoots: speed, arc, where it leaves from, and the entity it looks like. A module of 1.25 passes the shorter struct, and its hits land at once |
| `combat_set_health` | what a building gains as it goes up, or a healer gives. With no phase set or in `CY_PHASE_FIXED_UPDATE`. Not zero, and nothing to the dead |
| `combat_show_side` | bars over a side's hurt and highlighted, in a colour. Every phase |
| `fog_show` | whose sight the picture is. Every phase; it changes nothing simulated |

An `ATTACK` whose target falls is now an `ATTACK_MOVE` to where it fell, for all who were given it.

Tests: `unit.abi` (the phases, the refusals, the shorter struct, the table's order), `integration.game_backend_combat`
(when an arrow lands), `integration.play_navigation` (who is in the picture), and `CyberdyneKitTests`' `CombatTests` and
`FogOfWarTests`.

## What ABI 1.27 adds, and why

A match that was over could not be played again: a game could only have put every node, body and agent back itself,
and the second match would have begun from another state than the first (`play-against-an-opponent`).

| Addition | Notes |
|---|---|
| `play_request` | `CY_PLAY_REQUEST_RESTART`: the host starts the world over where the next fixed step would begin. `CY_PLAY_REQUEST_QUIT`: the packaged game ends once the frame is shown. Every phase; asking twice is asking once, and ending wins. UNAVAILABLE where the host does not do it, as ending is in the editor's Play |

What the module keeps in statics is left as it is, since the module stays loaded; every start loads the image again and
keeps the last one, as a reload does. Tests: `unit.abi` (the phases, the refusals, the table's order),
`integration.authored_play` (ten worlds in a row, each the first one tick for tick), `CyberdyneKitTests.PlayTests`, and
`smoke.rts_match` (the packaged game and the editor's Play).

## What ABI 1.28 adds, and why

A match that takes twenty minutes could not be left and gone on with. A game sees its own members, and not the ways its
agents follow, the blows about to land or the fog (`menu-and-saves`).

| Addition | Notes |
|---|---|
| `play_state_save` | The simulation between two steps as bytes: nodes, what `spawn` made, exports, navigation, combat, fog. In the frame only. UNAVAILABLE in a world with characters or bodies that the solver moves, and where what was made cannot be made again: see below. A null buffer asks for the size |
| `play_state_restore` | In the first step of the same world. Everybody is there again under their old entities, the game puts its own members back in the next step, and the step after is the one after the saved. A state that is refused changes nothing |

| `CY_TIME_CLOSING` | A flag of `CyTime`: the player closes the window and this is the last frame, in which a game can still save |

A restore makes and destroys again whatever `spawn` did in the play, in the same order, so that each entity has its number. That
log is written in every play and holds 65,536 entries, 4 MB, which take about 80 ms to make again; a play in which more is made is
not saved from there on. Nor is one in which a behaviour made during play spawned others in its `ready`, which the restored
world would call again, or in which the module made entities by itself.

What the module keeps in members is not in it: the game writes that beside it. The format has a version and no
migration. Tests: `unit.abi`, `integration.authored_play`, `integration.play_navigation`, and `smoke.rts_saves`, which
compares a match gone on with to the one that was never left.

`user_data_write` also returns before the disk has flushed the file. The old file stays until the new one is whole, and
a flush that fails later is logged.

## Reload while the runtime is live

`include/cy/abi/live_reload.h`, M5's task 1.1. `module.h` has the reload *sequence* and M4 proved
it; nothing performed it against a runtime that had not stopped. `LiveReload` is the three things
that were missing — noticing a new generation on disk, deciding that a frame boundary is one
(`apply_at_frame_boundary` refuses while the world is iterating), and remembering what happened —
and `integration.abi_live_reload` is a tick loop that never stops while the image under it changes.

## The compatibility gate

```
just quality-abi              # the header against abi_baseline.json
just quality-abi --selftest   # prove the gate still refuses a reorder, a removal and a break
just quality-abi --update     # accept the current header as the new baseline
```

`native-abi` requires the description to be diffed in CI and any non-append to fail. design.md §1
fixes *when*: **with the first exported symbol, not the first consumer** — the obligation starts the
moment anything links the table, and by M5 that is the editor.

Registered as `integration.abi_baseline` (the header matches the baseline) and `integration.abi_gate`
(the gate still fails when it should), so `just test-all` runs both.

### Adding an entry

1. Append it below the marker comment at the end of `CyInterface`. **Never above it, never
   between.**
2. Increment `CY_ABI_MINOR`.
3. Add the thunk at the corresponding position in `src/interface.cpp`.
4. `just quality-abi --update`, and commit the baseline with the change.

Anything else — a reorder, a removal, a changed signature, an inserted struct member, a changed enum
value — is refused, naming the entry and printing the approval stanza that would record the break.
The whole three-way demonstration (reorder stops, removal stops, append passes) is
`tools/abi/selftest.py`, run over the live header rather than over a copied fixture.

## Layout is computed, and then checked

`tools/abi/abi_describe.py` derives every struct's size and offsets from the declarations, under the
layout model the C ABI fixes. It does not compile anything: a description produced by compiling
would be a description of one toolchain on one machine, and the baseline is diffed across the whole
matrix.

That is a claim, so `tests/test_layout.cpp` asserts the compiler's `sizeof` and `offsetof` against
exactly those numbers. If the model is ever wrong on a platform, that test fails there rather than
the overlays being generated against a struct that does not exist.

## Hot reload: the image is retired, not unloaded

The reload sequence is in `include/cy/abi/module.h`, and it does everything that can fail before
anything that cannot be undone:

```
open the new image → serialize every instance through its own vtable → open the next generation and
run the new entry point → check every live type and schema → (point of no return) destroy and shut
down → recreate and restore by name
```

**There is no `dlclose`.** M4's spike measured that unloading a Swift image is unsafe whenever the
Swift runtime outlives the module — the foreign-type-metadata cache and the protocol-conformance
section list both keep pointers into the unloaded image, and the next image is mapped over the same
addresses. The amendment to `native-abi`'s "Hot reload" requirement carries the measurements.

The cost is stated rather than hidden: **58-85 kB of address space per reload, never reclaimed**, and
0.1-0.6 ms per reload, flat across 40 generations. A thousand reloads is under 90 MB. The mitigation,
if it is ever needed, is a process restart.

Every instance carries the generation that created it and is called through **that** generation's
vtable. Version-2 code run against a version-1 object reported `health = 17` and `mana = 3.5e18` with
no trap and no diagnostic; that is the failure this rule exists for.

## Not behind an option

`src/abi/` is compiled in every build and every profile. M3's gate found the shape of the mistake to
avoid: `CY_RENDERER_VULKAN` defaulted off, so the real backend was the one nothing tested. A table
that exists only in some configurations is a table whose gate runs only in some configurations.
