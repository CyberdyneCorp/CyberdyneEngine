# `src/vfx/` — CyberVFX

Layer 4. M8.c section 2. **Governed by** `vfx-system`.

Behind `CY_VFX`, which the specification requires the system to be removable by: *"The system SHALL
be removable at build time via `CY_VFX` without affecting the rest of the renderer."*
`-D CY_VFX=OFF` excludes this directory and its five suites; nothing else changes, and
`src/rendering/particles/` — the sprite compositing this module publishes into — is deliberately
**not** behind it.

## Two targets, and the split is a requirement

| Target | What it is | What it may name |
|---|---|---|
| `cy::vfx-compiler` | the asset model, the VFX IR, the derived attribute layout, the data-interface registry, the Slang emitter, the GPU binding contract | `cy::core`, `cy::graph`. **No device, no world, no renderer** — a compiler that needed one cannot run in a cook |
| `cy::vfx` | the simulation world, the shared pool, the global scheduler, the budget controller, the event channels, the bounded readback, the CPU kernel executor, the publications | the above, plus `cy::ecs` (the determinism firewall) and `cy::rendering-particles` (the seam). **No device and no render graph** — that absence is what keeps `integration.vfx` headless |
| `cy::vfx-gpu` | the compute dispatch: the pipelines, the device-resident particle buffers, the indirect arguments, the async queue and the sort | all of the above, plus `cy::rhi`, `cy::rendering-graph` and — where the build has one — `cy::shader-slang` |

*"The runtime SHALL contain no graph compiler"* and *"no graph interpreter"* are the reason for the
first split. A promise in a comment is not that; two targets are. Nothing reachable from `cy::vfx`
can name a `cy::graph::Graph`.

The third target exists for the reason `src/rendering/gpu_culling/` and `src/rendering/skinning/`
each record for themselves: a compute pass needs a device, the module that holds the algorithm may
not name one, and a dispatch that can only be checked by looking at a picture is a dispatch checked
by nobody. Nothing in `cy::vfx` or `cy::vfx-compiler` links back.

## The IR is VFX's own, and here is the sentence that decides it

M8.b's spike measured that one graph IR cannot serve seven consumers. For VFX the blocker is the
second of the five properties `cy/graph/expr.h` lists about the shared expression core:

> identity is content, so two reads of one mutable cell **are** one value — there is no Store

**A particle kernel writes attributes.** `position` at the end of an update step is not the
`position` at the start, and a hash-consed pure-expression DAG cannot tell them apart, because
telling them apart is exactly the property it gives up to get content identity.

So a kernel is *an ordered list of attribute writes, each of whose values is a pure expression*. The
ordered list is `include/cy/vfx/ir.h`. The values lower onto `cy::graph`'s shared core unchanged,
which is what `design.md` §1 says a particle's per-attribute expression should do.

Everything that follows from the core comes free and is required: typed and SSA-formed, constant
folding, dead-code elimination, common-subexpression elimination. The two the core **cannot** make
are statements about the write list, so they are here:

* **attribute liveness** — written by some stage, read by none (including the renderer): not
  allocated, and its store is not emitted;
* **kernel fusion** — Initialise and Update share one dispatch over the newly spawned particles, so
  the initial values never round-trip through memory.

`CompileReport` counts all four separately. Every claim in the suites is a comparison between two
cooks of one asset with one switch changed.

## What is measured rather than asserted

| Claim | Where the number is | The control |
|---|---|---|
| unused attributes cost nothing | `EmitterReport::bytes_per_particle` | cook again with `attribute_liveness` off |
| a cook-time parameter is folded | `folded_parameters`, and `cyVfxParams.gravity` absent from the Slang | cook again with `fold_parameters` off |
| fusion reduces the dispatch count | `dispatches_before_fusion` / `after` | cook again with `fuse_stages` off |
| 400 instances are few dispatches | `StepReport::dispatches_unmerged` / `merged` | — |
| a decorative effect cannot starve a critical one | `PoolReport::shortfall_particles`, and `Critical`'s reservation still acquirable | — |
| cost is bounded by configuration | per-particle CPU time at 256 and at 1024 | a quadratic step lands at 4× and fails |
| the budget controller does something visible | `vfx-budget-full.png` vs `vfx-budget-degraded.png` | delete the levers and the two pictures become identical |
| an authored graph raises a bounded event | `ChannelReport::raised` / `delivered` / `dropped` | — |

### The adversarial pass, run

Five mutations, each applied to the built tree and each turning a specific check red. Every one was
run; none is a prediction.

| Mutation | What went red |
|---|---|
| `eliminate_dead` never called | five checks in `integration.vfx_compiler`, including the two that read the generated Slang |
| the fusion substitution disabled | `integration.vfx`'s first-frame velocity, which is the fusion as a number |
| the `WriteScope` removed from `ReadbackQueue::deliver` | the firewall-origin check |
| the pool's reservation subtraction removed | four checks: the decorative request is no longer reduced and `Critical` loses its reservation |
| `levers_for` ignored in `simulate_instance` | the device pair goes to **0 texels differ**, and `integration.vfx`'s population comparison goes flat |

