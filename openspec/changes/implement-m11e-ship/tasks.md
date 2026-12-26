# Tasks: M11.e — Ship

Ordered. Section 0 is the spike and it runs first because **it decides whether sections 1 and 2
exist**: no toolchain file of any kind is in `cmake/`, no leg of `ci.yml` cross-compiles anything,
and `cmake/modules.cmake`'s own diagnostic says *"Supported: Linux, Windows, Darwin. Planned: iOS,
Android, visionOS, Web."* Scoping a mobile milestone against that without measuring it first is how a
rung arrives at its own gate with a deferral it could have declared on day one.

Section 6 is the sweep and it is last among the work because it cannot be scoped until the four rungs
above have closed. Sections 9 and 10 are the records and the gate, and **this gate is 1.0**.

**Section 5a is lettered rather than numbered, and deliberately.** It is scope moved here from M11.c
— the editor's material authoring front end, beside the `.cygraph` writing this rung was already
assigned — and `m11e.toml`'s criteria cite task numbers, so inserting a numbered section would
renumber the tasks those citations name. A letter keeps every existing number pointing where it
pointed.

## 0. The spike — can a hosted runner produce a mobile artefact at all?

- [x] 0.1 **Measure, do not assume**, across the four axes `design.md` §1 separates, for **one empty
      project and nothing else**: toolchain acquisition inside a job's time budget; `cmake` configure
      for one mobile ABI with every enabled dependency resolving; `cy::core` compiling and linking for
      that ABI; and a published artefact a person could install or load. A single "mobile does not
      work" is not a finding — the axis that fails is the finding, because it names whether the
      obstacle is the runner, the build system, or one of the seventeen integrated dependencies
- [x] 0.2 **State plainly what this host cannot answer**, through the ledger's own `requires`/`where`
      mechanism rather than as a sentence. This machine is Linux on x86-64 with one GPU vendor; there
      is no Apple toolchain, no Android device and no mobile runner in `ci.yml`. A criterion whose
      subject is a tiled GPU or an installed application reports **NOT EVALUATED** with a reason —
      never a pass. M9's `lockstep-cross-platform` is the shape and M10 used it twice
- [ ] 0.3 Commit the spike to `~/cyberdyne-spikes/m11e-mobile-spike/`, outside the repository as the
      seven before it were, and record its answer in `design.md` §1 so the rows that depend on it can
      read it without re-deriving it
- [x] 0.4 **Fire the contingency, or record that it did not.** If toolchain acquisition or configure
      fails, mobile becomes a **recorded deferral with a re-entry point**, this rung is the
      distribution and record rung, and `build-system-and-platforms` and `rendering-forward-clustered`
      are re-scoped through changes against their own specifications — `delivery-roadmap`'s *"a spike
      may resize a milestone as well as redirect it"* is the requirement that permits it, and the
      change lands **before** the rest of the rung proceeds
- **Answered by [`spike-m11e-mobile-artefact`](../spike-m11e-mobile-artefact/proposal.md).** All four
      axes cleared for iOS on a hosted `macos-26` runner, so the contingency did not fire. The
      artefact is kept running in `.github/workflows/mobile.yml` instead of a throwaway prototype,
      which is why 0.3 stays open: nothing was committed outside the repository, because the
      answer is a workflow rather than a decision. Design §1.1 records the four axes for iOS and
      Android. This host still cannot answer any of them: it is Linux, and every mobile result came
      from a hosted runner

## 1. Mobile targets and cross-compilation — `build-system-and-platforms` → C

**ANDROID IS DEFERRED TO M13, AND iOS IS THE MOBILE TARGET THIS RUNG SHIPS.**
The spike's four axes are measured for **one** mobile ABI, which is what 0.1 already says.
Android has no platform directory, no toolchain and no cross-compilation leg, and adding a
sixth platform is a rung's worth of work rather than a task's — so it goes to `M13 — After
1.0` by name, alongside `ml-inference` and `xr-support`, rather than being left implied by a
spike that measured one ABI. A deferral names a rung; this one names M13 (M12 became The Game
when the rung was split).


Contingent on section 0. Every task below assumes the spike cleared its axis; where it did not, the
task becomes a deferral with its three parts (§6.1) rather than a smaller version of itself.

- [x] 1.1 **A CMake toolchain file per target, documented, and there are zero today.** `cmake/` holds
      seven files and none of them is a toolchain. The requirement is *"cross-compilation through
      CMake toolchain files, with a documented toolchain per target"*, and *"SHALL not require the
      host and target to match"* — so the check is a cross-compile from the x86-64 host, not a native
      build on a runner that happens to match
- [x] 1.2 **One mobile platform ported**, implementing the porting surface the requirement enumerates:
      `Platform`, `DisplayServer`, an input backend, an audio backend, a graphics surface provider per
      enabled RHI backend, and packaging and deployment support — **under `platform/<name>/`, with no
      `#ifdef` in a shared file**, and requiring no change in `src/core/`, `src/ecs/`, `src/servers/`
      or `src/scene/`. M11.d proves that property against a second *desktop*; this is the first time
      it is asked of something that is not a desktop
- [x] 1.3 **`cmake/modules.cmake`'s "Planned" list gets shorter by at least one entry, or it does
      not and the diagnostic says which.** The list at line 317 is the build system's own statement of
      what it supports; a module manifest naming `android` builds nothing today and the diagnostic is
      where that is true or false
- [x] 1.4 **The seventeen dependencies, one mobile ABI.** SDL3 is how this engine opens a window on
      every target it has. Which of the seventeen has no mobile build is section 0.1's second axis and
      this is where the answer is paid for — vendored, replaced behind its engine-owned interface, or
      feature-gated off for that target with the capability it removes named
