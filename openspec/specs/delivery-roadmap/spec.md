# delivery-roadmap Specification

## Purpose

Defines the **order in which the specified capabilities are implemented**, the maturity each reaches
at each step, and the executable criterion that closes each step.

Ordering is a design decision here, not a scheduling detail. Several commitments in these
specifications — computed barriers, stable field identity, one command stream into the simulation,
transactions as the only persistent write path — are properties of every line of code written after
them rather than features of a subsystem. Established at the right moment they cost almost nothing;
established late, everything built in the meantime has to be revisited. This capability pins each
such invariant to the milestone at which it must land.

It carries **no dates**. A date is a compound estimate that decays from the moment it is written,
and once written it becomes the thing people track. What does not decay is *after what* — and that
is the question that changes decisions.

The two failure modes it exists to prevent are the horizontal build, where a dozen subsystems are
each nearly finished and nothing runs, and drift, where the implementation quietly settles a
question the specifications had already decided. Vertical slices with executable exit criteria
address the first; a status record checked by a recipe against the specification set addresses the
second.

The narrative view of the ladder lives in `docs/ROADMAP.md`, with the capability matrix, dependency
graphs, and risk register beneath it. Those are views; this specification is authoritative.

## Requirements

### Requirement: The roadmap is a sequencing contract, not a schedule
The project SHALL maintain a **delivery roadmap** that states the order in which the specified
capabilities are implemented, the maturity each reaches at each step, and the criterion that closes
each step.

The roadmap SHALL be expressed in **milestones ordered by dependency and risk**, and SHALL NOT
carry calendar dates, durations, or team-size assumptions. Dates are estimates that decay; ordering
is a design consequence that does not.

Where two capabilities have no dependency between them, the roadmap SHALL NOT imply an order, and
they MAY be implemented concurrently or in either order.

#### Scenario: The roadmap is read for order, not for a date
- **WHEN** a contributor asks when a capability will be implemented
- **THEN** the roadmap SHALL answer with the milestone and the prerequisites that gate it, and
  SHALL NOT state a date

#### Scenario: Slippage does not invalidate the roadmap
- **WHEN** a milestone takes longer than anyone expected
- **THEN** no roadmap artefact SHALL become incorrect, because none of them asserted a duration

### Requirement: Milestones are vertical slices
Every milestone SHALL end in a **runnable artefact** that exercises the capabilities it claims,
end to end, through the same entry points a user would use.

A milestone SHALL NOT be defined as a set of finished subsystems with no assembly. Horizontal
milestones hide integration cost until the point where it is most expensive to pay.

Each milestone SHALL name its runnable artefact — a sample project, a headless run, a rendered
frame, a captured trace — and that artefact SHALL be committed to the repository and exercised by
continuous integration.

#### Scenario: A milestone closes on a demonstration
- **WHEN** a milestone is proposed as complete
- **THEN** its named artefact SHALL run from a single recipe, and the run SHALL be the evidence

#### Scenario: A horizontal milestone is rejected
- **WHEN** a proposed milestone consists only of subsystem work with no assembled result
- **THEN** it SHALL be flagged against this requirement and restructured around a slice

### Requirement: Capability maturity tiers
Each capability's progress SHALL be recorded against exactly one of four tiers:

| Tier | Meaning |
|---|---|
| **—** | Not started. No implementation exists. |
| **Seed** | The interfaces, the data model, and the invariants exist. Enough is implemented that dependent capabilities can be built against it. Behaviour may be minimal, single-threaded, unoptimised, or restricted to one backend. |
| **Working** | The requirements a real project depends on are satisfied. The capability is usable in the sample projects, is covered by tests, and its diagnostics exist. Optional and advanced requirements may be outstanding. |
| **Complete** | Every requirement in the capability's spec is satisfied, every scenario has a corresponding test or documented reason, and the capability's gates are in continuous integration. |

A capability SHALL reach **Seed** in the milestone at which its first dependent needs it, not in the
milestone at which it is interesting.

Most capabilities SHALL span several milestones. A roadmap entry that moves a large capability from
**—** to **Complete** in one milestone SHALL be treated as an unanalysed estimate.

#### Scenario: A dependent is unblocked by a seed
- **WHEN** the renderer needs a job system
- **THEN** the job system SHALL be at Seed before the renderer's work begins, and SHALL NOT be
  required to be Complete