The last one is why there are two checks for it: the first version of that mutation left every
device assertion about counts green and only the *picture* changed. A machine with no GPU has to
catch it, so `integration.vfx` compares the populations too.

### M10's own adversarial pass, run

Thirteen mutations over the GPU dispatch and the renderer kinds, each applied to the built tree and
each run. Twelve turned a check red on the first attempt; the thirteenth did not, and what it found
is in the row below it.

| Mutation | What went red |
|---|---|
| `cyVfxArgs[0]` written as a constant `1` instead of the live group count | the CPU/GPU value comparison: 8.2e-01 against a 1e-05 tolerance |
| the sort's write-back to `cyVfxIndices` removed | 181 of 368 pairs out of order |
| the compaction's free-list order perturbed | the population, the liveness array and the values — three checks |
| `gpu_array_base_words` returns 0 for every attribute | six checks across three cases, including `color` at a full 255 steps |
| `queue_` forced to `Graphics` | the async case, on a machine whose driver exposes the queue |
| `cyVfxKill`'s population decrement removed | the population comparison at 96 sub-steps — and **not** at 16, which is why it runs 96 |
| the cap kill removed from `vfx_compact` | **nothing, on the first attempt.** A population *growing* into a cap stops at it anyway, because the free list never offers a slot above it. The case that catches it fills the block and *then* reduces the cap, which is the direction `vfx-system` actually means; with it, the mutation kills 11 instead of 383 and the check goes red |
| the ribbon's chain-break test removed | five checks, including the one that asserts slot 6 and slot 8 are not consecutive in one strip |
| `count_cap_scale` dropped from the light budget | three checks |
| the light budget keeps the first N it walks | the ranking check — which is why the case publishes twice from two camera positions |
| `history.sample`'s absence no longer suppresses | every row of the spawn frame |
| the renderer dropped from the cook key | a ribbon and a trail over one graph share a key |
| liveness no longer keeps a `Decal`'s `velocity` | the projection axis — see below |

The last row is a defect this pass found rather than a mutation of a deliberate choice. `Decal`'s
publication derives its projection axis from `velocity`; attribute liveness had elided it, because
until the emitter declared its renderer the compiler's live-output list could not depend on which
renderer would read it. `renderer_inputs` now branches on the declared kind, which is what makes
`Emitter::set_renderer` load-bearing in the **compiler** and not only in the publication.

## The generated Slang compiles, and that was run rather than asserted

`integration.vfx_compiler` writes the assembled translation unit to `vfx-kernel.slang` in its
working directory every run. Handed to the pinned Slang compiler:

```
$ slangc -target spirv -entry cyVfxKernel -stage compute vfx-kernel.slang -o out.spv
$ echo $?
0
```

11 364 bytes in, 14 256 bytes of SPIR-V out, no diagnostics — including the attribute accessors at
the precisions the layout chose (`f16tof32`, `cyVfxPackUnorm8`), the folded `gravity`, the elided
`scratch` store's absence, and the event append bounded by the channel's own declared maximum. That is `material-compiler`'s recorded
M7 gap — *"the bundle carries the IR, the generated source, the cost report and the cook key, and
nothing invokes the compiler"* — closed for VFX, and it is closed by the unit importing **nothing**:
a generated program that needed a nested authored import would be blocked on this milestone's
finding C, which is a defect in `src/backends/shader/slang/`'s file system and below this layer.

**M8.c left this saying "nothing in the tree compiles it automatically", and that is now false.**
`VfxGpuPass::create` hands the unit `assemble_dispatch_unit` produces to `cy::shader`'s Slang front
end with `SourceOrigin::Generated` and the generator named `vfx-graph`, so a diagnostic can tell
"the shader is broken" from "the generator emitted broken Slang". `render.vfx_gpu` runs it every
time it creates a pass.

The `slangc` invocation above is still run by hand, and `integration.vfx_compiler` still writes the
three units it compares — `vfx-kernel.slang` (the probe), `vfx-dispatch.slang` (what a frame
dispatches) and `vfx-sampler.slang` (an effect that samples a data interface) — so that all three
can be put in front of a compiler without a device.

**One thing that claim was quietly false about until M10**: a data-interface sampler was emitted as a
*declaration with no body*, so "self-contained translation unit" held only for an effect that
sampled nothing — and the plume samples nothing, so every suite agreed. The body is now the same
answer the CPU executor gives an unbound interface, zero, and
`integration.vfx_compiler` has a case with an effect that samples.

## The pictures

Engine output, read back off a Vulkan device with validation on, written by `render.vfx`:

* `docs/design/images/vfx-simulation.png` — the effect mid-flight, simulated by
  `SimulationWorld`, published through `publish_sprites`, drawn in one draw.
* `docs/design/images/vfx-budget-full.png` and `docs/design/images/vfx-budget-degraded.png` —
  the same frame, the same camera, the same seed; the one difference is what the budget controller
  was told VFX cost.

