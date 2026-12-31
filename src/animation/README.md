# `src/animation/` — CyberAnimation

The animation runtime: skeletons and bone level of detail, clips and their codec, the runtime of the
compiled pose program, root motion, the constraint framework, retargeting, the GPU pose world and
pose sharing. M8.b section 5, `animation-and-skinning` → **Working**.

## The one sentence that decides where everything lives

**The compiler is not here.** `animation-and-skinning` asks for *"graph → typed IR → optimisation →
compact program"*, and that is M8.b task 2.4's `cy/graph/lower_pose.h` — the animation IR with poses
as values, a lazily-evaluated state machine and pose dependency analysis. This module holds the
**runtime that program drives** and the **assets it names**, which is the split the specification
draws itself: *"Compilation SHALL occur at cook time; the runtime SHALL contain no graph compiler."*
Nothing under `src/animation/` parses or lowers a graph.

```
   an authored graph                     cy::graph::pose::compile_pose      (cook time)
        │
        ▼
   PoseProgram ── instructions, states, transitions, masks, clip table
        │
        │  cy::animation::AnimationRig::bind(skeleton, program, clips)
        ▼
   advance(rig, instance, dt, events)     THE DETERMINISTIC HALF
        │                                 clip clocks, the state machine, ROOT MOTION, events
        ▼
   evaluate(rig, instance, bone_lod, scratch, out_local, stats)
        │                                 poses blended, layers masked, IK solved
        ▼
   publish_pose(skeleton, local, lod, world, handle, …)
        │                                 local → model → skinning matrices → the pose world
        ▼
   PoseWorld ── current and previous matrices, a dirty range for the renderer to transfer
                                          → cy::render::geometry::SkinningDescriptor
```

## What each header is