#### Scenario: A tier claim is checked against the spec
- **WHEN** a capability is claimed Complete
- **THEN** each requirement in its spec SHALL map to a test, a gate, or a recorded exemption

### Requirement: The milestone ladder
The roadmap SHALL consist of the following milestones, in this order. Each names the capabilities
it advances and the artefact that closes it.

| # | Milestone | Theme | Closing artefact |
|---|---|---|---|
| **M0** | Ground | Toolchain, workflow, continuous integration, the empty application | `just doctor && just build && just test` green on three desktop platforms; a window opens and closes; a trace file is produced |
| **M1** | Substrate | `core-*`: types and reflection, memory, math, jobs, assets and the virtual filesystem | A headless host loads a package, runs a parallel job graph, and reports its memory budget tree; the identity manifest gate is live |
| **M2** | World | ECS, node façade, serialization and prefabs, the main loop, determinism seeds | A headless run loads a scene, ticks at a fixed rate, prints a hierarchical state hash, and reproduces it exactly on a second run |
| **M3** | First light | RHI and render graph on Vulkan, the shader system, the render server, clustered forward, standard material, lights and shadows, culling | A lit, textured, shadowed scene renders, guarded by a golden-image test; the null backend runs the same frame in continuous integration |
| **M4** | Playable | The C ABI, the Swift overlay, input, camera, physics, audio playback, the command stream | A character controller sample written entirely in Swift: move, jump, collide, hear it; the ABI gate is live |
| **M5** | Authorable | The Rust editor, documents and transactions, viewport and gizmos, asset import, live editing, projects and plugins | Open a project, import a glTF asset, edit a scene with gizmos, undo, save, press play; killing the runtime does not kill the editor |
| **M5.5** | Operable | The editor opened: a window, docked panels, a viewport showing the engine's own image, gizmo manipulation by hand — and the agent interface at Working, so an agent can compose a scene, write a gameplay script, reload it and look at the result | A person selects an object and drags a gizmo; an agent composes a scene from an empty project, writes and reloads a script, and captures the viewport to confirm it |
| **M6** | Scale | The build graph and derived data cache, world partition and streaming, residency, virtual texturing, save and persistence | Walk continuously across a multi-kilometre streamed world, save, quit, reload, and arrive in the same state; a cooked package ships and a patch applies |
| **M7** | Fidelity | The material compiler, virtual geometry, virtual shadows, temporal rendering, post-processing, global illumination, denoising, ray tracing, the budget arbiter | A film-detail scene holds its frame budget while the arbiter reallocates under load; indirect light and reflections converge; degradation is coarser, never missing |
| **M8** | Game systems | Gameplay framework, abilities, visual scripting, sequencing, animation, AI, navigation, VFX, UI, text, 2D, full audio, inference | A playable vertical-slice game exercising every gameplay-facing capability at Working |
| **M9** | Integrity | Determinism profiles and the validator, replay, rollback, networking and replication, dedicated server | A four-player session with rollback reconciliation; a recorded replay reproduces bit-exactly; an injected divergence is narrowed to a field on an entity |
| **M10** | Worlds | Environment fields, terrain, foliage, water, weather and wind, atmosphere and clouds, procedural generation | An open-world environment demo: procedurally populated terrain, dynamic weather driving foliage, water and wetness through the shared field substrate |
| **M11** | Reach | Metal and D3D12 backends, a native platform backend proving the porting surface, mobile targets, XR prerequisites, packaging and patching complete, the documentation gate | The same project ships on every supported target from one command; every capability is Complete or explicitly deferred |

**M11** SHALL be the **1.0** gate. Before it, no compatibility promise SHALL be made beyond the ABI
versioning rules that apply from **M4**.

Milestones **M0** through **M2** SHALL be treated as a single unbroken sequence: none of them
produces user-visible value on its own, and stopping between them leaves nothing usable.

**M5.5 is an insertion, and it is recorded as one.** M5's row claimed `editor-ui-ux` at Working
while closing on a scripted session, which cannot exercise docking, workspaces, the command palette
or keyboard-first operation through the entry points a user would use — the very property this
capability's vertical-slice requirement demands. The implementation satisfied the row exactly; the
row was wrong. Inserting rather than renumbering keeps every existing reference to M6 through M11
valid, and the fractional number is deliberate: it says a milestone was added rather than pretending
the ladder was always twelve entries.