### And one of them is not this module's own picture

`docs/design/images/m11c-beauty-shot.png` — M11.c's closing artefact — has three ember emitters
drifting up its courtyard, and that is this row in the frame somebody actually looks at. The effect
is `samples/12-beauty/embers.cpp`, authored the way `src/vfx/tests/effects.cpp` authors the spark
plume and for the same reason: **there is no on-disk VFX asset format in this tree**, so the air is
the one thing in that shot that is not content, and the shot's provenance says so.

**Those three pictures above are written by a recipe and compared against nothing. The beauty
shot's air is not.** `render.vfx`'s `particles are in the assembled frame` renders the same cooked
system through the same camera at 480x270 and compares it against
`tests/render/references/beauty_shot_air.png`; the case also renders the identical frame with the
ring uploaded EMPTY and asserts how far apart the two are — 6 586 of 129 600 texels, 5.08% of the
frame with the trails, mean |delta| 22.3/255 where they differ, worst channel 255 — so a field that got weaker fails
as loudly as one that vanished. `integration.vfx`'s case of the same name projects every published
record through the artefact's camera on a machine with no GPU at all, and counts the ones inside the
frustum: 901 of 996.

## The strips — M11.c task 6.3

The beauty shot's embers carry TRAILS: `samples/12-beauty/embers.cpp` publishes the same motes a
second time through `publish_trails`, every third simulation step for the last eight, turns the rows
into strip records with `to_strip_vertices`, and `Stage` draws them with `StripRenderer` in the
frame's transparent stage before the sprites. The manifest carries the renderer's own count on a
`trails` line beside `particles`. Two suites check it:

* `integration.vfx`'s `particles are in the assembled frame: every mote's trail is its own and in
  shot` — one strip a mote, each within 0.5 m of its head, most of them inside the artefact's frame,
  on a machine with no GPU;
* `render.vfx`'s `particles are in the assembled frame` — the air photographed WITH the trails and
  compared against `tests/render/references/beauty_shot_air.png`, plus a second control that renders
  the identical frame with the sprites and without the trails and asserts how far apart they are:
  that difference is the strip renderer and nothing else.

### Two defects the trails found, which one effect on its own never could

Every publication case before this rung played ONE effect, and both of these need more than one
block or a publication slower than the simulation.

* **The history was keyed by slot, and a slot is only unique inside its block.** Three ember
  emitters are three blocks; slot 5 of each shared one `PublicationHistory` entry, the second
  publication overwrote the first, and next frame the first mote's trail — and its motion vector —
  was drawn back to where the other emitter's mote had been, metres across the courtyard. The history
  is now keyed by the block's base plus the slot, sized by `publication_slots(world)`, and a
  publication handed a history too small for the world REFUSES rather than dropping the blocks that
  do not fit. Regression: `two effects' trails each follow their own particle, never the other
  effect's` — 100 m before the fix, 3 m after.
* **A slot killed and spawned into between two publications was the same particle to the
  history.** The only thing that told a re-used slot from its previous occupant was a publication
  that saw it DEAD in between, and a trail published every third step — or any effect simulated
  faster than its frame — kills and re-spawns a slot with nobody looking. `SimulationWorld` now
  counts spawns per slot (`spawn_generations`), and `PublicationHistory::claim` forgets a slot's
  history when the counter moved. Regression: `a slot killed and spawned into between two
  publications starts a new trail`. The motion-vector suppression `vfx-system` requires on "spawn,
  kill, teleport" had the same hole and is closed by the same counter.

## Using it, in the order the pieces expect

```cpp
NodeRegistry registry(allocator);
DataInterfaceRegistry interfaces(allocator);
register_vfx_nodes(registry);            // the node library the stage graphs are authored from
register_builtin_interfaces(interfaces); // scene depth, the SDF, the shared wind field, ...

VfxSystemAsset asset = /* emitters, parameters, channels, importance, scalability policy */;
asset.resolve(registry);                 // CyberGraph's load-time step — see below

DiagnosticSink sink(allocator);
CompileReport report(allocator);
auto system = compile_system(asset, registry, interfaces, CompileOptions{}, sink, report);

SimulationWorld world(allocator);
world.initialize(WorldDescription{});
world.play(*system, EffectSpawn{});      // declares the system's event channels on the router
world.step(1.0F / 60.0F, step_report);

Array<particles::ParticleInstance> records(allocator);
publish_sprites(world, camera_position, ring_capacity, records, publish_report);
// ... renderer.upload(frame_slot, records.span()); recorder.add_extension(renderer.extension());
```

A burst a game plays and forgets — a muzzle flash's sprites, a shower of sparks — is played
fire-and-forget WITH A SPAWN DURATION: `EffectSpawn{.release_on_completion = true, .spawn_seconds =
0.05F}`. The instance stops spawning once its age reaches the duration and it has simulated at least
one sub-step, its particles live out their lifetimes, and it releases itself. Without a duration a
fire-and-forget instance spawns until `stop` — which nobody holding no handle can call — and is never
released. `integration.vfx`'s 'a fire-and-forget burst with a spawn duration releases itself without
a stop' holds it, beside the same effect played without one as the control; ABI 1.15's effects
adapter registers each effect with its duration (`src/game_backend/effects/`).

