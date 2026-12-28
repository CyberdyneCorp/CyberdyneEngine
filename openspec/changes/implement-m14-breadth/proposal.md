# M14 — Breadth: the feature breadth 1.0 ships without, by consumer

## Why

**M11.e's sweep deferred 32 rows' worth of breadth, and a deferral needs a rung to name.**
`just roadmap-one-zero check` named 67 rows and 364 requirements standing between the tree and 1.0.
The owner approved a build-or-defer triage of every one of them, with its lean variant: what 1.0
needs is built at M11.e, the requirements the RTS slice exercises re-enter at M12, and the rest
— cinematics, visual scripting, procedural generation, 2D, water and foliage authoring, virtual
texturing, extra shading models, character technology, and editor breadth — has **no consumer on
either rung**. M12 is scoped by what its slice exercises; M13's proposal admits Android,
`ml-inference` and `xr-support` by name and refuses a fourth that does not argue for itself.

`delivery-roadmap` (Deferred scope has re-entry points; A deferral names a rung, not a date)
requires each of those deferrals to name a rung that exists, carries a gate, a ledger and a change
directory, and is not yet green. Pointing them at M13 would contradict M13's own proposal; leaving
them at M11.e would keep 1.0 from closing on work 1.0 does not need. This rung is where they go.

## What changes

- M14 joins the ladder in all four places the end-of-ladder check reads: `record.MILESTONES`,
  `milestone-m14` in `gates.toml`, `tools/roadmap/milestones/m14.toml` with a floor of three in
  `selftest.MINIMUM_CRITERIA`, and this change directory. `m11e:ladder-ends-here` holds the four.
- 32 rows carried a deferral in `docs/roadmap/deferrals.toml` re-entering here at the sweep, and four
  more since `record-one-zero-deferrals`: 36 rows and 153 requirements, each answered by `exempt:m14` in `tools/roadmap/requirements-coverage.toml`.
- The capability matrix plans each of those rows' Complete cell in an M14 column, and
  `m14:roadmap-tiers` expects each at Complete.
- The same act records the M11.e sweep's other eight deferrals, re-entering at **M12** because its
  slice exercises them (`ai-system`, `gameplay-abilities-and-effects`, `gameplay-framework`,
  `navigation`, `networking-and-replication`, `replay-and-rollback`, `simulation-and-determinism`,
  `virtual-geometry`), and `m12:roadmap-tiers` expects those at Complete.
- Four rows recorded Complete by closed rungs carry a deferral and are **demoted to Working**:
  `gameplay-framework` and `diagnostics-profiling-and-crash` (M10), `rendering-materials-and-shading`
  and `virtual-texturing` (M7). Their ledgers lower the expectation to Working and gain
  `demoted-rows-move-past-one-point-oh`, which holds both halves of each move. The ledgers that
  planned deferred rows Complete (M11.a, M11.b, M11.e) drop those expectations with the deferral
  named beside the table, and `m11d:build-and-packaging-moves-to-m11e` accepts a deferral past 1.0
  as the second half of its move.
- **1.0 still ships from M11.e, M12 proves it with a game, and M13 carries the three capabilities
  named there.** Nothing in M11.e, M12 or M13 waits on this rung.

## Consumers

**Every row deferred here belongs to exactly one consumer below**, and
`m14:every-deferral-has-one-consumer` fails naming a row that belongs to none or to two. A row
arrives in this list only with the consumer that will exercise it; that is the difference between a
rung and a collector, and the ladder has already paid for one collector.

### Editor and tooling

**Consumer:** a team that authors, debugs, builds and profiles a project in the editor every day, beyond what one developer authoring one sample needs, and the studio around it: its build machines, its devices and its licensed libraries. 15 rows, 58 requirements.

- **`editor-architecture`** (4): Scene editing viewports; Build and deployment; Debugging and profiling tools; Collaboration-friendly behaviour
- **`editor-ui-ux`** (7): Familiarity is a feature; Docking and workspaces; Keyboard-first operation; Theming and accessibility; The editor states its performance targets; Editor-specific diagnostics; Command palette and search
- **`editor-viewport-and-gizmos`** (4): Viewport transport; View modes and debug visualisation; Gizmos and manipulation; Snapping and precision
- **`editor-visual-language`** (3): Cyberdyne identity, not an engine emblem; Iconography; Graph surfaces are restrained
- **`live-editing`** (4): Runtime inspection; Runtime tweaking is distinct from authoring; Live editing diagnostics; Module hot reload is a declared capability
- **`visual-scripting`** (13): Graphs are an authoring language; Events, not tick; Function and node metadata; Asynchronous graphs; Capabilities; Hot reload and state migration; Graph debugging; Compiler-grade diagnostics; Graph testing; Interoperability; Graph performance; Forbidden visual scripting patterns; The shared graph IR is proven against every consumer before consumers are built on it
- **`vfx-system`** (1): Authoring
- **`build-and-packaging`** (2): Build service; Distributed execution
- **`build-system-and-platforms`** (5): Dependency management; Build performance; Precompiled game Swift packages; Continuous integration of the remaining desktop targets; Continuous integration of benchmarks
- **`swift-scripting`** (3): Concurrency rules; Debugging and diagnostics; Other languages are not precluded
- **`diagnostics-profiling-and-crash`** (5): Profiler views; Remote and server diagnostics; Telemetry export; Capture artefacts; Assertions and health
- **`developer-workflow-and-just`** (2): Isolated build environments; Cross-platform and cross-compilation
- **`testing-and-quality`** (2): Perceptual image comparison; Scheduled benchmark runs
- **`core-platform-abstraction`** (1): Supported platforms
- **`thirdparty-dependencies`** (2): Vendoring and patching; Optional proprietary middleware