- [x] 1.5 A cross-compilation leg in `ci.yml` that builds for the mobile target on every pull request,
      so a change that breaks the port fails before merge rather than at the next release

      **Done by `complete-build-system-and-platforms`.** 1.1: `cmake/toolchains/linux-aarch64.cmake`
      beside the two iOS files, every target's toolchain documented in `cmake/toolchains/README.md`,
      and the check is the cross-compile the task names: the `cross-linux-arm64` job builds on an
      x86-64 runner and runs the unit suites under qemu (`cross-compile` gate). 1.2: `platform/ios/`
      (`implement-ios-platform-support`, verified on an iPhone 16). 1.3: the list is shorter by iOS,
      and the diagnostic and `just/targets.toml` now name Android's rung (M13) and say visionOS and
      Web are on none. 1.4: twenty-four dependencies now, not seventeen; `tools/deps/mobile_set.py`
      derives which are in the iOS build and which are gated off with the capability each removes,
      and `just maintenance-deps-check` holds the table in `cmake/toolchains/README.md` to it —
      none needed vendoring or replacing. 1.5: the leg is `mobile.yml` rather than a `ci.yml` job
      (it runs beside ci.yml rather than behind its `build` matrix), and it runs on every pull
      request now; the `mobile` gate and `tools/ci/check_workflows.py` refuse a paths filter on it.

## 2. The mobile pipeline — `rendering-forward-clustered` → C

**M11.d owns MSAA and multi-view; this rung owns the mobile differences and the row's tier.** Two
rungs, one row — `design.md` §2 — and the tier is not recordable until both halves are in.

- [ ] 2.1 The five differences the requirement names, each as a **declared property a check can read**
      rather than a documented intention: the depth prepass omitted by default, per-object light lists
      bounded per object rather than a cluster grid, tonemapping as a **subpass** so HDR colour never
      leaves tile memory, screen-space reflections and GI and subsurface scattering omitted, and
      memoryless attachments preferred for depth and MSAA targets
- [ ] 2.2 **Assert them on the null backend.** Every one of the five is a property of the render
      graph's own declarations — an attachment's memoryless flag, a pass's subpass membership, a
      culling mode, a pass set — and the null backend records every command and hashes the stream,
      which is the instrument M3's XR prerequisite checks already use for exactly this kind of
      structural question. This is what makes the row checkable without a phone
- [ ] 2.3 **And say what that does not prove.** The requirement's own scenario names the hardware:
      *"WHEN the mobile pipeline runs on a tiled GPU THEN the HDR colour attachment SHALL be declared
      memoryless and resolved to the swap chain within the same render pass."* On this host and on
      every leg of `ci.yml` that scenario reports **NOT EVALUATED** with its reason. `design.md` §4
      predicts this row is the demotion; if the gate judges that a row cannot be Complete while the
      scenario naming its hardware has never run, **the row is demoted to Working with the mobile half
      deferred and its re-entry point recorded**, which is what a demotion is for
- [ ] 2.4 **Compute workloads use the mobile backend too.** Package backend-native compute shaders
      for GPU skinning and GPU VFX, run both through Metal on a physical Apple GPU, and compare their
      outputs against the existing CPU reference paths. A forward-only mobile frame does not prove
      that compute-driven geometry or effects can ship on the platform.

## 3. The dependency set and attribution — `thirdparty-dependencies` → C

**This is the row this rung cannot finish by working harder** — `design.md` §2. Six to ten adoptions
are performed by M11.a, M11.b and M11.c against requirements on this row, and this rung records the
tier.

- [ ] 3.1 **Turn *"about half the intended set is not integrated"* into a list before anything is
      scoped.** The intended-set table names roughly forty-two libraries; `deps/manifest.toml` carries
      **seventeen** `[[dependency]]` entries, one of which (`eigen`) is a transitive dependency of
      ONNX Runtime rather than a table entry. Sixteen of the table's entries are declared. The
      difference is the scope, and it is longer than the phrase suggests
- [ ] 3.2 **Each un-integrated entry ends in one of three states and none of them is silence**:
      integrated; removed from the intent through a change against this specification with the reason
      recorded; or deferred with a re-entry point. *"Where a table entry is marked to evaluate, the
      requirement is the capability, not the library"* is already the specification's own escape for
      **ACL** and the **QUIC or reliable-UDP** row, and it is the honest route for others — but it is
      a change, not a reading
- [ ] 3.3 **A manifest entry is not an integration, and `steam_audio` is the proof.** It has carried a
      complete entry since M8.c — version, tag, commit, licence, interface, scope, justification — and
      `-D CY_AUDIO_STEAM_AUDIO=ON` does not configure, because upstream's CMake calls
      `find_package(PFFFT)`, `find_package(IPP)` and `find_package(FFTS)` and the manifest provides
      none of them. **The criterion for this row counts what fetches, builds and links — not what is
      declared.** Closing it is M11.a's task; counting it honestly is this one's
- [ ] 3.4 **The runtime attribution API, which does not exist.** The requirement: *"The engine SHALL
      ship a complete attribution document generated from the manifest, and SHALL expose it at runtime
      so games can display required notices without assembling them manually."* `THIRD_PARTY.md` is
      generated and the runtime half is absent — nothing in `src/` outside `cy::core::memory`'s own
      unrelated `MemoryAttribution` answers to the word
- [ ] 3.5 **It reports exactly what is linked into *that* build, which is the half a generated
      document cannot do.** A build with `CY_AUDIO_STEAM_AUDIO` off SHALL NOT list Steam Audio; a
      build with `CY_ML_ONNXRUNTIME` off SHALL NOT list ONNX Runtime **or Eigen**, which is in the
      tree only because ONNX Runtime reaches it. A test that runs the query with the option on and off
      and requires the two answers to differ is the check; one that only runs it on is not
- [ ] 3.6 **The runtime footprint requirement, checked rather than asserted**: Slang, SPIRV-Cross,
      texture encoders, mesh processing, UV unwrapping, the glTF and FBX parsers and Recast generation
      are **tool-time only**, and a shipped game containing any of them is a failure the attribution
      query can now see