### And on the GPU, where a host has a device

```cpp
VfxGpuPass pass;                                 // one per emitter: one kernel, one layout
pass.create(allocator, device, *system, GpuPassDescription{});
// once, in a frame of its own: the reset is a dispatch, because the block is device-local
pass.declare_reset(graph);

// per sub-step
GpuStepInputs inputs;
inputs.dt = substep;
inputs.levers = controller.levers_for(system->importance(), system->scalability());
inputs.parameters = instance_parameter_words;   // the same packing the CPU path reads
pass.step(inputs);                              // takes NO population — there is nowhere to put one
pass.declare(graph);                            // spawn, compact, initialise*, update*, keys*, sort
                                                //   * indirect, from counts the device maintains
```

### And the renderer kinds beyond `Sprite`

```cpp
PublicationHistory history(allocator);           // the caller's, not the world's: two cameras, two
history.resize(publication_slots(world), 4);     //   histories; sized for EVERY block, once
                                                 //   every effect is playing

RendererDecl decl;                               // what the emitter declared, plus the controller's
decl.kind = RendererKind::Ribbon;                //   feature level where a host overrides it
Array<RibbonVertex> strips(allocator);
RenderPublishReport report;
publish_ribbons(world, decl, camera_position, capacity, history, strips, report);

Array<rendering::particles::StripVertex> drawn(allocator);
to_strip_vertices(strips.span(), drawn);         // ribbons, trails and beams draw one way
// ... strip_renderer.upload(frame_slot, drawn.span()); recorder.add_extension(strip_renderer.extension());
```

**`asset.resolve(registry)` is not optional and `compile_system` cannot do it for you** — the asset
is const there, and resolution is a load-time mutation of the authored graph. Skipping it produces
a page of *"this node's type is not registered"*, which blames the author for the caller's omission;
it was the first thing this module's own suite got wrong.

## The determinism firewall

VFX does not enforce it and must not. `ReadbackQueue::deliver` opens
`cy::ecs::WriteScope(WriteOrigin::Vfx, "vfx.collision-readback")` around the caller's sink, so any
ECS write the sink reaches — directly or four frames deep in gameplay code — arrives at the firewall
labelled as VFX's, and the ECS refuses it. *VFX declares what it is; it does not decide what it is
allowed to do.* A subsystem that asked for permission and then wrote anyway would be a subsystem
whose check is decorative.

## The GPU path, which exists since M10 — `cy::vfx-gpu`

M8.c left this section saying *"what does not exist in this tree is the compute dispatch that would
run a compiled kernel"*. `src/vfx/gpu/` is that dispatch. `device_dispatch_available()` answers
**true**, and `decide_path` on a capable device returns `ExecutionPath::Gpu` with no reason attached.

| | |
|---|---|
| `include/cy/vfx/gpu_layout.h` | the binding contract — nine bindings, one push block, the counter table, the GPU block's word arithmetic. In `cy::vfx-compiler`, because the *generator* must emit against it and a compiler may not name a device |
| `gpu/shaders/vfx_support.slang` | the three dispatches that are the same for every effect: reset, compaction and sort. Checked-in SPIR-V and MSL selected from the device's native shader format |
| `gpu/include/.../gpu_pass.h` | `VfxGpuPass`: the device, the pipelines, the buffers, and the graph declaration |

**The simulation kernel is not embedded and cannot be**: it is generated per effect by
`assemble_dispatch_unit`, and `VfxGpuPass::create` compiles it through `cy::shader`'s Slang front
end. A build with `CY_SHADER_SLANG` off must be handed the module through
`GpuPassDescription::kernel`, and `create()` fails naming the missing front end when it is
given neither. **Nothing in this tree cooks that module yet** — the cook step is
`asset-import-pipeline`'s — so a Profile or Shipping build can run this pass only once something
cooks for it, and the error says so rather than a document.

### The four sentences it is accountable for, and where each one is a number

| `vfx-system` | Where it is | The control |
|---|---|---|
| "particle state SHALL live in GPU buffers and remain there" | every buffer is `MemoryUse::DeviceLocal` and there is no host pointer to one; `read_back_particles()` is off unless the suite asks | — |
| "indirect dispatch driven by live particle counts **maintained on the GPU**" | `GpuStepReport::indirect_dispatches`, and `VfxGpuPass::step` takes no population | set `cyVfxArgs[0]` to a constant: the value comparison against the CPU executor goes to 8.2e-01 |
| "where the device exposes an async compute queue, VFX simulation SHALL be schedulable on it" | `VfxGpuPass::queue()`, gated on `Device::has_queue` | force `Graphics`: the async case goes red on a machine that has the queue |
| "distance sorting SHALL be performed on the GPU ... budgeted and reducible" | `GpuStepReport::sort_passes` — 45 for a 512-particle block, 0 when `BudgetLevers::sorted` is false | drop the sort's write-back: 181 of 368 pairs go out of order |