#### Scenario: A milestone claiming an interactive capability closes on an interactive artefact
- **WHEN** a milestone advances a capability about what a user sees or operates
- **THEN** its closing artefact SHALL exercise that capability through the entry points a user
  would use, and a scripted harness driving the model beneath it SHALL NOT satisfy the criterion

#### Scenario: A capability is located on the ladder
- **WHEN** a contributor asks where navigation belongs
- **THEN** the roadmap SHALL place it at M8, gated on ECS (M2), world partition (M6), and the AI
  system's locomotion needs

#### Scenario: The ladder is followed, not skipped
- **WHEN** work is proposed on a capability whose milestone has not been reached
- **THEN** it SHALL be either a recorded spike under the risk requirement, or a re-sequencing
  change, and SHALL NOT be an ad-hoc exception

### Requirement: Milestone exit criteria are executable
A milestone's exit criteria SHALL be **executable checks**, not judgements. Each criterion SHALL be
one of: a recipe that exits zero, a test that passes, a benchmark within a stated threshold, or a
committed artefact that is regenerated and compared.

A criterion phrased as an assessment — "the renderer is solid", "the editor feels good" — SHALL be
replaced by the check that would settle it, or removed.

Every milestone SHALL be closable by one recipe that runs its full criteria set.

#### Scenario: A milestone is verified without argument
- **WHEN** a milestone's closing recipe is run on a clean checkout
- **THEN** it SHALL pass or fail, and the result SHALL be the decision

#### Scenario: A subjective criterion is rewritten
- **WHEN** a proposed criterion cannot be evaluated by a machine
- **THEN** it SHALL be restated as a check, or moved to the milestone's notes as non-binding

### Requirement: Milestone gates do not regress
Once a milestone's criteria are green, its checks SHALL join the permanent continuous integration
set and SHALL remain green for every subsequent change.

A later milestone SHALL NOT be permitted to break an earlier milestone's gate. Where a change
genuinely supersedes an earlier criterion — a sample replaced, a format changed — the supersession
SHALL be recorded in a change, and the replacement check SHALL land in the same change.

**The permanent set is flat and deduplicated, and a milestone's ledger SHALL NOT re-run an earlier
milestone's ledger.** A ledger SHALL evaluate two things: the permanent gate set, once, with each
distinct criterion run a single time however many milestones declared it; and its own new criteria.

Chaining ledgers — each milestone's first criterion running the previous milestone's, which runs the
one before it — is the obvious implementation and it compounds badly. Measured across the first five
milestones: 123 criterion invocations over 89 distinct criteria, 34 of them redundant, with
`four-profiles` — a full four-configuration build and test — declared by four ledgers and therefore
executed four times by a single run of the newest. At twelve milestones the chain is twelve deep.

The cost is not only time. Re-running one criterion many times multiplies its failure probability by
the same factor, so a single marginal test becomes a flake that fails the build for reasons
unrelated to the change under test. That has already happened in this project: a unit case sitting
on its time budget produced roughly a dozen exposures per pull request purely through ledger
nesting, and cost a full diagnosis cycle before the multiplication was recognised as the cause.

Deduplication is therefore a correctness property, not an optimisation.

#### Scenario: A criterion declared by several milestones runs once
- **WHEN** the newest milestone's ledger is run
- **THEN** each distinct criterion in the permanent set SHALL execute exactly once, however many
  milestones declared it

#### Scenario: Ledger cost does not grow with the ladder
- **WHEN** a twelfth milestone is added
- **THEN** its ledger SHALL evaluate the permanent set plus its own criteria, and SHALL NOT be
  deeper than a ledger from earlier in the ladder

#### Scenario: A later milestone breaks an earlier sample
- **WHEN** work in M7 breaks the M4 character controller sample
- **THEN** the merge SHALL be blocked until the sample runs again or its replacement lands

#### Scenario: A gate is retired deliberately
- **WHEN** a milestone criterion is superseded
- **THEN** an OpenSpec change SHALL record why, and the new check SHALL be in the same change

### Requirement: Retrofit-hostile invariants land at seed tier
Certain commitments in the specifications cannot be added later without invalidating everything
built on top of them. Each SHALL be implemented at the **Seed** tier of its capability, in the
milestone stated, even though the surrounding capability is far from Complete:

| Invariant | Owning capability | Lands at | Why it cannot wait |
|---|---|---|---|
| Stable type and field identity, the committed manifest, and its gate | `core-type-system` | M1 | Every serialized artefact produced after this point encodes identity; retrofitting invalidates all of them |
| Architectural layering enforcement over the project graph | `project-and-plugins` | M1 | A layering violation is cheap to prevent and unbounded to unwind |
| Access-declaration-driven scheduling and structural-change deferral | `core-jobs-and-concurrency`, `ecs-core` | M1–M2 | Systems written without declarations cannot be parallelised afterwards without rewriting them |
| The fixed-tick commit boundary, seeded random streams, and state-hash hooks | `simulation-and-determinism` | M2 | Determinism is a property of every line of simulation code; the validator in M9 can only find violations, not prevent them |
| Cook-time flattening of hierarchy into archetype-native blocks | `serialization-and-prefabs` | M2 | The runtime data layout is the reason for the ECS; a runtime prefab graph would become load-bearing |
| Barriers, aliasing, and scheduling computed by the render graph | `rhi-and-render-graph` | M3 | Hand-written barriers spread across every pass; removing them later is a renderer rewrite |
| Camera-relative rendering and the coordinate, depth, and unit conventions | `core-math`, `rendering-architecture` | M3 | Precision assumptions propagate into every shader and every transform path |
| Versioned, append-only ABI with the compatibility gate | `native-abi` | M4 | The first published symbol starts the compatibility obligation |
| One validated command stream as the only input to the simulation | `gameplay-framework` | M4 | Replay, rollback, and lockstep in M9 are this mechanism read differently; a second input path defeats all three |
| Transactions as the only path for persistent mutation | `editor-documents-and-transactions` | M5 | Undo, autosave, recovery, merge, and live editing are all consequences; a direct write path silently breaks each |
| Residency, activation, simulation rate, and detail as four separate decisions | `residency`, `world-partition-and-streaming` | M6 | Collapsed once, they are collapsed in every consumer that follows |
| The determinism firewall around presentation-only subsystems | `vfx-system`, `ml-inference`, `weather-and-wind` | At each subsystem's Seed | A single gameplay read from a non-deterministic subsystem is undetectable until a desync months later |
| Graphs compile to programs and are never interpreted | `visual-scripting` and every graph consumer | At each consumer's Seed | An interpreter becomes the compatibility surface, and per-entity virtual dispatch is what the ECS exists to avoid |
| Privacy classification on every diagnostic field | `diagnostics-profiling-and-crash` | M0 | Unclassified fields accumulate faster than they can be audited |

A change that implements a capability at Seed SHALL demonstrate the invariants in this table that
apply to it, or record why they do not.

#### Scenario: A seed is reviewed for its invariants
- **WHEN** the ECS reaches Seed without structural-change deferral
- **THEN** the change SHALL be flagged against this requirement, because every system written
  afterwards would assume immediate structural mutation

#### Scenario: An invariant is not deferred for convenience
- **WHEN** a proposal defers the identity manifest to a later milestone to move faster
- **THEN** it SHALL be rejected, and the cost of the deferral SHALL be stated in the rejection

### Requirement: Dependency order is derived from the specifications
A capability SHALL NOT be scheduled to reach **Working** before every capability it depends on has
reached **Seed**, and SHALL NOT reach **Complete** before its dependencies have reached **Working**.

Dependencies SHALL be taken from the specifications themselves — the interfaces a capability names,
the contracts it consumes — and not asserted independently in the roadmap. Where the roadmap and a
specification disagree about a dependency, the specification SHALL be authoritative and the roadmap
SHALL be corrected.

A dependency cycle between capabilities SHALL be resolved by splitting one of them into a Seed that
carries only the contract, and a later tier that carries the implementation.

#### Scenario: A cycle is broken by a contract seed
- **WHEN** world partition needs terrain payloads and terrain needs cell streaming
- **THEN** the cell payload contract SHALL land at world partition's Seed in M6, and terrain SHALL
  implement it as a producer in M10

#### Scenario: The roadmap defers to the spec
- **WHEN** the roadmap places a capability before a prerequisite its spec names
- **THEN** the roadmap SHALL be corrected rather than the specification relaxed

### Requirement: The backend and platform ladder
Graphics backends SHALL be delivered in this order, and the roadmap SHALL NOT reorder them without
a change:

| Order | Backend | Lands at | Role |
|---|---|---|---|
| 0 | Null | M3, with the first backend | Continuous integration without a GPU; the reference for what the RHI requires |
| 1 | Vulkan | M3 | The primary backend; the RHI's shape is Vulkan-shaped by decision |
| 2 | Metal | M11, seeded at M7 | Native Metal, not a translation layer |
| 3 | D3D12 | M11 | Last, because it adds no capability the first two do not exercise |