## 4. Distribution — versioned release recipes and artefacts

- [x] 4.1 **`release-version`, `release-changelog`, `release-artefacts` and `release-publish` stop
      refusing.** All four are `_not-implemented` stubs naming *"M12 — build-and-packaging"*, and
      **there is no M12**: `record.MILESTONES` is fifteen entries ending at `m11`. M11's exit criteria
      include *"Version, changelog and artefacts are produced by the release recipes"*, so a stub is
      a failing exit criterion and not a deferral
- [x] 4.2 **Distribution artefacts, as the requirement enumerates them**: the editor application,
      runtime libraries for embedding, the C ABI headers and ABI description, the `CyberdyneKit` Swift
      package, runtime templates per platform and configuration, and the tools — build service,
      cooker, packager, shader compiler. **Names encode platform, architecture, configuration and
      version**, and every produced build carries `build-and-packaging`'s provenance record
      - **Done by PR #155** (`add-shipping-packages`): signed, chunked, self-contained artefacts per
        desktop target
- [ ] 4.3 **One execution path.** *"WHEN the same build is produced from the editor and from the
      command line THEN both SHALL drive the same service, graph, and cache, and produce identical
      artefacts"* — which is a byte comparison between two artefacts, and therefore a criterion that
      can fail
- [ ] 4.4 **Downloadable content and distributed execution, if M11.d has not carried them.**
      `build-and-packaging` is M11.d's row and its proposal predicts it may demote exactly this half;
      `docs/roadmap/risks.md` already lists distributed build execution as deferred to *"M11 or
      later"* with the derivation graph as the seam held open. **If it arrives, it arrives with the
      reason that demoted it** — `design.md` §2 — and it ends Complete or deferred with three parts,
      never as a row that quietly changed owner
- [ ] 4.5 **A check that a refusing recipe names a rung that exists and has not closed.** Three
      classes are live on this tree: the four release stubs name **M12**, which is not on the ladder;
      `build-shaders` names **M3**, which closed eight rungs ago while `slangc` is integrated and 26
      `.slang` modules are in the tree; and `maintenance-clean` names task **"2.1.5"**, which is not a
      milestone at all. The same defect was found and corrected **by hand, in one file** at
      `just/content.just` line 149 — which is why this is a check rather than a fourth edit.
      **`build-shaders` and `maintenance-clean` belong to `developer-workflow-and-just`, M11.d's row**;
      correcting a stale label is a one-line edit and is not this rung absorbing that capability.
      *Re-read at M11.d's records phase*: the four release recipes stopped refusing with 4.1 and
      `build-shaders` refuses nothing; **`maintenance-clean` still names "2.1.5"**, and
      `m11d:developer-workflow-recipes` now fails naming it (5b.4)

## 5. The full continuous-integration matrix

- [ ] 5.1 **M11.a builds the first job that compares two legs; this generalises it and does not
      rebuild it.** `ci.yml` runs `linux-arm64`, `macos-arm64` and `windows-arm64` beside their
      x86-64 siblings in two matrices and **nothing compares or combines them**. Two jobs that each
      define what a leg is would be two definitions that drift
- [ ] 5.2 The requirement's own list, on every pull request: build all supported platforms in
      `Development` and `Shipping`, run the test suites, run static analysis and formatting checks,
      verify the ABI baseline, verify generated code is current, and **produce a licence report** —
      which section 3.4's attribution query is now able to generate rather than assemble
- [ ] 5.3 The nightly half: sanitiser builds, longer suites, and **performance benchmarks with
      regression detection reported with the commit range**, so a regression is bisectable rather than
      merely noticed
      - PR #161 runs the sanitisers and the ledger nightly on hosted runners; benchmark regression
        detection with a commit range is still open (`testing-and-quality`, Performance benchmarks)
- [ ] 5.4 The mobile leg from 1.5 joins the matrix, or the matrix records its absence as part of the
      mobile deferral rather than being quietly one leg short

## 5a. Inherited from M11.c — the editor's material authoring front end, beside the `.cygraph` writing it depends on

**Lettered rather than numbered so that `m11e.toml`'s `source` fields, which cite task numbers, keep
citing the same tasks.**

**WHY THIS IS HERE AND NOT IN M11.c.** M11.c's spike ran its rung's whole authoring path and junction
1 — AUTHOR — came back **REFUSED**: `SpecialisedEditors::open(Domain::Materials)` returned *"this
build declares no authoring vocabulary for materials"*. Behind that refusal was not a fix but three
pieces in two languages — a node-type vocabulary in Rust, a material document and its on-disk form,
and a `lower_material` in `src/graph/` — which M11.c's proposal costed as one line of one task.
**M11.c built two of the three and the third was already this rung's**:
`editor/crates/cy-editor-interface/src/specialised/graph.rs` assigned **writing `.cygraph` from Rust
to M11.e** before M11.c started, and gave the reason — *"a second writer of a canonical format is a
second format the day the two disagree about a float"*. M11.c design.md §1.3c records the move.

**WHAT ARRIVES ALREADY BUILT, so this section adds a front end rather than a vocabulary**:
`src/graph/material/`'s 25 node types (one per `GraphOp` plus `material.output`, asserted equal to
`"material." + graph_op_name(op)` by `unit.graph_material`); `Domain::Materials => MATERIAL_NODES`
and `specialised/material.rs`'s pins, without which `GraphCanvas::connect` refuses every wire; and an
**interchange** the editor writes and `cy_material author` canonicalises through the engine's own
`write_graph`, so there is exactly one writer of `.cygraph` today and it is the engine's.