### What `render.vfx_gpu` compares, and why it is not a picture

Every case runs one cooked effect **twice** — once through `SimulationWorld`'s CPU executor and once
through `VfxGpuPass` — and compares the liveness array slot for slot and the attribute values
particle by particle over 96 sub-steps, long enough that particles expire and their slots are reused.
The same suite is registered as `render.vfx_gpu_metal` on Apple builds; it compiles the generated
emitter to MSL and runs the fixed scheduler's checked-in MSL through native Metal.

The liveness comparison is **exact**, which is why `vfx_compact` is a single workgroup with a
shared-memory prefix scan rather than an atomic append: an atomic append produces whatever order the
hardware scheduled, and a live list in that order cannot be compared against the CPU's ascending
one. Measured worst relative difference on the reference machine: **2.4e-07** over `position`,
`velocity` and `age`; `color`, which the compiler put at `Unorm8`, agrees to **zero** steps of 1/255.

### Two defects this comparison found, which reading the code did not

* **The GPU skipped one update per particle.** The CPU marks a fused-initialised particle `2` so the
  same pass does not advance it twice; the GPU's compaction runs *before* the spawn, so the
  exclusion is structural and the marker made it an exclusion twice. Worst relative difference was
  9.7e-02 before the fix and 2.4e-07 after.
* **`reported_live` over-counted by a sub-step's kills**, because the compaction sets it before the
  update runs. `cyVfxKill` now decrements it. Invisible at 16 sub-steps — nothing had died yet —
  which is why the case runs 96.

`SimulationPath::CpuRequired` is **not** a fallback and is not counted as one. `vfx-system`: *"The
CPU path SHALL NOT be presented as merely a degraded GPU path, because its use cases differ."*

**A `SimulationWorld` is still the CPU path and must be.** It holds no device — that is what keeps
`integration.vfx` headless — so every emitter it steps reports
`FallbackReason::NoDeviceInThisWorld`, which replaced `DeviceDispatchUnimplemented` when that stopped
being true. A host that wants the GPU path drives a `VfxGpuPass` per emitter from its own frame.

## Deliberate limits, recorded rather than hidden

* **A kernel writes at most `kMaxKernelWrites` (16) attributes**, because the shared core's root
  table is the domain's and a domain is a static table. Exceeding it is `OutOfRange` naming the
  emitter, never a truncation.
* **Three of the six renderer kinds beyond `Sprite` and `Mesh` are composited; three still only
  publish rows.** `renderers.h` derives the geometry and the instances each kind needs from particle
  state — `publish_ribbons`, `publish_trails`, `publish_beams`, `publish_decals`, `publish_lights`,
  `publish_volumes` — because that derivation is the simulation's and a renderer would be wrong to
  invent it. **Since M11.c task 6.3 the three STRIP kinds are drawn**: `to_strip_vertices` turns a
  ribbon, trail or beam row into `cy::rendering::particles::StripVertex`, and `StripRenderer` draws
  every strip of a frame in one draw in the transparent stage — see "The strips" below. **Still
  absent: no pass projects a decal, feeds a `LightInstance` to clustered assignment, or marches a
  volume.** Those three are rows and nothing more, and the half M8.c called "compositing work in the
  renderer's layer" is still exactly that for them.
* **Collision is analytic, field and depth, not a physics query on the GPU.** `physics_query` stays
  the CPU path's interface; physics' own shapes reach a particle as the parameters of a
  `vfx.collide.<shape>` node a host writes from the body. See "Collision" below for what each mode
  costs and cannot see.
* **A sample of an unbound data interface reads zero on the CPU path.** The cook-time gate is what
  stops an effect *depending* on an interface it cannot have; a bound-but-empty one is not an error
  and produces zero, on both paths, at the same place in each.
* **A GPU event chain is still one level deep**, and the `Event` stage has no dispatch of its own.
  `cyVfxRaise_*` appends into the shared ring and `kGpuCountEventsBase + channel` counts the
  overflow, so a raise is a GPU-side append with both of its declared bounds enforced — but nothing
  feeds a channel's contents back in as a dispatch on the device. The CPU path does
  (`vfx.event_count`, `vfx.event_payload`, below), so "an impact spawns sparks" runs in a
  `SimulationWorld`; `VfxGpuPass::create` refuses an emitter that reads events, by name, rather
  than simulate it with every read answering zero.
* **The editor's VFX graph editor is partial.** It can author and reopen system/emitter/stage drafts
  through the shared canvas. `vfx-system` still needs compilation, diagnostics, canonical cooking,
  and preview over this module's `CompileReport`, `AttributeLayout` and `GeneratedSource`.
* **The GPU sort is bounded at `kGpuSortCapacity` (2048) particles a block**, because it is one
  workgroup over group-shared memory — one render-graph pass rather than the 66 a global bitonic
  sort would need, and the RHI deliberately exposes no barrier outside the graph's executor. A block
  larger than that is REFUSED the sort and says so in `GpuStepReport::sort_refused`, rather than
  being sorted partially.
