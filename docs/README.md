# Documentation

| | |
|---|---|
| [**Roadmap**](ROADMAP.md) | The order in which the specifications become code — twelve milestones, four eras, no dates |
| [Capability matrix](roadmap/capability-matrix.md) | Every capability against every milestone, with the maturity tier it reaches |
| [Dependencies](roadmap/dependencies.md) | The graphs the ordering follows, and the three cycles with their breaks |
| [Implementing the roadmap](roadmap/implementing.md) | How a milestone becomes OpenSpec changes, the rules every implementation change carries, and what is in flight |
| [Risks and deferrals](roadmap/risks.md) | The register, the spike at the head of each milestone, and where deferred scope re-enters |
| [`roadmap/status.yaml`](roadmap/status.yaml) | The authoritative per-capability status record |
| [The 1.0 record](roadmap/1.0-record.md) | What 1.0 is and is not, generated from the status record and [the deferral register](roadmap/deferrals.toml); `just roadmap-one-zero check` names what still stands between the tree and 1.0 |

**Guides**

| | |
|---|---|
| [Guides index](guides/README.md) | Task-oriented walkthroughs for contributors |
| [Building and running](guides/building.md) | Toolchains, Linux, the macOS Metal editor, iOS, CI targets |
| [Animation in CyberEngine](guides/animation.md) | How characters are imported, animated, retargeted and skinned, and what is not built yet |
| [Global illumination](guides/global-illumination.md) | How CyberGI's host and device halves meet, how the tracing tiers are chosen, and how every device result is held to the host oracle |
| [Lighting authoring and lightmap baking](guides/lighting.md) | How lights, lightmap resolution and irradiance volumes are authored in the editor and baked by `cy_build lightmap` from the description the editor writes |
| [Particle collision](guides/vfx-collision.md) | How CyberVFX particles bounce, slide, stick, die and raise events against primitives, the scene field and the depth buffer, on the CPU and the device |
| [Physics in CyberEngine](guides/physics.md) | How bodies are authored, stepped and queried through the engine's physics server and its Jolt backend |
| [Swift gameplay in CyberEngine](guides/swift.md) | How a Swift game is written, built, hot-reloaded and tested against the C ABI, the 1.3 game services, and how the bindings stay in sync |
| [Slang in CyberEngine](guides/slang.md) | How the engine's shaders are written, compiled, embedded and tested |

**Design**

| | |
|---|---|
| [Editor visual language](design/editor-visual-language.md) | How the editor looks, what its colours mean, and what it calls things — with the reference imagery |

The engine itself is specified in [`openspec/specs/`](../openspec/specs/README.md) — 76 capabilities
stating what is being built and why. Those specifications are the contract; this directory explains
the order of construction and nothing more.

**Where things live**

| Question | Answer |
|---|---|
| What is being built, and why? | [`openspec/specs/`](../openspec/specs/README.md) |
| In what order, and what closes each step? | [`docs/ROADMAP.md`](ROADMAP.md) and [`delivery-roadmap`](../openspec/specs/delivery-roadmap/spec.md) |
| What is implemented today? | [`docs/roadmap/status.yaml`](roadmap/status.yaml), reported by `just roadmap-status` |
| What is being changed right now? | [`openspec/changes/`](../openspec/changes/) |
| How do I run anything? | `just` — every developer task is a recipe |
