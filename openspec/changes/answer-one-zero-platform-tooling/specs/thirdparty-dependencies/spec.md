## MODIFIED Requirements

### Requirement: Dependency policy
A third-party dependency SHALL be adopted only when it satisfies all of:

1. **The problem is not differentiating.** Solving it better than the existing library would not
   make the engine meaningfully better.
2. **The library is mature and maintained**, with a track record in shipped software.
3. **The licence is permissive** — MIT, BSD, Apache 2.0, Zlib, or equivalent. Copyleft licences
   (GPL, LGPL for static linking) SHALL NOT be adopted for runtime code.
4. **It can be isolated** behind an engine-owned interface, so it is replaceable.
5. **Its cost is bounded** — build time, binary size, and transitive dependencies are acceptable.

A dependency SHALL be rejected when the engine's requirements would force it far from its intended
use, or when its API would leak into engine headers.

The policy SHALL be applied to the manifest by a check that runs on every pull request. Each entry
SHALL state the area it is for, how mature it is, what it costs, and the OpenSpec change that
evaluated it. A runtime dependency under GPL, LGPL or AGPL SHALL be refused whatever it states; any
other licence outside the permissive set SHALL state why it is acceptable.

#### Scenario: Dependency is isolated
- **WHEN** a library is adopted
- **THEN** its types SHALL NOT appear in any engine header outside its backend module, so it can
  be replaced without touching consumers

#### Scenario: Copyleft is rejected
- **WHEN** a candidate library is GPL-licensed
- **THEN** it SHALL be rejected for runtime code, since it would impose obligations on games built
  with the engine

#### Scenario: New dependency is a reviewed decision
- **WHEN** a change adds a dependency
- **THEN** it SHALL go through the OpenSpec change flow recording the evaluation against these
  criteria

#### Scenario: What the engine builds itself is not integrated
- **WHEN** a manifest entry is for an area the engine builds itself
- **THEN** the check SHALL refuse it, naming the area and what a library there would have to replace

### Requirement: Runtime dependency footprint
The engine SHALL minimise what a shipped game must carry. A dependency used only by the editor,
the cooker, or the importers SHALL NOT be linked into the runtime.

Specifically: Slang, SPIRV-Cross, texture encoders, mesh processing, UV unwrapping, glTF and FBX
parsers, and Recast generation SHALL be **tool-time only**; the runtime SHALL consume their cooked
output.

#### Scenario: Runtime has no shader compiler
- **WHEN** a shipping game is inspected
- **THEN** it SHALL contain no Slang or SPIRV-Cross code, since shaders are compiled at cook time

#### Scenario: Runtime has no model parser
- **WHEN** a shipping game loads a mesh
- **THEN** it SHALL read the cooked format directly, with no glTF or FBX parser present

#### Scenario: A tool reached through a library
- **WHEN** a game links an engine library that links a tool-time dependency
- **THEN** the build SHALL fail and name the route by which the game reaches it

#### Scenario: Tool-time code compiled into a game directly
- **WHEN** a game's own sources bring a texture encoder, a model parser, a UV unwrapper, a navmesh
  generator or a shader compiler, and no link names it
- **THEN** the build SHALL fail on the linked binary, where the toolchain can read its symbols

### Requirement: Attribution
The engine SHALL ship a complete attribution document generated from the manifest, and SHALL
expose it at runtime so games can display required notices without assembling them manually.

#### Scenario: Game credits
- **WHEN** a game needs to display third-party licences
- **THEN** the runtime SHALL provide the text for exactly the dependencies linked into that build

#### Scenario: Two games of one engine
- **WHEN** two games built from one tree link different dependencies
- **THEN** each SHALL carry the notices of its own, and a packaged game SHALL carry them as a file

#### Scenario: A licence that cannot be shown
- **WHEN** a linked dependency's licence text is missing, or its licence file only names another
- **THEN** the build SHALL fail rather than ship a game without the notice