* **An event chain is one level deep.** A raise carries `depth = 0`, so `EventRouter`'s chain-depth
  bound is exercised by `unit.vfx_values` and never reached by a compiled kernel: a graph cannot yet
  consume an event and raise another. The `Event` stage compiles, and what is missing is the
  scheduler feeding a channel's contents into it as a dispatch.
* **A curve is the identity over [0, 1]** on both paths until a cooked curve resource is bound. Both
  spellings — the CPU executor's and the generated Slang's — say so at the same place, because two
  spellings of one function is how a fallback and a GPU path come to disagree.
## Collision — `vfx-system`'s "Collision"

![Sparks thrown off the top step bounce down the stairs against the scene field](../../docs/design/images/vfx-collision-sparks.png)

![A burst of debris landed on the stairs and came to rest: every piece one radius from a surface and still](../../docs/design/images/vfx-collision-debris.png)

Six nodes, `vfx.collide.plane`, `.sphere`, `.box`, `.capsule`, `.sdf` and `.depth`. Each takes the
particle's `position` and `velocity` (required) and, optionally, its `radius`, the response —
`restitution`, `friction`, `stick`, `rest_speed` — the particle's `was_in_contact` from the step
before, and its shape's own inputs (a plane's `normal` and `offset`, a sphere's `centre` and
`sphere_radius`, ...). Each has SIX OUTPUTS: the resolved `position`, the responded `velocity`,
`contact` (1 while touching), `began` (1 on the step a contact starts), `impact` (the closing speed
on that step, 0 otherwise) and `normal`. An author wires what the effect does:

| Response | How a graph spells it |
|---|---|
| bounce with restitution | `velocity` → `set_attribute(velocity)`, `restitution` in [0, 1] |
| friction and sliding | `friction`: Coulomb — the tangent loses at most `friction` times the normal impulse, so a particle on a slope slides when it is low and stops when it is high |
| stick | `stick` above one half stops the particle dead on contact; gate the integration with the contact flag to keep it there |
| kill | `kill_if(contact)` |
| raise an event | `emit_event(impact)` — once per contact, never while resting — with the resolved `position` on the new `payload` input |
| spawn on contact | a second emitter: `vfx.event_count(channel)` → `spawn_count`, `vfx.event_payload(channel)` read by its Initialise (CPU path) |

### What each mode costs, and cannot see

| Mode | Space | Accuracy | Cost a particle | Blind to |
|---|---|---|---|---|
| plane, sphere, box, capsule | the effect's own | exact | a few flops | everything else |
| `sdf` | world | the field's voxel (a quarter metre at level 0 by default) | one field sample when clear, seven touching (five at quality 2) | walls thinner than a voxel |
| `depth` | screen | the depth buffer's texel | five texels on screen (three at quality 2), none off it | **anything off screen, behind another surface, or behind the camera** — a particle passes through all of them, as specified; a surface is `thickness` deep, and a particle further behind it passes behind it |

**The scene field is the GI field.** `GpuGiScene::field_binding()` hands out the clipmaps' own page
table and brick pool — bound to the VFX pass, not copied — and the CPU path reads the same field
through a `CollisionField` adapter over `gi::DistanceField::distance`. The device code is a
transcription of `gi_gpu_common.slang`'s `giDistance`, which is itself the host's.

**The budget controller's lever is real.** `BudgetLevers::collision_quality`: 3 authored, 2 the
cheaper normals, 1 the analytic colliders only, 0 nothing. It reaches the CPU executor through
`CollisionInputs::quality` and the device through the push block's last word, which was `reserved`.

### How it is built

* **A contact is a query and a response is arithmetic.** The IR gains `Contact` (`float4(normal,
  separation)`), `Bounce`, `Resolve` and `Impact` (`ir.h`), appended so every existing op keeps its
  number. The six outputs lower to pure expressions over ONE `Contact`, memoised under a pin no
  author can name, so wiring all six queries the world once — with sample deduplication off too.
  `Swizzle`, in the op table since M8.c and lowered by nothing, now has both spellings.
* **The CPU executor** evaluates them through `collision.h`'s four functions; **the generated
  Slang** carries the same four, in the same order, in a collision prelude written only for an
  emitter that collides (`CompiledEmitter::collides`).
* **Descriptor set 1** (`GpuCollisionBinding`): the constants, the field's two buffers and the depth
  texture, allocated per kernel dispatch because the depth view is the graph's. An emitter that
  collides with nothing binds, generates and dispatches exactly what it did before:
  `integration.vfx_compiler` holds a collider-free effect's dispatch unit, probe unit and cook key
  to the bytes `main` produced before the nodes existed, with GCC and clang alike. Not the plume's:
  its builder allocates node keys inside one call's arguments, whose order C++ leaves to the
  compiler, and its random streams are named by those keys — so its generated text is the same
  effect spelled differently by GCC and by clang.