Target platforms SHALL be delivered in this order: **Linux, Windows and macOS** — each on x86-64 and
ARM64 — together from M0; the **porting surface** proven against a second platform-layer
implementation at M11; **iOS, Android, visionOS and Web** as planned targets whose requirements the
platform abstraction must not preclude. Consoles are out of scope, per
`core-platform-abstraction`.

The desktop platform layer SHALL be delivered as an SDL3-backed implementation of `Platform`,
`DisplayServer` and the input backend at M0. At least one **native** per-platform implementation of
those interfaces SHALL land at M11, for the same reason Metal is seeded at M7: an abstraction with
one implementation is a guess, and the cost of discovering that at 1.0 is a porting surface that
does not port.

A second backend SHALL be started only after the first has passed a milestone gate, so that the
abstraction is validated against a working implementation rather than against a guess.

#### Scenario: The null backend keeps continuous integration honest
- **WHEN** a render feature is added
- **THEN** it SHALL run on the null backend in continuous integration, or state why it cannot

#### Scenario: Metal is seeded before it is required
- **WHEN** M7 introduces features that could accidentally become Vulkan-specific
- **THEN** a Metal seed SHALL exist to expose the assumption while it is still cheap to remove

#### Scenario: The platform abstraction is validated by a second implementation
- **WHEN** a native platform backend is written at M11
- **THEN** it SHALL require no change in `src/core/`, `src/ecs/`, `src/servers/`, or `src/scene/`,
  and any change it does require SHALL be recorded as a defect in the abstraction

### Requirement: Third-party integration is staged
Each integrated dependency SHALL enter the project at the milestone that first needs it, behind its
engine-owned interface, with a stub or null implementation of that interface retained:

| Dependency | Enters at | Behind |
|---|---|---|
| Slang | M3 | The shader system |
| Jolt | M4 | `PhysicsServer` |
| miniaudio | M4 | The audio driver layer |
| glTF, meshoptimizer | M5 | The importer framework |
| HarfBuzz, ICU, FreeType | M5 | `TextServer` |
| ufbx, xatlas | M6 | The importer framework and lightmap packing |
| Recast | M8 | The navigation interface |
| Steam Audio | M8 | The spatial acoustics backend |
| Optional middleware | Deferred | The same interfaces, as alternative backends |

No dependency SHALL be introduced before its engine-owned interface exists. Integrating first and
abstracting later produces an interface shaped by the library rather than by the engine.

#### Scenario: An interface precedes its library
- **WHEN** physics work begins in M4
- **THEN** `PhysicsServer` SHALL be defined and exercised by a trivial implementation before Jolt
  is linked

#### Scenario: Replaceability is demonstrated, not asserted
- **WHEN** a dependency is claimed replaceable
- **THEN** the retained stub SHALL build and run, proving the interface does not leak the library

### Requirement: Deferred scope has re-entry points
Scope that the specifications defer SHALL be recorded in the roadmap with the milestone at which it
would be reconsidered, the seams that must remain open until then, and the check that proves those
seams are still open.

Deferred scope SHALL NOT be silently dropped, and SHALL NOT be silently started. Bringing deferred
scope forward SHALL be an OpenSpec change.

At minimum the following SHALL be recorded as deferred with re-entry points: XR, fluid simulation,
hair and fibre rendering, offline simulation import, voxel rendering, authority migration,
distributed build execution, cloud save backends, and optional audio middleware.

#### Scenario: A deferred seam is protected
- **WHEN** a render change would break multi-view rendering
- **THEN** the XR prerequisite check SHALL fail, and the change SHALL either preserve the seam or
  propose closing it explicitly

#### Scenario: Deferred work is not accidental scope
- **WHEN** a contributor begins implementing a deferred capability
- **THEN** a change SHALL first move it onto the ladder, with its dependencies analysed

### Requirement: Risk is scheduled, not discovered
Each milestone SHALL name the work within it that carries the most uncertainty, and that work SHALL
be attempted **first** within the milestone, as a time-boxed spike whose only deliverable is a
decision.

A spike SHALL be permitted to violate the ladder — to build a throwaway prototype of a later
capability — provided the prototype is not merged into the engine and the decision it produces is
recorded.