**AND WHAT ARRIVES AS A CAPTION THIS RUNG CAN MAKE OBSOLETE.** M11.c's beauty shot was authored
through the tooling that exists rather than through a material graph editor: its three materials are
placed and wired on the editor's authoring MODEL by `cy-author-material`, a binary in the editor's
own workspace — not by a person at a window and not over the control socket.
`m11c:the-shot-does-not-overclaim-the-editor` asks `cyberdyne-editor --list-commands` for the
registry and **goes RED the day a `material.*` command appears in it**. So task 5a.1 below breaks a
green criterion on another rung's ledger by succeeding, and the caption in
`docs/design/beauty-shot.md` is owed an update in the same change. That is the criterion working, not
failing, and it is named here so that whoever lands 5a.1 is not surprised by it.

**Superseded ownership:** tasks 5a.1–5a.3 are now specified and implemented incrementally by
`expose-material-graph-services`. That change replaces editor-side compiler knowledge and specialised
control-socket commands with one versioned service contract over the C ABI and live protocol. These
entries remain unchecked historical requirements until that change is complete; they MUST NOT be
implemented independently here. Task 5a.4 remains separate because VFX GPU lowering is explicitly
outside the first material vertical slice.

- [ ] 5a.1 **SUPERSEDED by `expose-material-graph-services`: `material.*` commands in
      `cy_editor_services`' registry**, so a material can be authored
      over the control socket the way `samples/08a-authoring` authors a scene. There are none today —
      measured, not assumed: `cyberdyne-editor --list-commands` prints the registry and no entry
      begins `material.`. Until they exist a person at a window cannot place a material node, and the
      only thing that can is a program linking `cy-editor-interface` directly
      - [ ] **The criterion is the round trip and not the listing.** A registry entry that no canvas
        honours is the same shape of defect as a catalogue with no pins. What has to go red is a
        command sequence that places and wires the shot's own material and produces the committed
        `.cygraph` — the file `m11c:materials-are-textures` already regenerates and compares
        byte for byte, so the comparison exists and only the driver is new
      - [ ] **Update `docs/design/beauty-shot.md` and M11.c's `the-shot-does-not-overclaim-the-editor`
        in the same change**, because that criterion is written to fail the moment this lands. Its
        `describe` says so in its own words. **Do not weaken it to keep it green** — the honest edit
        is the caption, which stops being an admission and becomes a record of how the shot was
        authored on the day it was authored
- [ ] 5a.2 **SUPERSEDED by `expose-material-graph-services`: the material graph front end, and the
      stage comparison that has been waiting for one.**
      M11.c task 1.3 asked that *every lowering stage `cy_material compile` prints be reachable
      through the editor's front end, and the two agree on the same graph*. The engine half is done —
      `stages.h`'s five stages, `dump_graph`/`dump_module`, `cy_material compile --stages`,
      `attach_backend_stage` — and the comparison there runs the command line against a second caller
      of the same list, which is a stand-in and is labelled one. **The front end is the missing
      operand.** `material-compiler`'s *"Node previews use the real compiler"* and `shader-system`'s
      *"Visual material editor"* are the same absence read from two sides
      - [ ] **The check compares two answers, not one answer against a fixture.** The stage list and
        each stage's output that the front end obtains, against `cy_material compile --stages` for
        one committed graph, red when they diverge. A fixture of expected stage names would agree
        with a front end that had stopped asking the compiler
      - [ ] **`src/rendering/material/src/preview.cpp`'s refusal is the negative control and it
        already exists.** `m11c:material-node-previews` mutates it: delete the one-statement guard
        and a preview is attempted with no compiler behind it. A front end that draws a thumbnail
        when the compiler is gone is the defect both rows' requirements name, and the control for it
        is written and proven red
- [ ] 5a.3 **SUPERSEDED by `expose-material-graph-services`: writing `.cygraph` from Rust — the
      assignment this section is named after — is a
      decision to make, not a feature to add.** `specialised/graph.rs` forbids a second writer of the
      canonical format and gives the reason. The interchange M11.c built is one answer and it may be
      the right one permanently: the editor writes a source, the engine owns what it becomes, the way
      M8.a chose for `.cyprim`. **If that is the answer, say so and retire the comment's "M11.e"
      rather than leaving a rung pointer that outlived its rung**; if it is not, the round trip needs
      a digest comparison against the engine's writer before any Rust-written file is committed
- [ ] 5a.4 **And the VFX half is the same shape and is NOT silently included here.**
      `Domain::VfxGraph::node_types()` is still the empty slice and
      `SpecialisedEditors::open(Domain::VfxGraph)` refuses exactly as `Domain::Materials` did. M11.c
      fixed one of that pair and demoted `vfx-system` to Working for the other, so the row arrives at
      section 6's sweep **with the reason that demoted it** and is settled there — Complete or
      deferred with a re-entry point — rather than absorbed into this section. The engine-side
      vocabulary a VFX catalogue would need does not exist either, which is what makes it a row for
      the sweep and not a front end for 5a.2

## 5b. Inherited from M11.d — what the desktop rung did not finish, each with its defect

**Lettered for the reason 5a is.** Written by M11.d's records phase (its task 9.5), in the shape
M8.a, M8.c and M10 handed their next rung its entry: each item names the unchecked work and the
DEFECT, not the intention. M11.d.5 sits between the two rungs and owns `rhi-and-render-graph`'s
Complete cell; items whose subject is that row are routed there and are listed here only so this
rung's sweep does not find them unannounced. **M11.d had not closed when this was written** —
`implement-m11d-desktop` tasks 7.5, 9.3, 9.4, 10.1 and 10.3 were open — so its close phase
re-reads this list against its own ledger run, deletes what it finished, and adds what it found.