* **`VfxGpuPass::set_collision`** takes the field and the depth each frame, and the pass can time
  its sub-step on the device (`GpuPassDescription::timed`, `last_device_ms`).

### Measured

On the RTX 5060, Vulkan (`render.vfx_collision_gpu`'s timing case with `CY_VFX_COLLISION_TIMING`,
which `just capture-vfx-collision` runs), 65 536 particles, the update dispatch alone:

| Collider | ms |
|---|---|
| none (the collider muted) | 0.0065 |
| plane | 0.0086 |
| scene field (GI clipmaps, two levels) | 0.0172 |
| depth buffer, 1920 x 1080 | 0.0210 |

The whole sub-step is about 1.2 ms at that population with any of the four: the compaction — one
workgroup scanning the block in slot order — is nearly all of it, collision or not.

Against the CPU executor, particle for particle after two seconds: analytic colliders within
1.4e-05 m, the depth buffer within 8.7e-05 m, the scene field within 1.6 mm (the normals are
differences of trilinear field samples, and a particle sliding a metre to rest under friction
carries the sixth figure into where it stops) — the liveness arrays identical slot for slot, and
the impact events equal in number: 1 280 on both paths.

### Two defects this found, which the plume never could

* **`lower_stage` returned at the first event raise.** Every write, kill and raise authored after
  an `emit_event` in a stage's node order was silently dropped. Regression: `an event raise does not
  end its stage's lowering`.