Where a spike's outcome would change the roadmap, the roadmap change SHALL be proposed before the
rest of the milestone proceeds.

#### Scenario: The hard part goes first
- **WHEN** M7 begins
- **THEN** the material compiler's intermediate representation and the budget arbiter's control
  loop SHALL be spiked before the surrounding work is scheduled

#### Scenario: A spike changes the plan
- **WHEN** a spike shows a milestone's approach is unworkable
- **THEN** a roadmap change SHALL land before the milestone continues, rather than the milestone
  quietly absorbing the discovery

### Requirement: Implementation status is recorded in one place
The project SHALL maintain exactly one authoritative record of per-capability implementation
status: the capability, its tier, the milestone that last advanced it, and the change that did so.

A change that implements or advances a capability SHALL update that record in the same change. A
change SHALL NOT claim a tier the record does not support.

Status SHALL be reported by a recipe rather than read by hand, and the recipe SHALL fail when the
record references a capability that does not exist, or omits a capability that does.

A summary of the record that the repository's documentation carries — the capability matrix's
lists, and the README's headline counts of capabilities, requirements, scenarios and rows at each
tier — SHALL be rendered from the record and the specifications, and the status recipe SHALL fail
while any of them disagrees.

#### Scenario: Status cannot drift from the specifications
- **WHEN** a capability is added or renamed
- **THEN** the status recipe SHALL fail until the record is updated

#### Scenario: A tier claim is traceable
- **WHEN** a capability is listed as Working
- **THEN** the record SHALL name the change that advanced it

#### Scenario: A summary of the record cannot drift
- **WHEN** a change moves a capability to Complete, or archives a requirement, without updating the
  README's headline counts
- **THEN** the status recipe SHALL fail naming each stale count, and SHALL rewrite them from the
  record when asked to regenerate its lists

### Requirement: The roadmap changes through OpenSpec
Re-sequencing the ladder, moving a capability between milestones, changing a milestone's exit
criteria, and bringing deferred scope forward SHALL each be an OpenSpec change against this
capability, and SHALL state what was learned that made the previous ordering wrong.

The narrative roadmap in the repository's documentation SHALL be a **view** of this specification.
Where the two disagree, this specification SHALL be authoritative, and the documentation SHALL be
corrected in the same change.

#### Scenario: A reorder carries its reason
- **WHEN** a capability moves from M8 to M6
- **THEN** the change SHALL state the dependency or risk that was discovered, not merely the new
  position

#### Scenario: Documentation is kept in step
- **WHEN** the ladder changes
- **THEN** the documentation view SHALL be regenerated or edited in the same change

### Requirement: Forbidden roadmap patterns
The following SHALL NOT appear, and each SHALL be checkable:

- A milestone with a calendar date, a duration, or an assumed team size
- A milestone that finishes subsystems without assembling them into a runnable artefact
- An exit criterion that cannot be evaluated by running something
- A capability scheduled to reach Working before a prerequisite reaches Seed
- A retrofit-hostile invariant deferred past the milestone named for it
- A third-party library introduced before its engine-owned interface exists
- A second graphics backend started before the first passes a milestone gate
- Deferred scope removed from the roadmap without a change, or implemented without one
- A status claim in a document that the status record does not support
- A milestone gate disabled rather than fixed or explicitly superseded

#### Scenario: A proposal is checked
- **WHEN** a change proposes implementing a capability whose prerequisites are not seeded
- **THEN** it SHALL be flagged against this requirement, and either the prerequisite SHALL be
  seeded first or the roadmap SHALL be re-sequenced deliberately

### Requirement: The milestone gate, and when it may shrink
Every milestone SHALL end with an audit performed by an agent whose brief is to **disbelieve the
work**, not to confirm it. The suites have already run — every implementing agent reports its own
lint, format and test output — so the audit exists for a different question: **does anything claim
more than it checked?**

Six of the first six milestones answered yes, and none of the six findings was a defect in the
engine. Each was a gate, a default or a report that claimed more than it verified: a privacy
mechanism that could not see the field it was meant to redact; two modules reported green without
the lint gate being run; a ledger that broke the milestone it was checking; a gate left unpromoted
for an entire milestone; a delivered backend that defaulted off, so its sample rendered black and
exited zero; and three permanent gates red in continuous integration while every milestone ledger
reported green.