- [x] 5b.1 **The nine rows' Complete cells have no requirement map behind them.** Measured with
      `just quality-requirements` at M11.d's records phase: **0 of 98** requirements mapped to a test,
      a gate or a recorded exemption across `testing-and-quality` (12), `developer-workflow-and-just`
      (15), `core-assets-and-io` (10), `core-jobs-and-concurrency` (16), `core-memory-and-containers`
      (16), `ecs-core` (12), `engine-architecture` (10) and `core-platform-abstraction` (7);
      `build-and-packaging`'s 19 moved here with the row (5b.2). **No task in M11.d's list writes
      the entries**: its task 6.3 read five of the rows requirement by requirement into their
      READMEs, which is the reading and not the map. What the readings say, so the sweep starts from
      them rather than from nothing:
      - `ecs-core` (`src/ecs/README.md`) — 12 of 12 satisfied; the only one of the nine whose
        reading supports Complete, and **its twelve entries were written by that same records
        phase**, so it is 12 of 12 mapped and the other 86 are what this item carries
      - `engine-architecture` (`src/runtime/README.md`) — `Server architecture` **partial since M2**
      - `core-jobs-and-concurrency` (`src/core/jobs/README.md`) — `Frame pacing and synchronisation
        points` and `Concurrency diagnostics` partial
      - `core-memory-and-containers` (`src/core/memory/README.md`) — `Memory diagnostics` partial
      - `core-assets-and-io` (`src/core/assets/README.md`) — `Package format` (the two encryption
        flags) and `File and directory access` (behind `CY_ASSETS_POSIX_IO`) partial, `Compression
        and cryptography` unmet in part
      - `core-platform-abstraction`, `testing-and-quality`, `developer-workflow-and-just` — **never
        read requirement by requirement**
      Under M11.c task 3.5's rule an `exempt:m11e` entry is a deferral to this rung, so every row
      above whose map needs one arrives in section 6's sweep with that partial as its reason, and
      `m11d:core-rows-at-complete-grade` and `m11d:roadmap-tiers` stay red until the map is written.
      **RECEIVED, M11.d task 10.4a**: M11.d's full ledger read 12 of the six core rows' 71 mapped,
      all `ecs-core`'s, and the owner moved the Complete cells of `core-assets-and-io`,
      `core-jobs-and-concurrency`, `core-memory-and-containers`, `engine-architecture` and
      `core-platform-abstraction` here: `m11e.toml`'s `roadmap-tiers` expects them, the matrix
      carries them under M11.e, and `m11d:core-rows-move-to-m11e` holds the move. Their 59 entries,
      with the partials above as `exempt:` reasons where the code is not finished, are this item's.
      `ecs-core`, `testing-and-quality` and `developer-workflow-and-just` stay M11.d's
      **SWEPT, change `sweep-core-rows`**: the five rows' 61 requirements are each answered by
      a case, gate or criterion whose mutation in `evidence/falsification.txt` the case kills, or
      by an `exempt:m11e` entry naming what is unmet and the case that would observe it. The map
      is complete and **the five stay Working**: every row keeps at least one exemption
      (`engine-architecture` 4, `core-jobs-and-concurrency` 3, `core-memory-and-containers` 2,
      `core-assets-and-io` 3, `core-platform-abstraction` 6), so under task 3.5's rule none is
      Complete. Their `roadmap-tiers` expectations stay until the 1.0 record names each as a
      deferral with its re-entry point
      - **Done by PR #165** (`sweep-core-rows`): every requirement of the five rows is mapped or exempted
- [ ] 5b.2 **`build-and-packaging` — already received, restated so the reason travels with it.**
      M11.d task 7.6 moved the Complete cell here (`m11d:build-and-packaging-moves-to-m11e` holds
      both halves of the move) and task 4.4 above receives it: downloadable content needs a SIGNED
      package set and nothing in `core/crypto` signs; distributed execution needs remote workers; the
      reproducibility bundle `samples/11-ship/ship.py` writes and verifies is archived by no CI step;
      and symbol splitting is proved on ELF only — Mach-O (`dsymutil`) and PE/PDB are refused by name
      because this host cannot produce them (M11.d task 7.5)
- [ ] 5b.3 **`rendering-forward-clustered` — the desktop half is done and is not re-opened here.**
      MSAA through the graph's attachment model and multi-view by capability are M11.d's
      (`m11d:msaa-through-the-graph`, `m11d:multiview-by-capability`, both proven against a built
      tree); section 2's mobile pipeline differences are what is left of the row's Complete cell,
      and `m11d:forward-clustered-desktop-floor` holds the row at Working until then
- [x] 5b.4 **`maintenance-clean` still refuses naming task "2.1.5"**, which is no rung at all
      (`just/maintenance.just:22`). It is `developer-workflow-and-just`'s — M11.d's row — and the
      third of the three stale refusals task 4.5 found; `build-shaders` and the four `release-*`
      recipes no longer refuse. `m11d:developer-workflow-recipes` now fails naming the line, so the
      row cannot be recorded Complete over it at M11.d; if M11.d closes without the one-line fix, 4.5's
      check receives it. **M11.d fixed the label**: the recipe now refuses naming **M11.e**, whose
      sweep implements it, and `tools/ci/test_recipes.py`'s *"a refusing recipe names a rung that
      exists and is open"* — which is 4.5's check, run on every pull request — fails on a refusal
      naming no rung or a rung whose gate is green. `answer-one-zero-core-tooling` implements
      it: named components, sizes, a confirmation, and nothing git tracks
- [ ] 5b.5 **The shipped frame's two swapchain-boundary hazards** (M11.d section 8):
      `SYNC-HAZARD-PRESENT-AFTER-WRITE`, one per frame, removed by giving `access.cpp`'s `Present` row
      `Stage::AllCommands` (measured, then reverted, because that row is the render graph's own
      vocabulary), and `SYNC-HAZARD-WRITE-AFTER-READ` against `PRESENT_ACQUIRE_READ`, which neither
      the acquire semaphore's wait stage nor importing the image as `Presentable` moved. Both are
      `rhi-and-render-graph`'s and so **M11.d.5's**; `cy_sample_ship` exits 3 over them and
      `m11d:ship-sample-on-desktop` is red while they stand — re-measured at M11.d's records phase
      on HEAD `23ad643`: 60 errors per 30-frame leg, both legs, identical