### Rendering breadth

**Consumer:** a project whose content needs more of the renderer than the shipped games draw: a second pipeline, more shading models, 2D, virtual texturing, many shadowed lights. 11 rows, 41 requirements.

- **`rendering-architecture`** (9): Handle-based render server; Scene, view, and instance model; Pipelines are pluggable; GPU scene; Renderer profiles; Renderer budget arbiter; Render features; Debug visualisation; Render pipeline configuration
- **`rendering-forward-clustered`** (1): Shading model dispatch
- **`rendering-lighting-and-shadows`** (1): Stochastic many-light direct lighting
- **`rendering-materials-and-shading`** (1): Shading models
- **`rendering-post-processing`** (4): Ambient occlusion; Subsurface scattering; Variable-rate shading; Anti-aliasing
- **`rendering-global-illumination`** (1): Irradiance volumes and light probes
- **`rendering-2d`** (6): 2D is a distinct pipeline sharing infrastructure; Sprite and 2D primitives; 2D lighting; Screen-space signed distance field; Canvas groups and effects; 2D in world space
- **`virtual-shadows`** (2): GPU-driven caster selection and rasterisation; Content-specific caster policy
- **`virtual-texturing`** (10): Residency models; Tiles and borders; Runtime producers; Runtime page invalidation and persistence; Texture semantics and mip generation; Compression and page storage; UDIM and multi-layer assets; Virtual lightmaps; Sampling and derivatives; Virtual texture diagnostics
- **`ui-system`** (5): Engine-owned UI system; Immediate-mode API; UI materials and effects; World-space and surface-space UI; Forcing functions for the UI system
- **`asset-import-pipeline`** (1): Other importers

### World-building

**Consumer:** a large authored world: generated, planted, flooded, weathered, cooked into cells and persisted by a server. 8 rows, 29 requirements.

- **`world-partition-and-streaming`** (5): Subsystem integration contracts; World cooking pipeline; World gameplay API; Partitioner interface; The world asset is metadata, not content
- **`procedural-content-generation`** (9): Generation regions; Caching and distribution; CPU and GPU execution; Runtime generation; Macro state and materialisation; Networking of generated content; PCG diagnostics; PCG performance; Forbidden PCG patterns
- **`foliage`** (2): Grass is generated on the GPU; Foliage authoring
- **`water`** (2): Underwater rendering; Water authoring
- **`weather-and-wind`** (1): Time simulation tooling
- **`environment-fields`** (1): Field diagnostics
- **`save-and-persistence`** (2): The save journal; Storage backends and the cloud boundary
- **`audio`** (7): Audio assets and streaming; Spatial audio; Steam Audio as the spatial acoustics backend; Acoustic geometry and materials; Effects; Asynchronous acoustic simulation; Optional middleware backends

### Character and cinematics

**Consumer:** a project that ships authored characters and the cinematics they appear in. 2 rows, 25 requirements.

- **`animation-and-skinning`** (9): Animation asset model; Clip streaming; Animation warping; Motion matching and pose search; Control rig; Constraint and IK framework; Facial animation; Rigging and skinning authoring; Animation diagnostics
- **`sequencing-and-cinematics`** (16): Sequences orchestrate, they do not own; Clock domains; Nested sequences and parameters; Events and markers; Streaming source; Playback control; Network policies; Replay and rollback; Persistence; Stable identity, source form, and merging; Hot reload; Track extension; Accessibility metadata; Sequence diagnostics; Sequence performance and testing; Forbidden sequencing patterns

## What this is not

This is not a destination for work a current rung finds inconvenient. A row arrives here only
through a change that names its consumer in the list above, and the criterion that reads the list
refuses one that does not. Each row reaches Complete here, or is deferred again by a change that
argues for it and names a further re-entry.

## Impact

- Ladder: `tools/roadmap/record.py`, `tools/roadmap/gates.toml`, `tools/roadmap/selftest.py`,
  `tools/roadmap/milestones/m14.toml`.
- Records: `docs/roadmap/deferrals.toml`, `tools/roadmap/requirements-coverage.toml`,
  `docs/roadmap/capability-matrix.md`, `docs/ROADMAP.md`, `docs/roadmap/1.0-record.md`.