| Header | What it owns |
|---|---|
| `skeleton.h` | The deformation hierarchy: joints ordered parent-before-child, bind poses, bone LOD levels as nested joint masks, per-joint bounds, the humanoid profile, and the one-pass local → model → skinning-matrix path |
| `clip.h` | The clip asset and its codec: tracks, quantised keys with per-track ranges, curve fitting to a tolerance **in millimetres and degrees**, constant collapsing, a per-track cursor, markers, events and the root motion track. Property tracks bind by `TypeId`/`FieldId`, so a rename does not break a clip |
| `evaluate.h` | The runtime: `AnimationRig` (skeleton + program + clips), `AnimationInstance` (the small state block), `PoseScratch` (caller-owned pose buffers), `advance()`, `evaluate()`, `request_state()` (a host's crossfade to any state, its entered clips started at zero) and `AnimationBatch` |
| `lod.h` | Animation LOD tiers, the policy that chooses one **from simulation state alone**, hysteresis, and the pose cache pose sharing runs through |
| `ik.h` | The constraint framework: declared reads and writes, conflict detection at setup, two-bone IK, look-at and aim chains, each weighted |
| `foot_placement.h` | Foot placement (issue #92): the `GroundProbe` a host answers, `solve_foot_placement` — legs to the ground, hips lowered, feet turned to the surface, smoothed over simulation time — and `PlaneGround` |
| `retarget.h` | Retargeting by semantic chains, at runtime and as an offline bake |
| `retarget_build.h` | Where a profile's joint pairs come from: the chain each standard humanoid joint belongs to, a measurement of how much two rigs have in common, and the two correspondences — joint for joint over two exports of one rig, or the twenty-two standard joints between two rigs that share only a body plan |
| `pose_world.h` | The **GPU pose world**: current and previous bone matrices per instance, add and remove without a rebuild, derived velocities, the upload range, and `staging` / `commit` — `publish` in two halves, so workers fill different instances concurrently |

Two modules sit beside the runtime, in subdirectories, because each depends on something the
runtime may not:

| Module | Header | What it owns |
|---|---|---|
| `assets/` → `cy::animation-assets` | `cooked.h` | The cooked records the runtime loads: the importer's skeleton and clip records read and written byte for byte without the importer, and the cooked pose program, rebuilt by `graph::pose::assemble_pose_program` with no compiler linked. Issue #76 |
| | `library.h` | `AnimationLibrary`: skeletons, clips and programs loaded by asset id through `cy::core-assets`, rigs bound by name with refusals that name what is missing, and in-place hot reload of clips |
| `ground/` → `cy::animation-ground` | `ground_probes.h` | The two grounds a host hands foot placement: `PhysicsGroundProbe` (a physics world's raycasts, the character's own bodies and triggers skipped) and `TerrainGroundProbe` (a terrain query). Issue #92 |
| `system/` → `cy::animation-system` | `animation_system.h` | The `Animator` component and `AnimationSystem`: one batch per rig, the deterministic half once per simulation tick in `Stage::PostSimulation`, the pose half in `Stage::Animation` across job workers, level of detail and root-motion routing applied per instance; and the requests a game makes — `play`, `stop`, one-tick triggers, `status` and a joint's model matrix (issue #76 stage 4). A pose can be put off (`defer`), is worked out when somebody asks for it (`settle`), and can be worked out for a moment ahead (`foresee`), which is what a picture draws distant characters from (`cy/game_backend/distant_poses.h`). It names the ECS and the scene, which is why it is not in the runtime |

Who reads the pose world on the device is the renderer's: `cy::rendering::skinning::SkinnedScene`
uploads its dirty range into one pose buffer and skins every instance in one pass, and the engine's
forward frame draws the result (`src/rendering/skinning/README.md`, issue #76 stage 3). Who drives it
from a game is the ABI's: ABI 1.7's `animation_*` entries reach `AnimationSystem` through
`cy::game_backend::AnimationAdapter` (`src/game_backend/animation/`, stage 4), and CyberdyneKit's
`Animator` is their Swift face.

## Six decisions worth knowing before changing anything here

### 1. Root motion is computed in `advance()`, and that is the determinism contract

`animation-and-skinning` — *"Root motion SHALL be computed on a deterministic CPU path from clips'
root tracks with blend weights composed on the CPU, regardless of where the rest of the pose is
evaluated and regardless of the instance's animation LOD tier."*

`evaluate()` is the part a tier may skip, a pose cache may satisfy and a GPU may one day perform.
`advance()` is the part that may not. So root motion is integrated in `advance()` from the clips'
root tracks over the whole interval, weighted by the same blend weights the pose tree uses. An
instance at `Baked` tier — whose pose is never evaluated at all — travels exactly as far as one at
`Full`, and `test_evaluate.cpp` asserts it in both directions, along with 60 Hz against 10 Hz.

### 2. The runtime evaluator is this module's, not `cy::graph`'s

`cy::graph::pose::evaluate()` exists and is correct for what it is, and the frame does not call it,
for two reasons that are properties of where it lives:

* `cy::graph` depends on `cy::core-base`, `-memory` and `-values` and **not** on `cy::core-math`. Its
  pose value is eight floats per joint blended componentwise, so it cannot slerp — and a rotation
  blended componentwise is not a rotation.
* it allocates a scratch array per call. At *"50,000 characters visible"* a heap allocation per
  instance per frame is the cost.

The evaluator here walks the same program, honours the same `PoseInstruction::required` masks, is
lazy in the same way, works over `Transform`, and takes one caller-owned `PoseScratch` reused across
a whole batch.

### 3. Laziness is measured, not intended

Three counters in `EvaluationStats` are what the specification's *"they SHALL NOT be sampled"* turns
into: `clips_sampled`, `joints_sampled` and `instructions_skipped`. A state nobody is in is never
walked; a layer at zero weight does not sample its clip; a masked layer samples only the joints its
mask retains; and a bone LOD level that drops the head and the fingers drops them from the sample
count too. `SampleStats::tracks_skipped` says the same thing one level down, inside `Clip::sample`.

### 4. The GPU pose world is the seam M6 declared and refused

`src/servers/render/geometry/skinning.h` declared `PoseSource::GpuPoseWorld` at M6 and had
`SkinningDescriptor::validate()` **refuse** it naming M8, so that a second pose upload path could not
accumulate consumers before the shared world existed. `pose_world.h` is that world. The refusal is
gone; what `validate()` still refuses is a descriptor that cannot mean anything — a `Baked` instance
claiming a place in the world it has no skeleton in, and a per-skin upload carrying an offset that
belongs to the shared world. `test_pose_world.cpp` builds a descriptor from an offset the world
actually issued and validates it, so the join is asserted from both sides.

### 5. A retarget profile's pairs are derived, and a profile that maps nothing is refused

`retarget.h` deliberately holds nothing but joint INDICES, because *"WHEN two skeletons use entirely
different naming conventions THEN the retarget profile SHALL map them by chain semantics with no
name matching"* is a property of that type. Until M8.d nothing authored the pairs, so the only
callers were tests with them written out by hand. `retarget_build.h` is the authoring half, and it
compares no name either — not out of purism, but because the same rig comes back as `mixamorig:Hips`
from one export and `mixamorig1:Hips` from the next, so name equality is the one signal that fails
on two exports of ONE rig. Shape and rest pose do not, and `compare_rigs()` measures both.

Measured on the four Mixamo exports this was written for — one file with the mesh and the skin,
three with an animation each — all four rigs are the same hierarchy, so the correspondence is joint
for joint over all sixty-five joints and nothing is left at rest. Their REST POSES are not the same:
they disagree by up to 6.4 mm and 29.9°, the worst of it at a finger. That difference is what the
reconciliation absorbs, and it is not academic — the same clip bound straight to the character
instead of retargeted puts a joint up to 0.15 m away from where the retarget puts it. Those files are
16.7 MB and live outside the repository, so that measurement is not a committed test; the cases here
build their rigs in code.

The refusal matters as much as the mapping. A profile built from no pairs is not an error at
runtime: `retarget_pose` writes nothing, the target keeps the reference pose it was seeded with, and
the character stands in its bind pose through every frame of every clip with no status anywhere
saying so. `build_retarget_profile()` therefore refuses to return one, and
`test_retarget_build.cpp` asserts the refusal.

### 6. A blend space syncs in marker space, and foot placement asks for the ground

Issue #92. A synchronised blend space has no leader clip: its phase is a stride segment (from one
sync marker to the next) and a fraction, and every clip maps it onto its own timeline, so a leader
change can never jump the followers. `AnimationRig::bind` resolves the correspondence once
(`sync_spaces()`), and `advance()` moves the clocks from the phase before root motion and events read
the interval. Foot placement cannot raycast — the runtime names no physics — so the HOST answers a
`GroundProbe`, and the frame system hands each solve the entity's placement and the simulation time
since its last evaluation. Off (zero weight, a tier without modifiers, or no ground) is the pose the
node was given, byte for byte.

## What is NOT here, and is not pretended to be

The M8.b row of `docs/ROADMAP.md` scopes this capability to *"Skeletons and bone LOD, clips and
compression, the animation graph, compiled programs, batched evaluation, layers and masks, root
motion, IK, retargeting, the GPU pose world, pose sharing"*. `animation-and-skinning` has thirty
requirements and that row is not all of them. What is deliberately absent, each stated rather than
approximated:

| Requirement | Status |
|---|---|
| **Clip streaming** | Absent. Residency over `core-assets-and-io`; there is no partial residency in `clip.h` and no `sample()` that can report an underrun |
| **Cubic interpolation** | Accepted as an authoring mode and **stored linear**: `add_key` carries no tangent, so a cubic track keeps more keys to hold its tolerance rather than reproducing its tangents. Stated at the enumerator |
| **Motion matching and pose search** | Absent. A pose database, its feature extraction and a deterministic index are their own body of work |
| **Animation warping** | Absent. Motion, stride and orientation warping and distance matching |
| **Control rig** | Absent as an asset. The constraint framework it would compile against is here; the rig graph and its compiler are not |
| **Full-body IK, FABRIK, CCD, spline IK, spring bones** | Refused **by name**: `solve_unimplemented()` returns `NotImplemented` for each, and `test_ik.cpp` asserts it. A chain solver answering to `FullBodyIk` would be worse than no answer. **Foot placement** is built (issue #92, `foot_placement.h`): it asks the host for the ground, so its entry in that enum still refuses, naming the function that solves it |
| **The `Custom` pose node** | Absent. Blend spaces (`pose.blend1d`, `pose.blend2d`) with marker-space sync groups are built (issue #92): see `blend_space.cpp` and `docs/guides/animation.md` section 3 |
| **Physics animation** (powered/partial/full ragdoll, hit reactions) | Implemented at the layer-4 join in `src/physics/ragdoll/`; animation itself remains backend-independent |
| **Facial animation** (blendshapes, visemes, the ML path) | Absent. Blend shapes exist on the renderer's side in `cy::render::geometry::BlendShapeSet` |
| **Tweens** | Absent. Property TRACKS are here; code-driven tweening with easing and sequencing is not |
| **The rigging workspace** | Absent. Editor work |
| **Animation diagnostics as a view** | Partly. Every figure the diagnostics requirement names is *reported* — `EvaluationStats`, `CompressionReport`, `PoseCacheStats`, `PoseWorldStats`, `LodDistribution`, `RetargetReport`, `ConflictReport` — and nothing draws them |

## Two defects fixed by issue #76

`bake_clip` used to end a baked looping clip on its source's FIRST frame (it sampled the duration
through `Clip::sample`, which wraps it to zero); it now samples the end with `sample_unwrapped`. And
`advance()` used to restart a state's clips when a blend INTO the state completed, and to wrap every
clock whatever the loop flag; a state's clips now start when it becomes a blend's target, and a held
clock stops at the duration. Regression cases: `test_bake.cpp` and `test_clocks.cpp`.

## Building without it

`-D CY_ANIMATION=OFF` excludes this directory and its three suites, and nothing else changes:
*"the animation runtime SHALL be excluded, and static meshes SHALL render unaffected."* The option
does **not** gate `cy::graph`'s pose lowering, which is a compiler and belongs to `visual-scripting`.

## Suites

| Suite | Kind | What it covers |
|---|---|---|
| `unit.animation` | unit | The asset model and the algebra over it: skeleton order and bone LOD, clip compression and cursored sampling, tier selection and the pose cache, constraint conflicts and the two-bone solver, retargeting, the correspondence a profile is built from and its bake |
| `integration.animation_runtime` | integration | Compiling a graph, binding a rig, laziness, the state machine's blend, root motion across tiers and rates, batched evaluation of five hundred instances, events, the pose world's handoff to skinning, and three separately exported rigs' clips baked onto one character |
| `integration.animation_system` | integration | The frame system over a real `runtime::Simulation`: bit-identical to the hand-driven path, ticks not frames, transitions, level of detail, events, root motion modes, removal mid-run, five hundred instances over three rigs on a job system, and two runs that must agree; `play` and `stop` with the entered clips started at zero and a requested blend run to completion, a trigger read by one tick, a joint's model matrix |
| `integration.game_backend_animation` | integration | `src/game_backend/animation/`: the ABI's adapter, and distant characters beside a twin crowd that is posed in every tick: how far off, how long a step, how many poses, the camera coming near, what a game is given |
| `integration.animation_assets` | integration | The cooked records round-trip byte for byte, and `AnimationLibrary` over a real asset system: binding by name, the three refusals, and a clip reloaded under a live instance |
| `unit.animation_runtime_only` | unit | A link-time proof: it defines `compile_pose` itself and loads and plays a cooked program, so it links only while the runtime pulls in no compiler |
| `integration.animation_ground` | integration | The physics and terrain grounds answering downward probes, the owner's body and triggers skipped, holes refused, and legs placed on a physics step |
| `integration.animation_teardown` | integration | Sixty-four rounds of building and tearing down rigs, batches and pose worlds with four spinner threads holding the cores |