- [ ] 5b.6 **The stub platform's default user mount is a relative path that must already exist.**
      `StubPlatform::user_mount_` is `"stub-user/"` (`platform/stub/include/cy/platform/stub_platform.h`)
      and nothing calls `set_user_mount()`, so `cy_sample_empty --platform stub` fails startup with
      *"the trace file could not be created (Io)"* in any directory without that folder. The
      porting-surface proof this rung's mobile target repeats (proposal §What Changes) inherits it:
      default it to a directory the platform creates, or make the refusal name the path it wanted
- [ ] 5b.7 **Nothing persists the pipeline cache across runs.** Metal gap 6 changed both calls to
      take a path and `integration.rhi_pipeline_cache` round-trips it, but no caller above
      `src/backends/rhi/` saves or loads one — the requirement the calls serve is unimplemented, which
      a signature change does not fix (`metal_gaps()`'s own row says so). `rhi-and-render-graph`,
      M11.d.5
- [ ] 5b.8 **The RHI has no device-class query.** `DeviceCapabilities` answers `device_name()` and
      `driver_version()` and nothing that says discrete, integrated or software, so the ship card and
      `render.golden_backends` classify a device from its identity (M11.d tasks 7.3 and 8.3). Any
      claim this rung makes about a mobile GPU names the device the same way until the capability
      exists — M11.d.5's row
- [ ] 5b.9 **A dead duplicate header tree redefines a public class.**
      `src/core/assets/include/cy/core/assets/hot_reload.h` declares a second, differently-shaped
      `cy::assets::FileWatcher` beside `watch.h`'s; `src/hot_reload.cpp` and its test are compiled by
      nothing, and its one includer is a dead tree under `src/backends/shader/include/cy/shader/`.
      Not a live bug, and an ODR violation the day anything includes it. Both trees go in one change
      (`src/core/assets/README.md`, M11.d's reading of `core-assets-and-io`)
- [ ] 5b.10 **What the acceptance scenarios say they do not exercise** (M11.d task 7.2), on each
      test's own output: world streaming and network authority (strategy stress), networking and
      prediction (control handover), connections, replication and world streaming (headless server).
      They are `networking-and-replication`'s and `world-partition-and-streaming`'s claims, read by
      section 6 — not a gap in the scenarios

## 6. The sweep — every remaining row Complete, or deferred with a re-entry point

**This rung is the only one on the ladder permitted to record a deferral**, and that permission is
what makes 6.1 mandatory rather than advisory.

- [x] 6.1 **Every deferral carries three things, and one with fewer is refused**: what is unmet, read
      requirement by requirement against the tree at the gate rather than against the scope statement
      written before the work; **why** — a measurement or a decision, named, because "ran out of
      milestone" is a schedule and not a reason; and **the condition that brings it back**, a state of
      the world rather than a date. `docs/roadmap/risks.md` already carries eleven deferrals in
      exactly this form and this rung extends that table rather than starting a second list
      - **Done by PR #164** (the register and `one_zero.py`, which refuses a deferral missing any part)
        **and `implement-m14-breadth`** (the forty deferrals of the approved triage, re-entering at
        M12 or M14); extending `risks.md`'s table is task 9.5
- [x] 6.1a **`navigation` AND `physics` ARE SWEPT FIRST, AND THEY ARE NAMED HERE BECAUSE THE GAME
      STANDS ON THEM.** Both report **0 of 16 requirements** mapped to a test, a gate or a recorded
      exemption, and in both cases the tests largely already exist — `navigation`, `navigation_build`,
      `navigation_crowd`, `navigation_fields`; `physics_jolt`, `physics_bridge`, `physics_teardown`,
      `physics_simulation`. So this is connecting evidence to requirements, not writing subsystems,
      which is the cheapest sweep work on the ladder and the highest-value.
      - [x] The rows are on the critical path of the RTS this engine is about to be used for:
        `navigation` carries A* with a funnel, Recast/Detour navmesh build, hierarchical queries,
        crowd avoidance, and flow fields whose own header claims **"20,000 agents ordered to the same
        destination"** guided by one field — which is the select-200-units-and-right-click problem
        stated exactly. `physics` carries fixed-step integration, collision filtering, queries and a
        character controller
      - [x] **`physics`' fixed-step integration is load-bearing for lockstep determinism.** An RTS
        desyncs if it drifts, and it is currently a requirement nothing maps. Sweep it before the
        game depends on it rather than after
      - [x] **Expect mappings that do not observe their requirement.** M11.c mutation-tested 27 of its
        own and **5 survived** the deletion of the behaviour they named. A mapping is not done when it
        is written; it is done when the behaviour has been deleted and the case went red
      - [x] Neither row may be recorded Complete on a count alone: `quality-requirements` reporting
        16 of 16 is the floor, and the mutation evidence is the claim

- [ ] 6.1b **Implement the navigation and physics specifications behind the sweep.** The
      requirement map is an inventory, not completion of behavior. Replace each `exempt:m11e` in
      these two rows only after a named case observes the complete requirement, and repair mapped
      cases that survive deletion of the behavior they claim to observe.
      - [x] Route agents, meshes, obstacles, and queries through independent navigation worlds;
        implement volume navigation through the shared query contract.
      - [x] Accept 2D collision polygons and tilemap chunks through planar navigation and rebuild
        only the changed chunk.
      - [x] Expose navigation debug geometry and query, repath, and rebuild measurements.
      - [x] Map the declared constraint vocabulary to the Jolt solver, including limits, motors,
        breaking, and the capability-gated kinds.
      - [x] Integrate supported soft bodies, vehicles, and ragdoll activation and blending with
        animation, and keep unsupported capabilities explicit.
      - [x] Apply authoritative water buoyancy forces and torque through the physics interface,
        and verify a floating body pitches under multi-point swell.
      - [x] Expose every physics debug view and the step-phase timing breakdown.
      - [x] Mutation-check the repaired mappings, run the affected suites in both physics backend
        configurations, and update the module documentation and requirement map.
      - [x] Re-read every requirement of both rows clause by clause
        (`sweep-navigation-physics`). Twenty-six mappings are kept and each one's case went red
        when its behaviour was deleted. Seven requirements have an unbuilt clause and are
        `exempt:m11e` again, each naming the case that replaces the exemption: navigation's
        runtime mesh updates on job workers, cell-lifecycle streaming, the parallel crowd (local
        avoidance and crowd simulation) and field-to-cost mappings, and physics' ECS collision
        channels and callbacks and the `CharacterBody` bridge. Writing the moving-platform case
        found the inherited-velocity policy overwritten in `CharacterController::move()`; it is
        fixed with a regression case. This parent task stays open until those seven are built.
      - PR #162 swept both rows; at the sweep the two parallel-crowd requirements (local avoidance
        and crowd simulation) were deferred to M12, so five of the seven remain to build here

- [x] 6.2 **Each row demoted by a rung above arrives with the reason that demoted it.** Six are named
      in advance — `save-and-persistence` and `audio` (M11.a), `ml-inference` and `swift-scripting`
      (M11.b), `rendering-culling-and-lod` (M11.c), `build-and-packaging` (M11.d) — and an unknown
      number are not. **A row that arrives with no reason is a row that has to be finished, not
      recorded**
      **SWEPT, change `sweep-save-audio-swift-culling`**, for four of the six:
      `rendering-culling-and-lod` stays **Complete**: its nine mappings are each killed by a
      mutation in `evidence/falsification.txt`. `save-and-persistence`, `audio` and
      `swift-scripting` stay **Working**. Each of their kept mappings is mutation-proven, and every
      mapping whose case observed only part of its requirement is now an `exempt:m11e` entry naming
      the unbuilt clause and the case that replaces it. That leaves 8, 10 and 10 exemptions
      respectively
      **SWEPT, change `sweep-rendering-core-rows`**, the first batch of rendering rows:
      `rendering-architecture`, `rendering-forward-clustered`, `rendering-lighting-and-shadows` and
      `rendering-geometry-and-resources`, 56 requirements. The 26 kept mappings are each killed by
      a mutation in `evidence/falsification.txt` (shader mutations regenerate SPIR-V and run on a
      device). Every mapping whose case observed only part of its requirement is now `exempt:m11e`
      with its re-entry case: 13, 7, 5 and 5 exemptions. All four stay **Working**
      **SWEPT, change `sweep-rendering-post-temporal`**: `temporal-rendering` and
      `rendering-post-processing`, 25 requirements. The 14 kept mappings are each killed by a
      mutation in `evidence/falsification.txt`. One temporal framework, post volumes, quality
      scaling, ambient occlusion, volumetric fog and depth of field are `exempt:m11e`, each with
      its re-entry case: 3 and 8 exemptions. Both stay **Working**
      **SWEPT, change `sweep-rendering-gi`**: `rendering-global-illumination`, 30 requirements.
      21 kept mappings are killed by a mutation in `evidence/falsification.txt`, five keep the
      proof of the change that added them, and the sky term keeps its criterion. Skinned geometry
      from the GPU pose world, area lights in the bake, and adaptive or hand-placed probes are
      `exempt:m11e` with their re-entry cases. The row stays **Working**
      **SWEPT, change `sweep-shader-system`**: `shader-system`'s ten `test:` mappings are each killed
      by a mutation in `evidence/falsification.txt`; the gate and the three M11.c exemptions stand.
      The row stays **Working**
      **SWEPT, change `sweep-editor-authoring`**: `editor-documents-and-transactions`,
      `editor-rust-application` and `project-and-plugins` move to **Complete** with no exemption. The
      distinct-worlds requirement is answered by `integration.editor_worlds`, the forbidden patterns
      by an audit with a failing fixture per pattern, and the new by-name component commands by the
      game-author loop test
      - **Done by PRs #166, #171, #174 and #165** (the sweeps above), **#164** (`ml-inference` deferred
        to M13) and **`implement-m14-breadth`** (`build-and-packaging` deferred in part to M14)