**Through M8 the audit SHALL be performed in full**: every ledger, a clean build of every profile
from empty, every gate run by hand, an adversarial pass that attempts to violate each invariant the
milestone establishes, and re-verification after any fix. M6, M7 and M8 carry the milestones the
risk register ranks highest, and they are the least affordable places to discover a claim late.

**From M9 the audit MAY be reduced** to the newest ledger run once, an adversarial pass on that
milestone's own invariants, and the records — provided both of these hold, and the reduction SHALL
be refused if either does not:

- continuous integration has actually executed, so that cross-platform and cross-configuration
  claims are verified by something other than an agent's reasoning, and
- the permanent gate set covers what the by-hand sweep would otherwise repeat.

**The adversarial pass on the current milestone's own invariants SHALL NOT be removed at any
milestone.** Judging what a *new* invariant's failure mode looks like is the part no accumulated
check can inherit, and it is what found the privacy leak and the black frame.

**Every audit finding SHALL be converted into an automated check where its shape admits one**, and
the conversion is the real path to a shorter audit: a finding that becomes a check is an audit step
that never needs performing again. Four shapes are already known and SHALL be checked rather than
re-discovered:

| Shape | The check |
|---|---|
| A closed milestone's gate left unpromoted | Fails when a closed milestone's gate is not in the permanent set |
| A delivered capability whose build option defaults off | Fails when a capability at Working has its `CY_*` option off |
| A criterion configured differently from the gate it stands for | Fails when a criterion's configuration differs from the job it represents |
| A suite that passes over nothing | Fails when a declared gate executes zero assertions |

#### Scenario: The audit is not reduced on schedule alone
- **WHEN** M9 is reached and continuous integration has still never executed
- **THEN** the full audit SHALL continue, because the reduction's premise is that something other
  than the audit is checking those claims

#### Scenario: A finding becomes a check
- **WHEN** an audit finds a class of defect that a check could detect
- **THEN** the check SHALL be built, and the audit step it replaces SHALL be retired with it

#### Scenario: New invariants are always attacked
- **WHEN** a milestone establishes an invariant
- **THEN** its audit SHALL attempt to violate that invariant directly, however small the audit has
  otherwise become

### Requirement: An inserted milestone takes a rung, not the end of the ladder
The roadmap SHALL permit a milestone to be inserted between two existing milestones without
renumbering those that follow, so that existing references stay valid. M5.5 was inserted between M5
and M6 on exactly this basis.

An inserted milestone SHALL occupy a **rung between its neighbours** in every mechanism that depends
on milestone order — not a position derived from its absence from a list. The flattened ledger
evaluator inherits "every milestone below this one whose gate is green", so a milestone whose rung is
wrong inherits the wrong set in both directions: it claims criteria that are not below it, and the
milestones that genuinely follow it do not inherit its own.

A milestone identifier that is not on the ladder SHALL be a configuration error reported by
`roadmap-test`, never a value that silently sorts to one end.

#### Scenario: An inserted milestone inherits its predecessors
- **WHEN** a milestone is inserted between two existing ones and a later milestone's ledger is
  evaluated
- **THEN** the later ledger SHALL inherit the inserted milestone's criteria, and the inserted
  milestone's ledger SHALL NOT inherit the later one's

#### Scenario: An unranked milestone is refused
- **WHEN** a ledger names a milestone that the ladder does not contain
- **THEN** `roadmap-test` SHALL fail and name the milestone, rather than the evaluator assigning it a
  position by default

### Requirement: The tier plan obeys the dependency rules, and a tool says so
A capability SHALL NOT be planned to reach **Complete** at a milestone earlier than the one at which
every prerequisite its specification names reaches **Working**, in the same way it SHALL NOT be
planned to reach Working before its prerequisites reach Seed. Both halves of that rule SHALL be
**checkable by a tool** rather than by review.

The check SHALL read the planned tiers from `docs/roadmap/capability-matrix.md` and the dependency
order from the specifications, and SHALL fail naming the capability, the prerequisite, and the two
milestones — so a plan that violates the rule is a build failure at the moment it is written rather
than a discovery at the gate that has to close it.

M6 is the evidence that review does not catch this. Two rows of its plan violated the rule and both
were found by hand at its closing gate: `rendering-geometry-and-resources` was planned Complete at M6
while its Skinning requirement reads the GPU pose world, which is `animation-and-skinning` at M8; and
`asset-import-pipeline` was planned Complete at M6 while its Virtual geometry cooking requirement
depends on `virtual-geometry`, at M7.