* **The CPU executor did not broadcast a scalar attribute or parameter.** A register is four lanes
  and every elementwise op reads all four; a scalar READ filled lane zero only, so `velocity *
  scale` scaled x and zeroed y and z on the CPU while the GPU (Slang broadcasts) was right. A scalar
  constant broadcast already, which is why the plume never showed it; collision's `velocity * (1 -
  collided)` did. Regression: `a scalar attribute or parameter scales every component of a vector on
  the CPU path`.

### The adversarial pass, run

Nineteen mutations, each applied to the built tree, rebuilt and run on its case; each went red.
Two of the first run were cases asserting too little: the stick case checked the particle after a
gate that holds a bounced particle still too (it now checks the step of contact), and the event
cursor is only read with two sub-steps a frame (the spark case now runs two). The depth surface's
thickness had no case of its own until this pass wrote one. Reviewing the pass found one defect of
its own: a depth handed to `set_collision` for one frame was kept for the next, where its resource
identifier names something else in a new graph — `declare` now drops a depth not set for its graph
(`a depth set for one frame is not bound in the next`). The table is
`openspec/changes/add-vfx-particle-collision/evidence/falsification.txt`.

## Editor authoring bridge

`read_authoring_document` is compiled into `cy::vfx-compiler`. It decodes editor `.cyvfxdoc`
payload versions 1 to 3 into `VfxSystemAsset` and reads each `cyvfxcanvas` stage into CyberGraph.
The compiler then resolves the registered node types and runs `compile_system`. The runtime target
does not parse graphs. The editor service's `vfx.compile` operation publishes the resulting cook
identity, memory layout, generated Slang, and graph diagnostics. Module references are resolved
before cooking (see "Reusable modules" below). Interface bindings are retained in the engine asset,
checked against the registered data interfaces and the emitter's CPU/GPU path, and included in the
cook identity. An unknown interface or one without the required execution path fails the cook.
Compilation currently does not start a preview.

## Reusable modules — issue #19

A module is a separately saved `.cyvfxmodule` graph asset: one stage graph for ONE declared stage,
the typed host attributes it reads, and the other modules it uses. A version 3 `.cyvfxdoc` maps each
module name an emitter references to an explicit project-relative `.cyvfxmodule` path; nothing
infers a path from a name. `resolve_authoring_modules` (`include/cy/vfx/authoring.h`) is the
cook-time step: it validates every module a system reaches and composes its nodes, under fresh keys,
into the emitter's graph for that stage, where the existing compiler lowers them like authored
nodes.

```cpp
auto asset = read_authoring_document(system_text, allocator);
const ModuleSource modules[]{{Name::intern("shared_drag"), module_text}};
resolve_authoring_modules(*asset, modules, sink, report, allocator);  // before compile_system
asset->resolve(registry);
auto system = compile_system(*asset, registry, interfaces, CompileOptions{}, sink, report);
```

**It is compilation, so it lives in `cy::vfx-compiler`.** The `CompiledSystem` the runtime loads
carries the module already composed; no runtime source names a module. `compile_system` refuses an
asset whose emitter module references were never resolved.

**The cook key follows content, transitively, and nothing else.** When a module is composed, its
content digest — stage, typed inputs, the graph's `semantic_digest` (which excludes layout) and the
digests of the modules it uses — is recorded on its `ModuleAssetRef`, and `declaration_key` folds
every recorded digest into the cook key. Its name and path are not in it. So an edit anywhere in a
module chain moves the key of every system that reaches it, including an edit the optimiser
discards, and moving a node or storing the module elsewhere moves nothing.

**Where the modules come from.** The engine compiler reads no files. The editor, which owns the
project, sends the mapped sources in a `cyvfxbundle 1` request, which `read_authoring_bundle`
resolves. The build graph's `vfx` producer (`tools/build/src/vfx_producer.cpp`) reads the system as
its declared source and each module it reaches through `NodeContext::discover`, which files the
module as a dependency of the node in the same act. Editing a module therefore re-cooks every system
node that reached it, and nothing else.

**Failures are named.** Each refusal is a diagnostic whose `detail` is the module. When an emitter's
reference led to it, the overloads taking a `CompileReport` also record a `DiagnosticScope` for that
emitter, and for the module's stage once the module was read. A reference is never silently dropped.

| Code | When |
|---|---|
| `vfx.module.mapping` | the system maps no path for a referenced name |
| `vfx.module.missing` | the mapped source was not supplied (the file does not exist) |
| `vfx.module.malformed` / `vfx.module.unexpected` | a source does not parse, declares another name, has no mapping, or is supplied twice |
| `vfx.module.cycle` | A uses B uses A |
| `vfx.module.stage` | a used module declares a different stage from its user, or a node its declared stage cannot run (`vfx.spawn_count` outside Spawn; an attribute write or kill in Spawn), which also carries the node key |
| `vfx.module.input` / `vfx.module.interface` | a typed input missing or mistyped on the host emitter, or a read of an undeclared host attribute |

**Not done here:** per-edit module transactions in the desktop panel; the panel saves a module as
one undoable `vfx.module.save`. The commands `vfx.module.save` / `vfx.module.read` round-trip over
MCP with undo and redo.

## Editor catalogue

`register_vfx_nodes` is the source of the VFX graph palette. Each built-in node has an explicit
type identity in `src/asset.cpp`; registered pin identities are stable within its type. The
`vfx.catalogue.get` editor service serializes the registry's actual definitions, and its parity
test compares every node and pin against that registry. `CY_VFX=OFF` omits the operation.
Each registered data-interface field also becomes a typed `vfx.sample.<interface>.<field>` node.
`register_vfx_interface_nodes` adds project fields after their interfaces are registered, and those
nodes lower through the existing sampler path. The generic `vfx.sample` node remains readable for
older authored graphs.

`vfx.authoring-capabilities.get` publishes renderer availability from `renderer_availability`
in the renderer module and CPU/GPU execution prerequisites from `target_availability` in the
runtime. Schema 2 also publishes binding names and CPU/GPU availability from the registered
built-in data interfaces. The editor offers those names for emitter bindings and disables
interfaces that cannot run on the selected simulation path; compilation still validates every
binding. Sprite, Mesh, Ribbon, Beam and Trail have draw paths. Decal, Light and Volume remain
unavailable with specific missing-pass reasons. Without an attached preview device the GPU target
can still be authored and compiled, but runtime availability reports `NoDeviceInThisWorld`.

## Authored scene effects

Version 4 `.cyvfxdoc` sources declare emitter-local parameters alongside shared system values.
The compiler gives each local value a distinct shader identity, and `SimulationWorld::set_parameter`
accepts an emitter name when changing a live instance. Folded parameters refuse live updates.

`SceneEffects` reads `cy::vfx::Effect` components from an Engine-loaded `.cyworld`, resolves each
asset to a cooked `CompiledSystem`, starts one simulation instance per enabled entity, and applies
its typed system and emitter overrides. It tracks the entity identity so transforms can follow
later scene edits. The resolver supplies systems whose storage outlives the instances. The editor
host loads project assets through this adapter, simulates the scene effects, and composites their
particles with the live preview. Editing an override on the same entity preserves its playing
handle and compiled system. ABI 1.3 gives Swift gameplay typed set/get for one Play effect entity;
the editor script runtime test runs a Swift module against two independent Engine instances.

## A compiled system on disk

`cy/vfx/stored.h` writes what the simulation needs of a `CompiledSystem` and reads it back: the attribute
layout, the kernels, the parameters, the channels and the policies. It leaves out the expression graph and the
generated Slang, so a system read back runs on the CPU and compiles nothing. The file has a version and a hash,
and every count, index and offset is checked before it is used; `test_vfx_stored.cpp` alters each part of one.
A packaged world keeps its effects this way (`samples/17-authored-world`), and its game links no compiler:
`compiled.cpp`, which a runtime needs, is apart from `compile.cpp`.

## A retired slot is reused only by what fits it

A retired instance's slot keeps the alive flags its blocks were made with and the parameter words
its system declared; neither is ever grown. Until `add-rts-combat-and-minimap` a slot was handed to
any system with the same number of emitters, so a larger system played into a smaller one's slot
ran its flags into the next block's and its parameters into the next instance's — the battle in
samples/13-rts-api, whose two-emitter trail and explosion share an emitter count, found it.
`SimulationWorld::reusable` now hands a slot only to a system whose every emitter's capacity fits
the slot's flags and whose parameters fit its words; `integration.vfx`'s 'a retired slot is reused
only by its own system, never one that would overrun it' is the regression.