- [ ] 6.3 **A second demotion of one row is a finding about the plan, not about the schedule.** M10's
      `design.md` §4 wrote that rule down in advance and `save-and-persistence` is what it caught. Any
      row reaching this rung having been demoted twice is re-scoped through a change against its own
      specification before it is recorded either way
      - **`save-and-persistence`: re-scoped by `close-save-and-persistence-one-zero`**, which adds
        scenarios to five of its requirements, builds them, and records the row at Working with its
        M14 deferral (the save journal shared with the editor, and a server database backend)
- [x] 6.4 **The 1.0 record is a criterion, not a document.** `m9:record-matches-plan-history` is the
      lesson: four rows' Working tier is claimed by a matrix column and evaluated by **nothing**,
      because the only `expect_tiers` entry naming any of them expects `seed` and `_check_tiers`
      treats an exit tier as a **floor**. So the check reads the record and the deferral list and
      **fails naming any row that is neither Complete nor deferred with all three parts** — it goes
      red today, on 66 rows, which is what makes it a criterion
      - **Built by `add-one-point-oh-record`.** `just roadmap-one-zero check` reads the status
        record, the deferral register `docs/roadmap/deferrals.toml`, the requirement map and every
        ledger. It names each row and each requirement short of 1.0, and an exemption to M11.e
        counts as unanswered. At its introduction it named 67 rows and 312 requirements
- [ ] 6.5 **`delivery-roadmap` → Complete**, which is the row that cannot close before the sweep does
      and therefore closes last by construction

## 7. `xr-support` — the deferral restated, and the one seam that is half open

- [ ] 7.1 **The three prerequisite checks still pass on the day 1.0 is recorded.** They are
      `tests/render/test_xr_prerequisites.cpp`, running on the null backend since M3 through
      `m3:xr-prerequisites`: two views are **one** submission of the geometry, the frame's inputs are
      **arguments** rather than a clock, and the view reaches submission **through memory** rather
      than through a re-recorded command