#### Scenario: A plan that completes before its prerequisite
- **WHEN** the matrix marks a capability Complete at a milestone earlier than one at which a
  prerequisite its specification names reaches Working
- **THEN** the check SHALL fail, naming the capability, the prerequisite and both milestones

#### Scenario: A deliberate exception
- **WHEN** the scope that depends on the prerequisite is deliberately excluded from that capability
- **THEN** the exclusion SHALL be recorded in the deferrals register and the check SHALL read it,
  rather than the rule being relaxed

### Requirement: The plan documents agree with each other
`docs/ROADMAP.md`'s per-milestone work table, the milestone column of
`docs/roadmap/capability-matrix.md`, that document's own milestone-load summary, and the milestone
ledger's expected tiers SHALL describe the same set of capabilities at the same tiers for a given
milestone, and the agreement SHALL be checked by a tool.

Three of the four disagreed about M5's scope — nine capabilities, sixteen, fourteen and fourteen —
and the disagreement was found by reading rather than by running. It recurred at M6: the roadmap's
M6 table listed eight capabilities where the matrix column listed eleven.

#### Scenario: The four sources disagree
- **WHEN** a milestone's work table, matrix column, load summary and ledger tiers do not name the
  same capabilities at the same tiers
- **THEN** the check SHALL fail, naming each disagreement and the two documents that hold it

### Requirement: A milestone blocked by its own spike is two milestones
A milestone SHALL NOT couple work that is demonstrable and architecturally settled to work that
depends on its own named risk spike succeeding. Where it does, it SHALL be split, so that the settled
half can close, be demonstrated and be built upon while the risky half is still being designed.

The test is the closing artefact: **if a milestone's artefact cannot be reached without its risk
spike succeeding, and some other coherent artefact could be reached without it, the milestone
contains two.**

This is not a rule about size. A large milestone whose parts share one risk is one milestone; a small
one whose visible half waits on an unrelated unknown is two.

#### Scenario: A settled half is blocked by a risky half
- **WHEN** a milestone advances capabilities that are settled and demonstrable, and also capabilities
  that depend on an unproven shared abstraction
- **THEN** it SHALL be split so the settled capabilities close on their own artefact, and the split
  SHALL be recorded as an insertion rather than a renumbering

#### Scenario: Shared risk is not a split
- **WHEN** every part of a milestone depends on the same spike
- **THEN** it SHALL remain one milestone regardless of its size, because splitting it would produce
  two milestones that cannot close independently

### Requirement: An inserted milestone's rung is checked, not assumed
An insertion SHALL add its identifier to the ladder's ordered milestone list in position, and a test
SHALL assert that the milestone below it inherits its criteria and that it inherits theirs.

M5.5's insertion did not, and `criteria.rung` answered with the length of the list, sorting its ledger
to the end of the ladder. That was harmless only because nothing sat above it; the next milestone to
close would have inherited the wrong set in both directions.

#### Scenario: An insertion is ordered
- **WHEN** a milestone is inserted between two existing ones
- **THEN** the flattened evaluator SHALL place it between them, and a test SHALL fail if it does not

### Requirement: A spike may resize a milestone as well as redirect it
A risk spike's finding SHALL be allowed to change a milestone's **size**, not only its design. Where
a spike establishes that the planned approach is unavailable and the available one is materially more
work, the milestone SHALL be re-scoped before it is built rather than after it fails to close.

This is the companion to the rule that a milestone blocked by its own spike contains two. That rule
catches a settled half waiting on a risky one; this one catches a milestone that was sized against an
approach the spike then removed. Both are discovered at the same moment — when the spike reports —
and both are cheaper to act on then than at the closing gate.

Re-scoping SHALL move whole capabilities, with their exit criteria, and SHALL NOT narrow a capability
in place. A criterion whose subject has been deferred SHALL move with its subject; leaving it behind
produces a check with nothing to check.

#### Scenario: A spike finds the approach costlier than planned
- **WHEN** a spike establishes that the planned approach cannot be taken and the available one is
  materially larger
- **THEN** the milestone SHALL be re-scoped before implementation begins, and the deferred scope
  SHALL be recorded on the ladder with its own artefact

#### Scenario: A criterion follows its subject
- **WHEN** a capability is deferred out of a milestone
- **THEN** every exit criterion whose subject is that capability SHALL move with it, rather than
  remaining as a criterion the milestone can satisfy vacuously