- [ ] 7.2 **And one of the three is half open, which the record already says and no check reports.**
      `m3.toml`'s own note: *"THE XR FRAME-TIMING SEAM IS HALF OPEN ... The half that is NOT open is
      `cy::Runtime::tick()`, which takes no predicted display time, so a host cannot yet tell the
      engine when a frame will be displayed."* At 1.0 that is resolved deliberately — either `tick()`
      accepts a predicted display time, or the partial closure is recorded as a decision with its cost
      through a change against `xr-support`. **A seam check reporting green over a half-open seam is
      worse than no check**, and it is the only prerequisite this rung has to do anything about
- [x] 7.3 **`xr-support` stays deferred, and its re-entry is now a RUNG rather than a date** — **M13**,
      prerequisites held open. *"After 1.0"* named no rung anything could act on; `M13 — After
      1.0` carries a ledger, a gate, a floor and a change directory, which is what
      `delivery-roadmap` requires of a deferral. This is a decision restated, not a row skipped, and it is the
      one row of seventy-six that reaches 1.0 without a Complete cell
      - **Done by PR #164** (`add-one-point-oh-record`): the deferral in `docs/roadmap/deferrals.toml`
        re-enters at `m13`

## 8. The artefact — `samples/11-ship`, and the 1.0 record

- [ ] 8.1 **`samples/11-ship` on every supported target from a single recipe.** `samples/` holds
      fifteen entries and none of them is a packaged project. M11.d builds the desktop half; this rung
      adds the mobile target if section 0 cleared it, and records its absence with a re-entry point if
      it did not
- [ ] 8.2 **Built, cooked, packaged and launched** — four verbs, and *packaged* and *launched* are the
      two this project has never done. A recipe that produces a package nobody installed is a build
      claim wearing a ship claim's name
- [ ] 8.3 **Capture it.** The rule since M8.c holds: anything with a visible result gets an image
      under `docs/design/images/`, a diagram is labelled one, and **a picture of the application
      running on the target platform is the only evidence that distinguishes a cross-compile from a
      port**. Where no device exists to photograph, that is recorded rather than substituted
- [ ] 8.4 **The 1.0 record itself**: seventy-six rows, each Complete or deferred with a re-entry
      point, the status record, the capability matrix and the fifteen-plus ledgers agreeing, and **the
      statement of what 1.0 is and what it is not** — which capabilities are complete, which are
      deferred, and what a person adopting this engine should and should not expect of it

## 9. Records and gates

- [ ] 9.1 Write `tools/roadmap/milestones/m11e.toml`; declare `milestone-m11e` in `gates.toml` and
      raise `selftest.MINIMUM_CRITERIA`. **The rung `m11e` itself is placed on `record.MILESTONES` by
      M11.a's split change**, not by this file — `delivery-roadmap`'s *"a milestone identifier that is
      not on the ladder SHALL be a configuration error reported by `roadmap-test`"* is what would
      catch it if it were not
- [ ] 9.2 **There is no `m12-open` criterion, and the absence is declared rather than left.** Every
      rung since M8.c has closed by opening the next one — `m8c:m9-open`, `m9:m10-open`,
      `m10:m11-open`, each a double-star glob over `openspec/changes/`. **This rung has no next rung**,
      and what replaces that criterion is 6.4's 1.0-record check plus an explicit note in the ledger
      saying why no `*-open` criterion exists here, so a reader does not read the absence as an
      omission
- [ ] 9.3 Update `status.yaml`, `capability-matrix.md`, `ROADMAP.md` and `dependencies.md`, and run
      the plan-consistency checks over them. **`ROADMAP.md`'s M11 row and exit criteria are the scope
      statement this ladder implements**, and its eight exit criteria are spread across five rungs; at
      this gate every one of them is answered or deferred
- [ ] 9.4 Move `ci.yml`'s milestone job to `m11e` in the same commit that flips the gate green. The
      job runs on every push to `main`, so the commit must not land before the gate is green — M10
      task 8.4 measured both states rather than assuming them and this repeats that
- [ ] 9.5 **The deferral table in `docs/roadmap/risks.md` is extended, not replaced**, with every row
      the sweep defers, in the column form it already uses: what is deferred, where it is recorded,
      the seams held open, the check that proves they are, and when it is reconsidered

## 10. The gate

- [ ] 10.1 **Full audit, per `delivery-roadmap`, not the reduced form.** The reduction is *permitted*
      from M9 and its premise is that something other than the audit is checking the claims; **this is
      1.0**, and the claims are every row of the record at once. Run it in full and record what the
      reduced form would have missed
- [ ] 10.2 Clean build of every profile from empty; `test-all` in each; every gate by hand; the M11.e
      ledger run once
- [ ] 10.3 **Every criterion executes something and can fail** — break what it checks and prove it
      goes red. Every gate on this ladder has found a claim exceeding what was checked, and the
      large majority of those findings were in the **checking** rather than in the engine
- [ ] 10.4 **Adversarial pass on this rung's own invariants**, which is the part no accumulated check
      inherits: delete a deferral's re-entry point and confirm 6.4 goes red; record a row as Complete
      that no criterion evaluates and confirm it is refused; point a refusing recipe at a milestone
      that does not exist and confirm 4.5 names it; disable an optional dependency and confirm the
      attribution query stops listing it; break the mobile pipeline's memoryless declaration and
      confirm 2.2 fails on the null backend
- [ ] 10.5 **Records verified against what the code supports, not against what the plan claimed** —
      including this rung's own Complete cells, through `m9:record-matches-plan`, which is not
      milestone-specific in shape and is the check M9's gate added for exactly this
- [ ] 10.6 **The honest 1.0 statement is written at the gate, after the audit, not before it.** A 1.0
      record assembled from the plan rather than from the audited tree is the one unforgivable
      outcome, and every gate on this ladder has found at least one claim that exceeded its evidence
